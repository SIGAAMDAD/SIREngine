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

#include <Resources/SIRResourceGraph.h>
#include <Core/Base/SIRAssertCore.h>
#include <Core/Base/SIRBitOps.h>

SIRResourceGraph::SIRResourceGraph( const SIRContainerAllocator *pAllocator ) noexcept
	: m_pAllocator( pAllocator ), m_addresses( pAllocator ), m_occupiedWords( pAllocator ), m_frameReadSlots( pAllocator ), m_dependencies( pAllocator ), m_published( pAllocator ) {}

SIRResourceGraph::~SIRResourceGraph() noexcept
{
	SIR_CHECK( !m_bFrameOpen.load( std::memory_order_acquire ) );
	while ( collectRetiredResources() != 0 ) {
		// Destruction may release other persistent resource references.
	}
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		SIR_CHECK( m_pSlots[i].m_pResource == nullptr );
		m_pSlots[i].~Slot();
		m_pColdSlots[i].~ColdSlot();
	}
	SIRRawStorage::deallocate( m_pAllocator, m_pSlots, size_t( m_nCapacity ) * sizeof( Slot ), alignof( Slot ) );
	SIRRawStorage::deallocate( m_pAllocator, m_pColdSlots, size_t( m_nCapacity ) * sizeof( ColdSlot ), alignof( ColdSlot ) );
}

bool SIRResourceGraph::initialize( uint32_t nCapacity, uint32_t nEdgeBudget ) noexcept
{
	if ( m_pSlots || !nCapacity || nCapacity == UINT32_MAX ) {
		return false;
	}
	if ( sizeof( Slot ) > SIZE_MAX / nCapacity ) {
		return false;
	}
	void *pMemory = nullptr;
	const size_t nBytes = size_t( nCapacity ) * sizeof( Slot );
	if ( !SIRRawStorage::tryAllocate( m_pAllocator, nBytes, alignof( Slot ), &pMemory ) ) {
		return false;
	}
	void *pColdMemory = nullptr;
	const size_t nColdBytes = size_t( nCapacity ) * sizeof( ColdSlot );
	if ( !SIRRawStorage::tryAllocate( m_pAllocator, nColdBytes, alignof( ColdSlot ), &pColdMemory ) ) {
		SIRRawStorage::deallocate( m_pAllocator, pMemory, nBytes, alignof( Slot ) );
		return false;
	}
	SIRVector<uint64_t> occupiedWords( m_pAllocator );
	SIRFlatHashSet<void *> addresses( m_pAllocator );
	SIRVector<uint32_t> frameReadSlots( m_pAllocator );
	SIRPackedCSRGraph published( m_pAllocator );
	SIRMutableCSRGraph dependencies( m_pAllocator );
	bool bReady = occupiedWords.resize( ( nCapacity - 1 ) / 64 + 1 ) && addresses.reserve( nCapacity );
	bReady = bReady && frameReadSlots.reserve( nCapacity ) && published.reserveTopology( nCapacity, nEdgeBudget );
	bReady = bReady && dependencies.initialize( nCapacity, nEdgeBudget );
	if ( !bReady ) {
		SIRRawStorage::deallocate( m_pAllocator, pColdMemory, nColdBytes, alignof( ColdSlot ) );
		SIRRawStorage::deallocate( m_pAllocator, pMemory, nBytes, alignof( Slot ) );
		return false;
	}
	m_occupiedWords = std::move( occupiedWords );
	m_addresses = std::move( addresses );
	m_frameReadSlots = std::move( frameReadSlots );
	m_published = std::move( published );
	m_dependencies = std::move( dependencies );
	m_pColdSlots = static_cast<ColdSlot *>( pColdMemory );
	m_pSlots = static_cast<Slot *>( pMemory );
	m_nCapacity = nCapacity;
	memset( m_occupiedWords.data(), 0, size_t( m_occupiedWords.size() ) * sizeof( uint64_t ) );
	for ( uint32_t i = 0; i < nCapacity; ++i ) {
		new ( m_pSlots + i ) Slot();
		new ( m_pColdSlots + i ) ColdSlot();
		m_pColdSlots[i].m_iNext = i + 1 < nCapacity ? i + 1 : UINT32_MAX;
	}
	m_iFree = 0;
	return true;
}

