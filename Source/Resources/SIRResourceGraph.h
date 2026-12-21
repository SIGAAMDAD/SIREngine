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

#ifndef __SIR_RESOURCEGRAPH_H__
#define __SIR_RESOURCEGRAPH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Resources/SIRResourceHandle.h>
#include <Core/Base/SIRAssertCore.h>
#include <Core/Base/SIRSpan.h>
#include <Core/Containers/Graphs/SIRMutableCSRGraph.h>
#include <Core/Containers/Associative/Hashed/SIRFlatHashSet.h>
#include <Core/Containers/Graphs/SIRPackedCSRGraph.h>
#include <Core/Memory/Storage/SIRRawStorage.h>

template <typename T> class SIRResourcePtr;
class SIRResourceLease;

// One engine-owned graph. Registration, topology changes, frame boundaries and
// collection are single-owner operations at quiescent subsystem fences.
// Retain/release and admission are concurrent and allocate no memory.
// Frame boundaries require all CPU lease users to be quiescent; the frame
// flag publishes topology, but is not itself a worker rendezvous.
// Ownership and access RMWs synchronize payload visibility and lifetime.
// Generation is published with the state and rechecked after pinning.
class SIRResourceGraph final
{
public:
	enum class Failure : uint8_t
	{
		None,
		InvalidHandle,
		TypeMismatch,
		AccessConflict,
		CounterExhausted,
		FrameClosed,
		FrameOpen,
		InvalidArgument,
		NotInitialized,
		CapacityExhausted,
		DuplicateResource,
		AllocationFailure,
		TopologyFailure,
		OutstandingLease
	};

	struct Stats
	{
		uint32_t m_nCapacity = 0;
		uint32_t m_nRegistered = 0;
		uint32_t m_nDependencies = 0;
		uint32_t m_nFrameReservations = 0;
		uint32_t m_nPendingRetirements = 0;
		uint64_t m_nRetainedReservations = 0;
	};

	// Sample on the graph owner at a CPU fence. Retained counts are a snapshot.
	Stats stats() const noexcept;

	using DestroyFunction = void ( * )( void *pResource ) noexcept;

	explicit SIRResourceGraph( const SIRContainerAllocator *pAllocator ) noexcept;
	~SIRResourceGraph() noexcept;
	SIRResourceGraph( const SIRResourceGraph& ) = delete;
	SIRResourceGraph& operator=( const SIRResourceGraph& ) = delete;

	bool initialize( uint32_t nCapacity, uint32_t nEdgeBudget ) noexcept;

	bool addDependency( SIRResourceHandle resource, SIRResourceHandle dependency ) noexcept;
	bool removeDependency( SIRResourceHandle resource, SIRResourceHandle dependency ) noexcept;
	// Topology queries are concurrent only inside an open frame. Edges are
	// non-owning, and disappear when either endpoint is reclaimed.
	bool hasDependency( SIRResourceHandle resource, SIRResourceHandle dependency ) const noexcept;
	// The owner reserves immutable resources before dispatch. All CPU access
	// pointers must be destroyed before the joined frame fence.
	bool beginFrame( SIRSpan<const SIRResourceHandle> readOnlyResources = {}, Failure *pFailure = nullptr ) noexcept;
	bool endFrame( Failure *pFailure = nullptr ) noexcept;
	uint32_t collectRetiredResources() noexcept;

	template <typename T> static const void *typeTag() noexcept
	{
		static const unsigned char tag = 0;
		return &tag;
	}

private:
	template <typename T> friend class SIRResourcePtr;
	friend class SIRResourceLease;

	// The low word owns lifetime; the high word holds access reservations.
	// A successful admission pins the generation until its release.
	struct alignas( 32 ) Slot
	{
		std::atomic<uint64_t> m_nState{ 0 };
		std::atomic<uint32_t> m_nGeneration{ 1 };
		// High bit: frame reservation. Remaining bits: diagnostic lease count.
		std::atomic<uint32_t> m_nFrameRead{ 0 };
		void *m_pResource = nullptr;
		const void *m_pType = nullptr;
	};

	struct ColdSlot
	{
		DestroyFunction m_pDestroy = nullptr;
		uint32_t m_iNext = UINT32_MAX;
	};

