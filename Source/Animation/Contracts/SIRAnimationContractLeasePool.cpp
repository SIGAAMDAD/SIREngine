/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include "SIRAnimationContractLeasePool.h"
#include "SIRAnimationContractValidation.h"

SIRAnimationContractLeasePool::SIRAnimationContractLeasePool( void ) noexcept
	: m_pPoses( nullptr ),
	  m_pReaders( nullptr ),
	  m_nPoseCapacity( 0 ),
	  m_nReaderCapacity( 0 ),
	  m_nOutstandingReaders( 0 ),
	  m_nCancelledWorldEpoch( 0 ),
	  m_nCancellationGeneration( 0 ),
	  m_bHasCancellation( 0 )
{
}

uint32_t SIRAnimationContractLeasePool::getOutstandingReaders( void ) const noexcept
{
	return m_nOutstandingReaders;
}

SIRAnimationResult SIRAnimationContractLeasePool::initialize(
	SIRAnimationContractPoseSlot *pPoses,
	uint32_t nPoseCapacity,
	SIRAnimationContractReaderSlot *pReaders,
	uint32_t nReaderCapacity
) noexcept
{
	if ( m_pPoses ) {
		return SIRAnimationResult::AnimationBusy;
	}
	if ( !pPoses || !pReaders || !nPoseCapacity || !nReaderCapacity ) {
		return SIRAnimationResult::AnimationInvalidArgument;
	}
	if ( reinterpret_cast<uintptr_t>( pPoses ) % alignof( SIRAnimationContractPoseSlot ) != 0 ||
		 reinterpret_cast<uintptr_t>( pReaders ) % alignof( SIRAnimationContractReaderSlot ) != 0 ) {
		return SIRAnimationResult::AnimationInvalidArgument;
	}
	const uint64_t nPoseBytes = static_cast<uint64_t>( sizeof( SIRAnimationContractPoseSlot ) ) * nPoseCapacity;
	const uint64_t nReaderBytes = static_cast<uint64_t>( sizeof( SIRAnimationContractReaderSlot ) ) * nReaderCapacity;
	const uintptr_t nPoseStart = reinterpret_cast<uintptr_t>( pPoses );
	const uintptr_t nReaderStart = reinterpret_cast<uintptr_t>( pReaders );
	if ( nPoseBytes > UINTPTR_MAX - nPoseStart || nReaderBytes > UINTPTR_MAX - nReaderStart ) {
		return SIRAnimationResult::AnimationOutOfCapacity;
	}
	const uintptr_t nPoseEnd = nPoseStart + nPoseBytes;
	const uintptr_t nReaderEnd = nReaderStart + nReaderBytes;
	if ( nPoseStart < nReaderEnd && nReaderStart < nPoseEnd ) {
		return SIRAnimationResult::AnimationInvalidArgument;
	}
	m_pPoses = pPoses;
	m_pReaders = pReaders;
	m_nPoseCapacity = nPoseCapacity;
	m_nReaderCapacity = nReaderCapacity;
	m_nOutstandingReaders = 0;
	m_bHasCancellation = 0;
	m_nCancelledWorldEpoch = 0;
	m_nCancellationGeneration = 0;
	memset( m_pPoses, 0, sizeof( SIRAnimationContractPoseSlot ) * nPoseCapacity );
	memset( m_pReaders, 0, sizeof( SIRAnimationContractReaderSlot ) * nReaderCapacity );
	return SIRAnimationResult::AnimationSuccess;
}

SIRAnimationResult SIRAnimationContractLeasePool::registerPose(
	SIRAnimationPoseHandle pose,
	const SIRAnimationInstance& instance,
	const SIRAnimationTick& tick
) noexcept
{
	if ( !m_pPoses || pose.nSlot >= m_nPoseCapacity || pose.nGeneration == 0 ) {
		return SIRAnimationResult::AnimationInvalidHandle;
	}
	if ( SIRAnimationContractValidation::validateInstance( instance ) != SIRAnimationResult::AnimationSuccess ) {
		return SIRAnimationResult::AnimationStaleEntity;
	}
	SIRAnimationContractPoseSlot& slot = m_pPoses[pose.nSlot];
	if ( slot.nActiveReaders ) {
		return SIRAnimationResult::AnimationBusy;
	}
	if ( pose.nGeneration <= slot.nGeneration ) {
		return SIRAnimationResult::AnimationStalePose;
	}
	if ( m_bHasCancellation && ( tick.nWorldEpoch < m_nCancelledWorldEpoch ||
								   ( tick.nWorldEpoch == m_nCancelledWorldEpoch && tick.nCancellationGeneration <= m_nCancellationGeneration ) ) ) {
		return SIRAnimationResult::AnimationCancelled;
	}
	slot.instance = instance;
	slot.tick = tick;
	slot.nGeneration = pose.nGeneration;
	slot.nActiveReaders = 0;
	slot.bActive = 1;
	slot.bCancelled = 0;
	return SIRAnimationResult::AnimationSuccess;
}