SIRResourceHandle SIRResourceGraph::registerObject( void *pResource, const void *pType, DestroyFunction pDestroy, Failure *pFailure ) noexcept
{
	setFailure( pFailure, Failure::None );
	if ( m_bFrameOpen.load( std::memory_order_acquire ) ) {
		setFailure( pFailure, Failure::FrameOpen );
		return {};
	}
	if ( !m_pSlots ) {
		setFailure( pFailure, Failure::NotInitialized );
		return {};
	}
	if ( !pResource || !pDestroy ) {
		setFailure( pFailure, Failure::InvalidArgument );
		return {};
	}
	if ( m_iFree == UINT32_MAX ) {
		setFailure( pFailure, Failure::CapacityExhausted );
		return {};
	}
	// Reserve the address before publishing the slot. Duplicate registration
	// or an allocation failure leaves the free list unchanged.
	const uint32_t iSlot = m_iFree;
	bool bInserted = false;
	if ( !m_addresses.insert( pResource, &bInserted ) ) {
		setFailure( pFailure, Failure::AllocationFailure );
		return {};
	}
	if ( !bInserted ) {
		setFailure( pFailure, Failure::DuplicateResource );
		return {};
	}
	Slot& slot = m_pSlots[iSlot];
	ColdSlot& cold = m_pColdSlots[iSlot];
	m_iFree = cold.m_iNext;
	m_occupiedWords[iSlot / 64] |= uint64_t( 1 ) << ( iSlot % 64 );
	if ( iSlot >= m_nOccupiedEnd ) {
		m_nOccupiedEnd = iSlot + 1;
	}
	const uint32_t nGeneration = slot.m_nGeneration.load( std::memory_order_relaxed );
	slot.m_pResource = pResource;
	slot.m_pType = pType;
	cold.m_pDestroy = pDestroy;
	// Publish the generation, address, type and cold metadata before admitting owners.
	slot.m_nState.store( 1, std::memory_order_release );
	return { iSlot, nGeneration };
}

bool SIRResourceGraph::isLive( SIRResourceHandle handle ) const noexcept
{
	if ( !handle || handle.m_iIndex >= m_nCapacity ) {
		return false;
	}
	const Slot& slot = m_pSlots[handle.m_iIndex];
	return static_cast<uint32_t>( slot.m_nState.load( std::memory_order_acquire ) ) != 0 &&
		slot.m_nGeneration.load( std::memory_order_relaxed ) == handle.m_nGeneration;
}

bool SIRResourceGraph::retain( SIRResourceHandle handle ) noexcept
{
	if ( !handle || handle.m_iIndex >= m_nCapacity ) {
		return false;
	}
	Slot& slot = m_pSlots[handle.m_iIndex];
	uint64_t nState = slot.m_nState.load( std::memory_order_acquire );
	for ( ;; ) {
		const uint32_t nRefs = static_cast<uint32_t>( nState );
		if ( !nRefs || nRefs == UINT32_MAX || slot.m_nGeneration.load( std::memory_order_relaxed ) != handle.m_nGeneration ) {
			return false;
		}
		if ( slot.m_nState.compare_exchange_weak( nState, nState + 1, std::memory_order_acq_rel, std::memory_order_acquire ) ) {
			// The state may have repeated during recycling before the CAS.
			// Our reference now prevents further recycling, so recheck identity.
			const uint32_t nGeneration = slot.m_nGeneration.load( std::memory_order_relaxed );
			if ( nGeneration != handle.m_nGeneration ) {
				release( { handle.m_iIndex, nGeneration } );
				return false;
			}
			return true;
		}
	}
}

void SIRResourceGraph::release( SIRResourceHandle handle ) noexcept
{
	releaseState( handle, 0 );
}

void SIRResourceGraph::publishRetired( uint32_t iSlot ) noexcept
{
	// Only the final owner publishes this slot. The collector detaches
	// the list atomically; the cold link is otherwise single-owner.
	uint32_t iHead = m_iRetired.load( std::memory_order_acquire );
	do {
		m_pColdSlots[iSlot].m_iNext = iHead;
	} while ( !m_iRetired.compare_exchange_weak( iHead, iSlot, std::memory_order_acq_rel, std::memory_order_acquire ) );
}

bool SIRResourceGraph::retainTyped( SIRResourceHandle handle, const void *pType ) noexcept
{
	if ( !pType || !retain( handle ) ) {
		return false;
	}
	if ( m_pSlots[handle.m_iIndex].m_pType != pType ) {
		release( handle );
		return false;
	}
	return true;
}

