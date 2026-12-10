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

#include <Streaming/SIRStreamingCoordinator.h>

#include <limits.h>
#include <new>

struct SIRStreamingSlot
{
	SIRStreamingDemand demand;
	uint32_t nGeneration;
	SIRStreamingStage eStage;
	bool bOccupied;
	bool bCancellationRequested;
};

static bool streamingUnitEquals( const SIRStreamingUnitKey& a, const SIRStreamingUnitKey& b ) noexcept
{
	return a.nContainerId == b.nContainerId && a.nUnitId == b.nUnitId && a.nManifestGeneration == b.nManifestGeneration && a.nVariant == b.nVariant &&
		   a.eKind == b.eKind;
}

static bool streamingDemandValid( const SIRStreamingDemand& demand ) noexcept
{
	const bool bUnitValid =
		demand.keyUnit.nUnitId != 0 && demand.keyUnit.nManifestGeneration != 0 && demand.keyUnit.eKind < SIRStreamingUnitKind::StreamingUnitCount;
	const bool bConsumerValid = demand.nConsumerId != 0 && demand.nConsumerGeneration != 0 && demand.nRequestEpoch != 0;
	const bool bTargetValid = demand.eTarget == SIRStreamingTarget::StreamingTargetPrepared || demand.eTarget == SIRStreamingTarget::StreamingTargetActive;

	return bUnitValid && bConsumerValid && bTargetValid;
}

SIRStreamingCoordinator::SIRStreamingCoordinator( void ) noexcept
	: m_pSlots( nullptr ),
	  m_nCapacity( 0 ),
	  m_nOccupied( 0 ),
	  m_bInitialized( false ),
	  m_bStopped( false )
{
}

uint64_t SIRStreamingCoordinator::requiredBytes( uint32_t nCapacity ) noexcept
{
	return static_cast<uint64_t>( nCapacity ) * sizeof( SIRStreamingSlot );
}

SIRStreamingResult SIRStreamingCoordinator::initialize( void *pStorage, uint64_t nStorageBytes, uint32_t nCapacity ) noexcept
{
	const bool bInvalidState = m_bInitialized || m_bStopped;
	const bool bInvalidStorage = pStorage == nullptr || nCapacity == 0;
	if ( bInvalidState || bInvalidStorage ) {
		return SIRStreamingResult::StreamingInvalidArgument;
	}
	const uint64_t nRequiredBytes = requiredBytes( nCapacity );
	if ( ( reinterpret_cast<uintptr_t>( pStorage ) % alignof( SIRStreamingSlot ) ) != 0 || nRequiredBytes > SIZE_MAX || nStorageBytes < nRequiredBytes ) {
		return SIRStreamingResult::StreamingInvalidArgument;
	}

	m_pSlots = static_cast<SIRStreamingSlot *>( pStorage );
	m_nCapacity = nCapacity;
	m_nOccupied = 0;
	for ( uint32_t iSlot = 0; iSlot < nCapacity; ++iSlot ) {
		new ( m_pSlots + iSlot ) SIRStreamingSlot{};
		m_pSlots[iSlot].nGeneration = 1;
	}

	m_bInitialized = true;
	return SIRStreamingResult::StreamingOk;
}

bool SIRStreamingCoordinator::isValid( SIRStreamingTicket ticket ) const noexcept
{
	const bool bInactive = !m_bInitialized || m_bStopped;
	const bool bInvalidTicket = ticket.nSlot >= m_nCapacity || ticket.nGeneration == 0;
	if ( bInactive || bInvalidTicket ) {
		return false;
	}

	const SIRStreamingSlot& slot = m_pSlots[ticket.nSlot];
	return slot.bOccupied && slot.nGeneration == ticket.nGeneration;
}

void SIRStreamingCoordinator::releaseSlot( uint32_t iSlot ) noexcept
{
	SIRStreamingSlot& slot = m_pSlots[iSlot];
	slot.demand = {};
	slot.eStage = SIRStreamingStage::StreamingStageEmpty;
	slot.bCancellationRequested = false;
	slot.bOccupied = false;
	// Saturated generations are permanently retired rather than wrapping.
	if ( slot.nGeneration != UINT32_MAX ) {
		++slot.nGeneration;
	}
	--m_nOccupied;
}

