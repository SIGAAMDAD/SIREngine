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

#include <Core/Memory/Allocators/SIRReclaimableSizeClassAllocator.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Base/SIRArithmeticOps.h>
#include <new>

SIRReclaimableSizeClassAllocator::SIRReclaimableSizeClassAllocator( void )
	: m_pSlabs( nullptr ),
	  m_ppSegments( nullptr ),
	  m_pClassState( nullptr ),
	  m_nClassCount( 0 ),
	  m_nInitialized( 0 ),
	  m_nAlignment( 16 ),
	  m_nControllerBytes( 0 ),
	  m_nLiveRequestedBytes( 0 ),
	  m_bFine( false ),
	  m_bAdaptive( false )
{
}

bool SIRReclaimableSizeClassAllocator::init( SIRMemorySegment *const *ppSegments, bool bFine, uint64_t nSlabBytes, uint32_t nAlignment )
{
	return initGeometry( ppSegments, nullptr, bFine, nSlabBytes, nAlignment );
}

bool SIRReclaimableSizeClassAllocator::initClassGeometry( SIRMemorySegment *const *ppSegments, const uint32_t *pSlabBytes, bool bFine, uint32_t nAlignment )
{
	if ( pSlabBytes == nullptr ) {
		return false;
	}
	return initGeometry( ppSegments, pSlabBytes, bFine, 0, nAlignment );
}

bool SIRReclaimableSizeClassAllocator::initGeometry( SIRMemorySegment *const *ppSegments,
	const uint32_t *pSlabBytes,
	bool bFine,
	uint64_t nSlabBytes,
	uint32_t nAlignment )
{
	if ( m_pSlabs != nullptr || ppSegments == nullptr || !SIR_IS_POWER_OF_TWO( nAlignment ) || nAlignment > 32 ) {
		return false;
	}
	const uint32_t nCount = bFine ? SIRFixedSlotStorage::FINE_CLASS_COUNT : SIRFixedSlotStorage::COARSE_CLASS_COUNT;
	SIRMemoryManager *pManager = SIRMemoryManager::getExclusiveSegmentManager( ppSegments, nCount );
	if ( !pManager ) {
		return false;
	}
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const uint32_t nClassBytes = bFine ? SIRFixedSlotStorage::fineBytes( i ) : SIRFixedSlotStorage::coarseBytes( i );
		const uint64_t nGeometry = pSlabBytes != nullptr ? pSlabBytes[i] : nSlabBytes;
		const uint64_t nPageBytes = ppSegments[i]->getPageSize();
		if ( nPageBytes == 0 || nGeometry < nPageBytes || nGeometry > UINT32_MAX ) {
			return false;
		}
		if ( nGeometry % nPageBytes != 0 ||
			 SIRSlabAllocator::getRequiredMetadataBytes( ppSegments[i]->getReservedBytes(), nGeometry, nClassBytes, nAlignment ) == 0 ) {
			return false;
		}
	}
	const uint64_t nSegmentOffset = SIR_ALIGN_UP( uint64_t( nCount ) * sizeof( SIRSlabAllocator ), alignof( SIRMemorySegment * ) );
	const uint64_t nStateOffset = SIR_ALIGN_UP( nSegmentOffset + uint64_t( nCount ) * sizeof( SIRMemorySegment * ), alignof( SIRClassState ) );
	const uint64_t nBytes = nStateOffset + uint64_t( nCount ) * sizeof( SIRClassState );
	uint8_t *pMemory = static_cast<uint8_t *>( pManager->allocateRecyclableMetadata( nBytes, ppSegments[0]->getDomain() ) );
	if ( pMemory == nullptr ) {
		return false;
	}
	m_pSlabs = reinterpret_cast<SIRSlabAllocator *>( pMemory );
	m_ppSegments = reinterpret_cast<SIRMemorySegment **>( pMemory + nSegmentOffset );
	m_pClassState = reinterpret_cast<SIRClassState *>( pMemory + nStateOffset );
	m_nControllerBytes = nBytes;
	m_nClassCount = nCount;
	m_nAlignment = nAlignment;
	m_bFine = bFine;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		new ( m_pSlabs + i ) SIRSlabAllocator();
		m_ppSegments[i] = ppSegments[i];
		m_pClassState[i] = { 0, 0, 0 };
		const uint32_t nClassBytes = bFine ? SIRFixedSlotStorage::fineBytes( i ) : SIRFixedSlotStorage::coarseBytes( i );
		const uint64_t nGeometry = pSlabBytes != nullptr ? pSlabBytes[i] : nSlabBytes;
		if ( !m_pSlabs[i].init( ppSegments[i], nClassBytes, nAlignment, nGeometry ) ) {
			m_pSlabs[i].~SIRSlabAllocator();
			shutdown();
			return false;
		}
		++m_nInitialized;
	}
	return true;
}