void *SIRResourceGraph::acquireAccess( SIRResourceHandle handle, const void *pType, uint32_t nAccess, Failure *pFailure ) noexcept
{
	if ( !m_bFrameOpen.load( std::memory_order_acquire ) ) {
		return failAccess( pFailure, Failure::FrameClosed );
	}
	if ( !pType ) {
		return failAccess( pFailure, Failure::TypeMismatch );
	}
	return acquireAccessInternal( handle, pType, nAccess, pFailure );
}

// The owner also uses this before publishing a frame; only that path may
// omit the type check for its untyped list of resource handles.
void *SIRResourceGraph::acquireAccessInternal( SIRResourceHandle handle, const void *pType, uint32_t nAccess, Failure *pFailure ) noexcept
{
	if ( !handle || handle.m_iIndex >= m_nCapacity ) {
		return failAccess( pFailure, Failure::InvalidHandle );
	}
	Slot& slot = m_pSlots[handle.m_iIndex];
	uint64_t nState = slot.m_nState.load( std::memory_order_acquire );
	const bool bWrite = ( nAccess & WRITE_MASK ) != 0;
	const uint32_t nReadMask = nAccess == RETAINED_READ_ONE ? RETAINED_READ_MASK : SCOPED_READ_MASK;
	const uint64_t nDelta = ( uint64_t( nAccess ) << 32 ) | 1;
	for ( ;; ) {
		const uint32_t nRefs = static_cast<uint32_t>( nState );
		if ( !nRefs || slot.m_nGeneration.load( std::memory_order_relaxed ) != handle.m_nGeneration ) {
			return failAccess( pFailure, Failure::InvalidHandle );
		}
		if ( nRefs == UINT32_MAX ) {
			return failAccess( pFailure, Failure::CounterExhausted );
		}
		const uint32_t nCurrent = static_cast<uint32_t>( nState >> 32 );
		if ( bWrite ? nCurrent != 0 : ( nCurrent & WRITE_MASK ) != 0 ) {
			return failAccess( pFailure, Failure::AccessConflict );
		}
		if ( !bWrite && ( nCurrent & nReadMask ) == nReadMask ) {
			return failAccess( pFailure, Failure::CounterExhausted );
		}
		if ( slot.m_nState.compare_exchange_weak( nState, nState + nDelta, std::memory_order_acq_rel, std::memory_order_acquire ) ) {
			const uint32_t nGeneration = slot.m_nGeneration.load( std::memory_order_relaxed );
			if ( nGeneration != handle.m_nGeneration || ( pType && slot.m_pType != pType ) ) {
				releaseState( { handle.m_iIndex, nGeneration }, nAccess );
				return failAccess( pFailure, nGeneration != handle.m_nGeneration ? Failure::InvalidHandle : Failure::TypeMismatch );
			}
			return slot.m_pResource;
		}
	}
}

bool SIRResourceGraph::addDependency( SIRResourceHandle resource, SIRResourceHandle dependency ) noexcept
{
	if ( m_bFrameOpen.load( std::memory_order_acquire ) || !isLive( resource ) || !isLive( dependency ) ) {
		return false;
	}
	if ( resource == dependency || !m_dependencies.try_insert_edge( resource.m_iIndex, dependency.m_iIndex ) ) {
		return false;
	}
	m_bTopologyDirty = true;
	return true;
}
bool SIRResourceGraph::removeDependency( SIRResourceHandle resource, SIRResourceHandle dependency ) noexcept
{
	if ( m_bFrameOpen.load( std::memory_order_acquire ) || !isLive( resource ) || !isLive( dependency ) ) {
		return false;
	}
	if ( !m_dependencies.erase_edge( resource.m_iIndex, dependency.m_iIndex ) ) {
		return false;
	}
	m_bTopologyDirty = true;
	return true;
}
bool SIRResourceGraph::hasDependency( SIRResourceHandle resource, SIRResourceHandle dependency ) const noexcept
{
	if ( !isLive( resource ) || !isLive( dependency ) ) {
		return false;
	}
	return m_bFrameOpen.load( std::memory_order_acquire ) ? m_published.contains_edge( resource.m_iIndex, dependency.m_iIndex ) :
		m_dependencies.contains_edge( resource.m_iIndex, dependency.m_iIndex );
}
bool SIRResourceGraph::publishTopology() noexcept
{
	if ( !m_bTopologyDirty ) {
		return true;
	}
	if ( !m_published.try_build_rows( m_dependencies ) ) {
		return false;
	}
	m_bTopologyDirty = false;
	return true;
}