SIRStreamingResult SIRStreamingCoordinator::submit( const SIRStreamingDemand& demand, SIRStreamingTicket *pTicket ) noexcept
{
	if ( !m_bInitialized || m_bStopped ) {
		return SIRStreamingResult::StreamingNotReady;
	}
	if ( pTicket == nullptr || !streamingDemandValid( demand ) ) {
		return SIRStreamingResult::StreamingInvalidArgument;
	}

	for ( uint32_t iSlot = 0; iSlot < m_nCapacity; ++iSlot ) {
		const SIRStreamingSlot& slot = m_pSlots[iSlot];
		if ( !slot.bOccupied ) {
			continue;
		}
		if ( slot.demand.nConsumerId == demand.nConsumerId && slot.demand.nConsumerGeneration == demand.nConsumerGeneration &&
			 streamingUnitEquals( slot.demand.keyUnit, demand.keyUnit ) ) {
			return SIRStreamingResult::StreamingDuplicate;
		}
	}

	for ( uint32_t iSlot = 0; iSlot < m_nCapacity; ++iSlot ) {
		SIRStreamingSlot& slot = m_pSlots[iSlot];
		if ( slot.bOccupied || slot.nGeneration == UINT32_MAX ) {
			continue;
		}

		slot.demand = demand;
		slot.eStage = SIRStreamingStage::StreamingStageQueued;
		slot.bOccupied = true;
		slot.bCancellationRequested = false;
		*pTicket = { iSlot, slot.nGeneration };
		++m_nOccupied;
		return SIRStreamingResult::StreamingOk;
	}

	return SIRStreamingResult::StreamingOutOfCapacity;
}

SIRStreamingResult SIRStreamingCoordinator::updateDemand( SIRStreamingTicket ticket, const SIRStreamingDemand& demand ) noexcept
{
	if ( !isValid( ticket ) ) {
		return SIRStreamingResult::StreamingStaleTicket;
	}
	if ( !streamingDemandValid( demand ) ) {
		return SIRStreamingResult::StreamingInvalidArgument;
	}

	SIRStreamingSlot& slot = m_pSlots[ticket.nSlot];
	const bool bSameOwner = slot.demand.nConsumerId == demand.nConsumerId && slot.demand.nConsumerGeneration == demand.nConsumerGeneration;
	if ( !bSameOwner || !streamingUnitEquals( slot.demand.keyUnit, demand.keyUnit ) ) {
		return SIRStreamingResult::StreamingInvalidArgument;
	}
	if ( demand.nRequestEpoch < slot.demand.nRequestEpoch ) {
		return SIRStreamingResult::StreamingInvalidArgument;
	}
	if ( slot.bCancellationRequested || slot.eStage == SIRStreamingStage::StreamingStageRetiring ) {
		return SIRStreamingResult::StreamingBusy;
	}
	if ( slot.eStage == SIRStreamingStage::StreamingStageActive && demand.eTarget != SIRStreamingTarget::StreamingTargetActive ) {
		return SIRStreamingResult::StreamingBusy;
	}

	slot.demand = demand;
	return SIRStreamingResult::StreamingOk;
}

SIRStreamingResult SIRStreamingCoordinator::query( SIRStreamingTicket ticket, SIRStreamingSnapshot *pSnapshot ) const noexcept
{
	if ( pSnapshot == nullptr ) {
		return SIRStreamingResult::StreamingInvalidArgument;
	}
	if ( !isValid( ticket ) ) {
		return SIRStreamingResult::StreamingStaleTicket;
	}

	const SIRStreamingSlot& slot = m_pSlots[ticket.nSlot];
	pSnapshot->demand = slot.demand;
	pSnapshot->eStage = slot.eStage;
	pSnapshot->bCancellationRequested = slot.bCancellationRequested;
	return SIRStreamingResult::StreamingOk;
}

SIRStreamingResult SIRStreamingCoordinator::querySlot( uint32_t iSlot, SIRStreamingTicket *pTicket, SIRStreamingSnapshot *pSnapshot ) const noexcept
{
	if ( !m_bInitialized || m_bStopped ) {
		return SIRStreamingResult::StreamingNotReady;
	}
	if ( pTicket == nullptr || pSnapshot == nullptr || iSlot >= m_nCapacity ) {
		return SIRStreamingResult::StreamingInvalidArgument;
	}

	const SIRStreamingSlot& slot = m_pSlots[iSlot];
	if ( !slot.bOccupied ) {
		return SIRStreamingResult::StreamingNotReady;
	}

	*pTicket = { iSlot, slot.nGeneration };
	pSnapshot->demand = slot.demand;
	pSnapshot->eStage = slot.eStage;
	pSnapshot->bCancellationRequested = slot.bCancellationRequested;
	return SIRStreamingResult::StreamingOk;
}