	static constexpr uint32_t FRAME_READ_RESERVED = 0x80000000u;
	static constexpr uint32_t SCOPED_READ_MASK = 0x00007FFFu;
	static constexpr uint32_t RETAINED_READ_ONE = 0x00008000u;
	static constexpr uint32_t RETAINED_READ_MASK = 0x3FFF8000u;
	static constexpr uint32_t SCOPED_WRITE = 0x40000000u;
	static constexpr uint32_t RETAINED_WRITE = 0x80000000u;
	static constexpr uint32_t WRITE_MASK = SCOPED_WRITE | RETAINED_WRITE;
	static_assert( std::atomic<uint64_t>::is_always_lock_free, "GRDG requires lock-free 64-bit state" );
	static_assert( std::atomic<uint32_t>::is_always_lock_free, "GRDG requires lock-free generation" );
	static_assert( std::atomic<bool>::is_always_lock_free, "GRDG requires lock-free frame state" );


	SIRResourceHandle registerObject( void *pResource, const void *pType, DestroyFunction pDestroy, Failure *pFailure ) noexcept;
	bool isLive( SIRResourceHandle handle ) const noexcept;
	bool retain( SIRResourceHandle handle ) noexcept;
	bool retainTyped( SIRResourceHandle handle, const void *pType ) noexcept;
	void release( SIRResourceHandle handle ) noexcept;
	inline void releaseState( SIRResourceHandle handle, uint32_t nAccess, bool bTrusted = false ) noexcept;
	void publishRetired( uint32_t iSlot ) noexcept;
	void *acquireAccess( SIRResourceHandle handle, const void *pType, uint32_t nAccess, Failure *pFailure = nullptr ) noexcept;
	// A typed owner pins the slot and establishes identity and type.
	inline void *acquireOwnedRead( SIRResourceHandle handle, bool& bFrameRead, Failure *pFailure = nullptr ) noexcept;
	inline void *acquireOwnedWrite( SIRResourceHandle handle, Failure *pFailure = nullptr ) noexcept;
	static inline void setFailure( Failure *pFailure, Failure eFailure ) noexcept
	{
		if ( pFailure ) {
			*pFailure = eFailure;
		}
	}
	static inline void *failAccess( Failure *pFailure, Failure eFailure ) noexcept
	{
		setFailure( pFailure, eFailure );
		return nullptr;
	}
	void *acquireAccessInternal( SIRResourceHandle handle, const void *pType, uint32_t nAccess, Failure *pFailure = nullptr ) noexcept;
	inline void releaseFrameRead( SIRResourceHandle handle ) noexcept;
	void releaseFrameReservations() noexcept;
	bool hasOutstandingScopedAccess( uint32_t iSlot ) const noexcept;
	inline void releaseAccess( SIRResourceHandle handle, bool bWrite ) noexcept;
	bool publishTopology() noexcept;

	const SIRContainerAllocator *m_pAllocator;
	Slot *m_pSlots = nullptr;
	ColdSlot *m_pColdSlots = nullptr;
	SIRFlatHashSet<void *> m_addresses;
	std::atomic<uint32_t> m_iRetired{ UINT32_MAX };
	uint32_t m_nOccupiedEnd = 0;
	SIRVector<uint64_t> m_occupiedWords;
	SIRVector<uint32_t> m_frameReadSlots;
	uint32_t m_nCapacity = 0;
	uint32_t m_iFree = UINT32_MAX;
	SIRMutableCSRGraph m_dependencies;
	SIRPackedCSRGraph m_published;
	bool m_bTopologyDirty = true;
	std::atomic<bool> m_bFrameOpen{ false };
};