bool SIRResourceGraph::beginFrame( SIRSpan<const SIRResourceHandle> readOnlyResources, Failure *pFailure ) noexcept
{
	setFailure( pFailure, Failure::None );
	if ( !m_pSlots ) {
		setFailure( pFailure, Failure::NotInitialized );
		return false;
	}
	if ( m_bFrameOpen.load( std::memory_order_acquire ) ) {
		setFailure( pFailure, Failure::FrameOpen );
		return false;
	}
	if ( !publishTopology() ) {
		setFailure( pFailure, Failure::TopologyFailure );
		return false;
	}
	for ( size_t i = 0; i < readOnlyResources.size(); ++i ) {
		const SIRResourceHandle handle = readOnlyResources[i];
		if ( !handle || handle.m_iIndex >= m_nCapacity ) {
			setFailure( pFailure, Failure::InvalidHandle );
			releaseFrameReservations();
			return false;
		}
		Slot& slot = m_pSlots[handle.m_iIndex];
		if ( slot.m_nFrameRead.load( std::memory_order_relaxed ) == FRAME_READ_RESERVED ) {
			if ( slot.m_nGeneration.load( std::memory_order_relaxed ) != handle.m_nGeneration ) {
				setFailure( pFailure, Failure::InvalidHandle );
				releaseFrameReservations();
				return false;
			}
			continue;
		}
		if ( !acquireAccessInternal( handle, nullptr, 1, pFailure ) ) {
			releaseFrameReservations();
			return false;
		}
		// The vector was reserved to graph capacity; each slot appears once.
		if ( !m_frameReadSlots.push_back( handle.m_iIndex ) ) {
			setFailure( pFailure, Failure::CapacityExhausted );
			releaseAccess( handle, false );
			releaseFrameReservations();
			return false;
		}
		slot.m_nFrameRead.store( FRAME_READ_RESERVED, std::memory_order_relaxed );
	}
	m_bFrameOpen.store( true, std::memory_order_release );
	return true;
}

void SIRResourceGraph::releaseFrameReservations() noexcept
{
	for ( uint32_t i = 0; i < m_frameReadSlots.size(); ++i ) {
		const uint32_t iSlot = m_frameReadSlots[i];
		Slot& slot = m_pSlots[iSlot];
		SIR_CHECK( slot.m_nFrameRead.load( std::memory_order_relaxed ) == FRAME_READ_RESERVED );
		slot.m_nFrameRead.store( 0, std::memory_order_relaxed );
		releaseAccess( { iSlot, slot.m_nGeneration.load( std::memory_order_relaxed ) }, false );
	}
	m_frameReadSlots.clear();
}

bool SIRResourceGraph::hasOutstandingScopedAccess( uint32_t iSlot ) const noexcept
{
	const Slot& slot = m_pSlots[iSlot];
	const uint32_t nAccess = static_cast<uint32_t>( slot.m_nState.load( std::memory_order_acquire ) >> 32 );
	const uint32_t nScoped = nAccess & ( SCOPED_READ_MASK | SCOPED_WRITE );
	if ( !nScoped ) {
		return false;
	}
	// Exactly one scoped reader may remain: the graph's own reservation.
	// Diagnostic local counts must also be zero. A failed fence changes nothing.
	return nScoped != 1 || slot.m_nFrameRead.load( std::memory_order_relaxed ) != FRAME_READ_RESERVED;
}