bool SIRReclaimableSizeClassAllocator::precommitClass( uint32_t nClass, uint32_t nSlabs )
{
	return nClass < m_nInitialized && m_pSlabs[nClass].precommitSlabs( nSlabs );
}

bool SIRReclaimableSizeClassAllocator::setWarmSlabs( uint32_t nClass, uint32_t nWarm )
{
	if ( nClass >= m_nInitialized || nWarm > m_pSlabs[nClass].getSlabCount() ) {
		return false;
	}
	m_pClassState[nClass].nWarmSlabs = nWarm;
	return true;
}

bool SIRReclaimableSizeClassAllocator::setAdaptiveRetention( bool bEnabled )
{
	if ( m_pSlabs == nullptr ) {
		return false;
	}
	m_bAdaptive = bEnabled;
	return true;
}

bool SIRReclaimableSizeClassAllocator::advanceRetentionEpoch( void )
{
	if ( m_pSlabs == nullptr ) {
		return false;
	}
	if ( !m_bAdaptive ) {
		return true;
	}
	for ( uint32_t i = 0; i < m_nInitialized; ++i ) {
		SIRClassState& state = m_pClassState[i];
		const uint64_t nCurrent = m_pSlabs[i].getColdActivations();
		const uint64_t nRefills = nCurrent - state.nLastActivations;
		state.nLastActivations = nCurrent;
		if ( nRefills >= 3 ) {
			state.nWarmSlabs = 2;
			state.nQuietEpochs = 0;
		} else if ( nRefills == 0 ) {
			if ( state.nQuietEpochs < 8 ) {
				++state.nQuietEpochs;
			}
			if ( state.nQuietEpochs == 8 && state.nWarmSlabs > 1 ) {
				state.nWarmSlabs = 1;
			}
		} else {
			if ( state.nWarmSlabs == 0 ) {
				state.nWarmSlabs = 1;
			}
			state.nQuietEpochs = 0;
		}
	}
	return true;
}

bool SIRReclaimableSizeClassAllocator::trimIdle( void )
{
	if ( m_pSlabs == nullptr ) {
		return false;
	}
	for ( uint32_t i = 0; i < m_nInitialized; ++i ) {
		if ( !m_pSlabs[i].trimEmptySlabsTo( m_pClassState[i].nWarmSlabs ) ) {
			return false;
		}
	}
	return true;
}

bool SIRReclaimableSizeClassAllocator::trimTo( uint32_t nMaximumWarmSlabs )
{
	if ( m_pSlabs == nullptr ) {
		return false;
	}
	for ( uint32_t i = 0; i < m_nInitialized; ++i ) {
		const uint32_t nConfiguredWarm = m_pClassState[i].nWarmSlabs;
		const uint32_t nKeep = nConfiguredWarm < nMaximumWarmSlabs ? nConfiguredWarm : nMaximumWarmSlabs;
		if ( !m_pSlabs[i].trimEmptySlabsTo( nKeep ) ) {
			return false;
		}
	}
	return true;
}

bool SIRReclaimableSizeClassAllocator::shutdown( void )
{
	if ( m_pSlabs == nullptr || m_nLiveRequestedBytes != 0 ) {
		return false;
	}
	for ( uint32_t i = 0; i < m_nInitialized; ++i ) {
		if ( !m_pSlabs[i].shutdown() ) {
			return false;
		}
		m_pSlabs[i].~SIRSlabAllocator();
	}
	SIRMemorySegment *pSegment = m_ppSegments[0];
	if ( !pSegment->getManager()->releaseRecyclableMetadata( m_pSlabs, m_nControllerBytes, pSegment->getDomain() ) ) {
		return false;
	}
	m_nControllerBytes = 0;
	m_bAdaptive = false;
	m_pSlabs = nullptr;
	m_ppSegments = nullptr;
	m_pClassState = nullptr;
	m_nInitialized = 0;
	m_nClassCount = 0;
	return true;
}

uint32_t SIRReclaimableSizeClassAllocator::getClassCount( void ) const
{
	return m_nClassCount;
}

uint64_t SIRReclaimableSizeClassAllocator::getLiveRequestedBytes( void ) const
{
	return m_nLiveRequestedBytes;
}

uint64_t SIRReclaimableSizeClassAllocator::getClassCommittedBytes( uint32_t nClass ) const
{
	return nClass < m_nInitialized ? m_ppSegments[nClass]->getCommittedBytes() : 0;
}