inline void *SIRResourceGraph::acquireOwnedRead( SIRResourceHandle handle, bool& bFrameRead, Failure *pFailure ) noexcept
{
	if ( !m_bFrameOpen.load( std::memory_order_acquire ) ) {
		return failAccess( pFailure, Failure::FrameClosed );
	}
	Slot& slot = m_pSlots[handle.m_iIndex];
	bFrameRead = false;
	// Frame publication and the joined fence protect the reservation flag.
	// The owning graph reference prevents retirement until the frame closes.
	if ( slot.m_nFrameRead.load( std::memory_order_relaxed ) & FRAME_READ_RESERVED ) {
#if SIR_DIAGNOSTIC_ASSERT_ENABLED
		uint32_t nRead = slot.m_nFrameRead.load( std::memory_order_relaxed );
		for ( ;; ) {
			if ( nRead == UINT32_MAX ) {
				return failAccess( pFailure, Failure::CounterExhausted );
			}
			if ( slot.m_nFrameRead.compare_exchange_weak( nRead, nRead + 1, std::memory_order_relaxed, std::memory_order_relaxed ) ) {
				break;
			}
		}
#endif
		bFrameRead = true;
		return slot.m_pResource;
	}
	uint64_t nState = slot.m_nState.load( std::memory_order_acquire );
	constexpr uint64_t READ_DELTA = ( uint64_t( 1 ) << 32 ) | 1;
	for ( ;; ) {
		const uint32_t nRefs = static_cast<uint32_t>( nState );
		const uint32_t nAccess = static_cast<uint32_t>( nState >> 32 );
		if ( nAccess & WRITE_MASK ) {
			return failAccess( pFailure, Failure::AccessConflict );
		}
		if ( nRefs == UINT32_MAX || ( nAccess & SCOPED_READ_MASK ) == SCOPED_READ_MASK ) {
			return failAccess( pFailure, Failure::CounterExhausted );
		}
		if ( slot.m_nState.compare_exchange_weak( nState, nState + READ_DELTA, std::memory_order_acq_rel, std::memory_order_acquire ) ) {
			return slot.m_pResource;
		}
	}
}

inline void *SIRResourceGraph::acquireOwnedWrite( SIRResourceHandle handle, Failure *pFailure ) noexcept
{
	if ( !m_bFrameOpen.load( std::memory_order_acquire ) ) {
		return failAccess( pFailure, Failure::FrameClosed );
	}
	Slot& slot = m_pSlots[handle.m_iIndex];
	uint64_t nState = slot.m_nState.load( std::memory_order_acquire );
	constexpr uint64_t WRITE_DELTA = ( uint64_t( SCOPED_WRITE ) << 32 ) | 1;
	for ( ;; ) {
		if ( nState >> 32 ) {
			return failAccess( pFailure, Failure::AccessConflict );
		}
		if ( static_cast<uint32_t>( nState ) == UINT32_MAX ) {
			return failAccess( pFailure, Failure::CounterExhausted );
		}
		if ( slot.m_nState.compare_exchange_weak( nState, nState + WRITE_DELTA, std::memory_order_acq_rel, std::memory_order_acquire ) ) {
			return slot.m_pResource;
		}
	}
}

inline void SIRResourceGraph::releaseFrameRead( SIRResourceHandle handle ) noexcept
{
#if SIR_DIAGNOSTIC_ASSERT_ENABLED
	const uint32_t nOld = m_pSlots[handle.m_iIndex].m_nFrameRead.fetch_sub( 1, std::memory_order_relaxed );
	SIR_CHECK( nOld > FRAME_READ_RESERVED );
#else
	( void )handle;
#endif
}

inline void SIRResourceGraph::releaseState( SIRResourceHandle handle, uint32_t nAccess, bool bTrusted ) noexcept
{
	Slot& slot = m_pSlots[handle.m_iIndex];
	if ( bTrusted ) {
		SIR_ASSERT( slot.m_nGeneration.load( std::memory_order_relaxed ) == handle.m_nGeneration );
	} else {
		SIR_CHECK( slot.m_nGeneration.load( std::memory_order_relaxed ) == handle.m_nGeneration );
	}
	const uint64_t nDelta = ( uint64_t( nAccess ) << 32 ) | 1;
	// Release payload accesses before a later admission; acquire preceding
	// releases before publishing the last reference for destruction.
	const uint64_t nOld = slot.m_nState.fetch_sub( nDelta, std::memory_order_acq_rel );
	const uint32_t nOldAccess = static_cast<uint32_t>( nOld >> 32 );
	SIR_CHECK( static_cast<uint32_t>( nOld ) != 0 );
	if ( nAccess == SCOPED_WRITE || nAccess == RETAINED_WRITE ) {
		SIR_CHECK( nOldAccess == nAccess );
	} else if ( nAccess ) {
		SIR_CHECK( ( nOldAccess & ( nAccess == 1 ? SCOPED_READ_MASK : RETAINED_READ_MASK ) ) != 0 );
	}
	if ( static_cast<uint32_t>( nOld ) == 1 ) {
		SIR_CHECK( nOldAccess == nAccess );
		publishRetired( handle.m_iIndex );
	}
}

inline void SIRResourceGraph::releaseAccess( SIRResourceHandle handle, bool bWrite ) noexcept
{
	releaseState( handle, bWrite ? SCOPED_WRITE : 1, true );
}

#endif // __SIR_RESOURCEGRAPH_H__