bool SIRResourceGraph::endFrame( Failure *pFailure ) noexcept
{
	setFailure( pFailure, Failure::None );
	if ( !m_bFrameOpen.load( std::memory_order_acquire ) ) {
		setFailure( pFailure, Failure::FrameClosed );
		return false;
	}
	// The owner joins CPU workers first. Retained leases may survive the fence.
	if ( m_addresses.size() >= m_nOccupiedEnd / 4 ) {
		for ( uint32_t i = 0; i < m_nOccupiedEnd; ++i ) {
			if ( hasOutstandingScopedAccess( i ) ) {
				setFailure( pFailure, Failure::OutstandingLease );
				return false;
			}
		}
	} else {
		const uint32_t nWords = ( m_nOccupiedEnd - 1 ) / 64 + 1;
		for ( uint32_t iWord = 0; iWord < nWords; ++iWord ) {
			for ( uint64_t nMask = m_occupiedWords[iWord]; nMask; nMask &= nMask - 1 ) {
				const uint32_t iSlot = iWord * 64 + SIRBitOps::firstBit( nMask );
				if ( hasOutstandingScopedAccess( iSlot ) ) {
					setFailure( pFailure, Failure::OutstandingLease );
					return false;
				}
			}
		}
	}
	m_bFrameOpen.store( false, std::memory_order_release );
	releaseFrameReservations();
	return true;
}
uint32_t SIRResourceGraph::collectRetiredResources() noexcept
{
	if ( m_bFrameOpen.load( std::memory_order_acquire ) ) {
		return 0;
	}
	uint32_t nRetired = 0;
	// Acquire the published cold links and the final owners' payload releases.
	uint32_t i = m_iRetired.exchange( UINT32_MAX, std::memory_order_acquire );
	while ( i != UINT32_MAX ) {
		Slot& slot = m_pSlots[i];
		ColdSlot& cold = m_pColdSlots[i];
		const uint32_t iNext = cold.m_iNext;
		const uint64_t nState = slot.m_nState.load( std::memory_order_acquire );
		SIR_CHECK( nState == 0 && slot.m_pResource );
		cold.m_pDestroy( slot.m_pResource );
		SIR_CHECK( m_addresses.erase( slot.m_pResource ) );
		m_occupiedWords[i / 64] &= ~( uint64_t( 1 ) << ( i % 64 ) );
		slot.m_pResource = nullptr;
		slot.m_pType = nullptr;
		cold.m_pDestroy = nullptr;
		const uint32_t nGeneration = slot.m_nGeneration.load( std::memory_order_relaxed );
		// Exhausted generations are never reused, preventing ABA on wrap.
		if ( nGeneration != UINT32_MAX ) {
			// The next registration publishes this generation through m_nState.
			slot.m_nGeneration.store( nGeneration + 1, std::memory_order_relaxed );
			cold.m_iNext = m_iFree;
			m_iFree = i;
		}
		++nRetired;
		i = iNext;
	}
	// Remove all incident edges in one topology traversal, regardless of
	// how many resource slots were reclaimed at this boundary.
	if ( nRetired ) {
		if ( m_dependencies.edge_count() != 0 ) {
			for ( uint32_t i = 0; i < m_nOccupiedEnd; ++i ) {
				const SIRSpan<const uint32_t> row = m_dependencies.neighbors( i );
				for ( uint32_t j = static_cast<uint32_t>( row.size() ); j != 0; --j ) {
					const uint32_t iDestination = row[j - 1];
					if ( !m_pSlots[i].m_pResource || !m_pSlots[iDestination].m_pResource ) {
						m_dependencies.erase_edge( i, iDestination );
					}
				}
			}
			m_bTopologyDirty = true;
		}
		if ( m_addresses.empty() ) {
			m_nOccupiedEnd = 0;
		} else {
			uint32_t iWord = ( m_nOccupiedEnd - 1 ) / 64;
			while ( !m_occupiedWords[iWord] ) {
				--iWord;
			}
			m_nOccupiedEnd = iWord * 64 + SIRBitOps::lastBit( m_occupiedWords[iWord] ) + 1;
		}
	}
	return nRetired;
}

SIRResourceGraph::Stats SIRResourceGraph::stats() const noexcept
{
	Stats result;
	result.m_nCapacity = m_nCapacity;
	result.m_nRegistered = static_cast<uint32_t>( m_addresses.size() );
	result.m_nDependencies = m_dependencies.edge_count();
	result.m_nFrameReservations = static_cast<uint32_t>( m_frameReadSlots.size() );
	for ( uint32_t i = 0; i < m_nOccupiedEnd; ++i ) {
		const Slot& slot = m_pSlots[i];
		if ( !slot.m_pResource ) {
			continue;
		}
		const uint64_t nState = slot.m_nState.load( std::memory_order_acquire );
		const uint32_t nAccess = static_cast<uint32_t>( nState >> 32 );
		result.m_nPendingRetirements += uint32_t( nState == 0 );
		result.m_nRetainedReservations += ( nAccess & RETAINED_READ_MASK ) / RETAINED_READ_ONE;
		result.m_nRetainedReservations += uint32_t( ( nAccess & RETAINED_WRITE ) != 0 );
	}
	return result;
}