SIRAnimationResult SIRAnimationContractLeasePool::acquire( SIRAnimationPoseHandle pose, SIRAnimationPoseLease *pLease ) noexcept
{
	if ( !pLease ) {
		return SIRAnimationResult::AnimationInvalidArgument;
	}
	if ( !m_pPoses || pose.nSlot >= m_nPoseCapacity || pose.nGeneration == 0 ) {
		return SIRAnimationResult::AnimationInvalidHandle;
	}
	SIRAnimationContractPoseSlot& slot = m_pPoses[pose.nSlot];
	if ( !slot.bActive || slot.nGeneration != pose.nGeneration || slot.bCancelled ) {
		return SIRAnimationResult::AnimationStalePose;
	}
	for ( uint32_t i = 0; i < m_nReaderCapacity; ++i ) {
		SIRAnimationContractReaderSlot& reader = m_pReaders[i];
		if ( !reader.bActive && reader.nGeneration != UINT32_MAX ) {
			++reader.nGeneration;
			reader.pose = pose;
			reader.bActive = 1;
			++slot.nActiveReaders;
			++m_nOutstandingReaders;
			// nReaderEpoch encodes the pool's one-based ticket index; the
			// generation is the ABA guard when a ticket slot is reused.
			pLease->pose = pose;
			pLease->nReaderEpoch = static_cast<uint64_t>( i ) + 1;
			pLease->nLeaseGeneration = reader.nGeneration;
			pLease->nReserved = 0;
			return SIRAnimationResult::AnimationSuccess;
		}
	}
	return SIRAnimationResult::AnimationOutOfCapacity;
}

SIRAnimationResult SIRAnimationContractLeasePool::release( const SIRAnimationPoseLease& lease ) noexcept
{
	if ( !m_pReaders || !lease.nReaderEpoch || lease.nReaderEpoch > m_nReaderCapacity || lease.nReserved != 0 ) {
		return SIRAnimationResult::AnimationInvalidHandle;
	}
	SIRAnimationContractReaderSlot& reader = m_pReaders[lease.nReaderEpoch - 1];
	if ( !reader.bActive || reader.nGeneration != lease.nLeaseGeneration || reader.pose.nSlot != lease.pose.nSlot ||
		 reader.pose.nGeneration != lease.pose.nGeneration ) {
		return SIRAnimationResult::AnimationInvalidHandle;
	}
	if ( lease.pose.nSlot >= m_nPoseCapacity ) {
		return SIRAnimationResult::AnimationInvalidHandle;
	}
	SIRAnimationContractPoseSlot& slot = m_pPoses[lease.pose.nSlot];
	if ( slot.nGeneration != lease.pose.nGeneration || !slot.nActiveReaders ) {
		return SIRAnimationResult::AnimationStalePose;
	}
	reader.bActive = 0;
	--slot.nActiveReaders;
	--m_nOutstandingReaders;
	return SIRAnimationResult::AnimationSuccess;
}

SIRAnimationResult SIRAnimationContractLeasePool::cancelEpoch( uint64_t nWorldEpoch, uint32_t nCancellationGeneration ) noexcept
{
	if ( !m_pPoses ) {
		return SIRAnimationResult::AnimationInvalidHandle;
	}
	if ( !m_bHasCancellation || nWorldEpoch > m_nCancelledWorldEpoch ||
		 ( nWorldEpoch == m_nCancelledWorldEpoch && nCancellationGeneration > m_nCancellationGeneration ) ) {
		m_bHasCancellation = 1;
		m_nCancelledWorldEpoch = nWorldEpoch;
		m_nCancellationGeneration = nCancellationGeneration;
	}
	for ( uint32_t i = 0; i < m_nPoseCapacity; ++i ) {
		SIRAnimationContractPoseSlot& slot = m_pPoses[i];
		if ( slot.bActive && slot.tick.nWorldEpoch == nWorldEpoch && slot.tick.nCancellationGeneration <= nCancellationGeneration ) {
			slot.bCancelled = 1;
		}
	}
	return SIRAnimationResult::AnimationSuccess;
}

SIRAnimationResult SIRAnimationContractLeasePool::retirePose( SIRAnimationPoseHandle pose ) noexcept
{
	if ( !m_pPoses || pose.nSlot >= m_nPoseCapacity || pose.nGeneration == 0 ) {
		return SIRAnimationResult::AnimationInvalidHandle;
	}
	SIRAnimationContractPoseSlot& slot = m_pPoses[pose.nSlot];
	if ( !slot.bActive || slot.nGeneration != pose.nGeneration ) {
		return SIRAnimationResult::AnimationStalePose;
	}
	if ( slot.nActiveReaders ) {
		return SIRAnimationResult::AnimationBusy;
	}
	slot.bActive = 0;
	return SIRAnimationResult::AnimationSuccess;
}

SIRAnimationResult SIRAnimationContractLeasePool::shutdown( void ) noexcept
{
	// Never release borrowed storage while a reader still retains its ticket.
	if ( m_nOutstandingReaders ) {
		return SIRAnimationResult::AnimationBusy;
	}
	m_pPoses = nullptr;
	m_pReaders = nullptr;
	m_nPoseCapacity = 0;
	m_nReaderCapacity = 0;
	m_bHasCancellation = 0;
	return SIRAnimationResult::AnimationSuccess;
}