SIRStreamingResult SIRStreamingCoordinator::advance( SIRStreamingTicket ticket, SIRStreamingStage eNextStage ) noexcept
{
	if ( !isValid( ticket ) ) {
		return SIRStreamingResult::StreamingStaleTicket;
	}

	SIRStreamingSlot& slot = m_pSlots[ticket.nSlot];
	const SIRStreamingStage eCurrent = slot.eStage;
	if ( eCurrent == SIRStreamingStage::StreamingStageQueued && eNextStage == SIRStreamingStage::StreamingStagePreparing ) {
		slot.eStage = eNextStage;
		return SIRStreamingResult::StreamingOk;
	}
	if ( eCurrent == SIRStreamingStage::StreamingStagePreparing && eNextStage == SIRStreamingStage::StreamingStagePrepared ) {
		slot.eStage = eNextStage;
		return SIRStreamingResult::StreamingOk;
	}
	if ( eCurrent == SIRStreamingStage::StreamingStagePreparing && eNextStage == SIRStreamingStage::StreamingStageFailed ) {
		slot.eStage = eNextStage;
		return SIRStreamingResult::StreamingOk;
	}
	if ( eCurrent == SIRStreamingStage::StreamingStagePrepared && eNextStage == SIRStreamingStage::StreamingStageFailed ) {
		slot.eStage = eNextStage;
		return SIRStreamingResult::StreamingOk;
	}
	const bool bTargetActive = slot.demand.eTarget == SIRStreamingTarget::StreamingTargetActive && !slot.bCancellationRequested;
	if ( eCurrent == SIRStreamingStage::StreamingStagePrepared && eNextStage == SIRStreamingStage::StreamingStageActive && bTargetActive ) {
		slot.eStage = eNextStage;
		return SIRStreamingResult::StreamingOk;
	}
	const bool bReleasable = eCurrent == SIRStreamingStage::StreamingStagePrepared || eCurrent == SIRStreamingStage::StreamingStageActive ||
							 eCurrent == SIRStreamingStage::StreamingStageFailed;
	if ( bReleasable && eNextStage == SIRStreamingStage::StreamingStageRetiring ) {
		slot.eStage = eNextStage;
		return SIRStreamingResult::StreamingOk;
	}
	if ( eCurrent == SIRStreamingStage::StreamingStageRetiring && eNextStage == SIRStreamingStage::StreamingStageEmpty ) {
		releaseSlot( ticket.nSlot );
		return SIRStreamingResult::StreamingOk;
	}

	return SIRStreamingResult::StreamingInvalidTransition;
}

SIRStreamingResult SIRStreamingCoordinator::cancel( SIRStreamingTicket ticket ) noexcept
{
	if ( !isValid( ticket ) ) {
		return SIRStreamingResult::StreamingStaleTicket;
	}

	SIRStreamingSlot& slot = m_pSlots[ticket.nSlot];
	if ( slot.eStage == SIRStreamingStage::StreamingStageQueued ) {
		releaseSlot( ticket.nSlot );
		return SIRStreamingResult::StreamingOk;
	}

	// Running operations still own their buffers/fences. Only an owner-provided
	// completion may move PREPARING to PREPARED/Failed, then to RETIRING.
	slot.bCancellationRequested = true;
	return SIRStreamingResult::StreamingOk;
}

SIRStreamingStats SIRStreamingCoordinator::getStats( void ) const noexcept
{
	SIRStreamingStats result{};
	if ( !m_bInitialized || m_bStopped ) {
		return result;
	}

	result.nCapacity = m_nCapacity;
	result.nOccupied = m_nOccupied;
	for ( uint32_t iSlot = 0; iSlot < m_nCapacity; ++iSlot ) {
		const SIRStreamingSlot& slot = m_pSlots[iSlot];
		if ( !slot.bOccupied ) {
			continue;
		}
		result.nCancellationPending += slot.bCancellationRequested ? 1U : 0U;
		switch ( slot.eStage ) {
		case SIRStreamingStage::StreamingStageQueued:
			++result.nQueued;
			break;
		case SIRStreamingStage::StreamingStagePreparing:
			++result.nPreparing;
			break;
		case SIRStreamingStage::StreamingStagePrepared:
			++result.nPrepared;
			break;
		case SIRStreamingStage::StreamingStageActive:
			++result.nActive;
			break;
		case SIRStreamingStage::StreamingStageRetiring:
			++result.nRetiring;
			break;
		case SIRStreamingStage::StreamingStageFailed:
			++result.nFailed;
			break;
		default:
			break;
		}
	}

	return result;
}

SIRStreamingResult SIRStreamingCoordinator::shutdown( void ) noexcept
{
	if ( !m_bInitialized || m_bStopped ) {
		return SIRStreamingResult::StreamingNotReady;
	}
	if ( m_nOccupied != 0 ) {
		return SIRStreamingResult::StreamingBusy;
	}

	m_bStopped = true;
	m_pSlots = nullptr;
	m_nCapacity = 0;
	return SIRStreamingResult::StreamingOk;
}
