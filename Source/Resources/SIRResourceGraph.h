/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_RESOURCE_GRAPH_H__
#define __SIR_RESOURCE_GRAPH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Resources/SIRResourceHandle.h>
#include <Resources/SIRResourceTypes.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Containers/Views/SIRSpan.h>
#include <type_traits>
#include <Core/Algorithms/SIRBitOps.h>
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Resources/SIRResourceLease.h>
#include <atomic>
#include <Core/Platform/Shared/Threading/SIRSyncAdvanced.h>
#include <Core/Platform/Shared/Threading/SIRSemaphore.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>

template <typename T>
class SIRResourcePtr;

struct SIRResourceReadRequest;
struct SIRResourceReadGrant;
struct SIRResourceWriteRequest;
struct SIRResourceWriteGrant;

// Resource registry, dependencies, access ownership and lifetime management.
// Distinguishes logical resource identity (SIRResourceHandle) from physical
// backing storage (pooled version entries).
class SIRResourceGraph
{
public:
	using Group = SIRResourceGroup;
	using Version = SIRResourceVersion;
	using Result = SIRResourceResult;
	using Access = SIRResourceAccess;
	using VersionState = SIRResourceVersionState;

	// The factory constructs a separate representation. source is null for
	// replacement (fromCurrent == false), or the current published data for
	// modification of a separate staging representation (fromCurrent == true).
	using Factory = void *( * )( const void *source, void *context ) noexcept;
	using Destroy = void ( * )( void *, void * ) noexcept;

	explicit SIRResourceGraph( const SIRContainerAllocator *a ) noexcept
		: m_pAllocator( a ), m_records( a ), m_versions( a ), m_auxiliary( a ), m_types( a ), m_edges( a ), m_fixedRanges( a ), m_batchSlots( a ), m_batchLeases( a )
	{
	}
	SIRResourceGraph( const SIRResourceGraph& ) = delete;
	~SIRResourceGraph( void ) noexcept;

	SIRResourceGraph& operator=( const SIRResourceGraph& ) = delete;

	bool initialize( void ) noexcept;

	// Fails while references, reservations or leases remain.
	bool shutdown( void ) noexcept;

	// Registers a resource and returns an owning SIRResourcePtr<T>. The graph
	// takes ownership of the initial representation via destroy when retired.
	template <class T>
	Result create( uint32_t type, T *initial, Destroy destroy, void *context, SIRResourcePtr<T>& out, SIRResourcePermissions permissions = {} ) noexcept;

	// The caller supplies permanent, non-overlapping, preconstructed storage.
	// Slot zero contains the initial value. Storage must outlive every graph lease.
	// Fixed writes skip factory callbacks and alias checks; replacement writes
	// do not copy or initialize their destination.
	template <class T>
	Result createFixed( uint32_t nType, SIRSpan<T> rRepresentations, SIRResourcePtr<T>& rOut, SIRResourcePermissions permissions = {} ) noexcept;

	bool setPermission( SIRResourceHandle handle, Group group, uint8_t access ) noexcept;
	bool canAccess( SIRResourceHandle handle, Group group, uint8_t access ) const noexcept;
	bool validateAccess( SIRResourceHandle handle, Group group, Access access, const void *tag ) const noexcept;
	Result addDependency( SIRResourceHandle dependent, SIRResourceHandle prerequisite ) noexcept;
	bool removeDependency( SIRResourceHandle dependent, SIRResourceHandle prerequisite ) noexcept;
	bool invalidated( SIRResourceHandle handle ) const noexcept;
	// Zero means clean; nonzero is the revision of the last outstanding invalidation.
	uint64_t invalidationRevision( SIRResourceHandle handle ) const noexcept;
	bool clearInvalidation( SIRResourceHandle handle ) noexcept;
	struct Stats
	{
		uint32_t m_fixedCapacity = 0; // Zero for factory-backed resources.
		uint32_t m_published = 0;
		uint32_t m_retired = 0;
		uint32_t m_reserved = 0;
		uint64_t m_readerPins = 0;
		uint64_t m_publications = 0;
		uint64_t m_busyReservations = 0;
	};
	// Diagnostic snapshot; concurrent reader pin counts may change during sampling.
	bool getStats( SIRResourceHandle handle, Stats& rStats ) const noexcept;
	bool retain( SIRResourceHandle handle ) noexcept;
	void release( SIRResourceHandle handle ) noexcept;

	// Acquires a lease on a published representation. Readers use this to
	// retain a representation while reading. version==0 acquires the current
	// published representation.
	Result lease( SIRResourceHandle handle, Group group, uint64_t version, SIRResourceLease& out, const void **data ) noexcept;

	// Reserves an exclusive writable representation. The factory creates the
	// backing storage. fromCurrent seeds from the current published data.
	Result reserve( SIRResourceHandle handle, Group group, const void *typeTag, Factory factory, void *context, bool fromCurrent, SIRResourceReservation& reservation, void *& data ) noexcept;

	// Publishes a reserved representation, making it the current published
	// version. Previous published representation becomes retired.
	Result publish( SIRResourceHandle handle, SIRResourceReservation reservation, Group group ) noexcept;

	// Compiled access authorization. Generation and current permission masks are checked
	// again when consumed, so an administrative revocation cannot be bypassed.
	struct ExecutionGrant
	{
		SIRResourceHandle handle{};
		Group group = 0;
		Access access = Access::None;
	};
	struct PublicationReader
	{
		ExecutionGrant grant;
		SIRResourceLease *lease = nullptr;
	};
	struct Publication
	{
		SIRResourceHandle handle;
		SIRResourceReservation reservation{};
		Group group = 0;
		SIRResourceLease *lease = nullptr; // optional GPU-held lease to transfer
		const PublicationReader *readers = nullptr;
		uint32_t readerCount = 0;
		// Regeneration must not clear an invalidation newer than its admission.
		uint64_t m_expectedInvalidation = UINT64_MAX;
	};

	// Validate all entries before committing any of them. The optional leases
	// are filled as part of publication, before the new slot accepts readers.
	// Separate lease acquisitions are not a multi-resource snapshot transaction.
	Result publishBatch( SIRSpan<const Publication> publications ) noexcept;
	Result readBatch( Group group, SIRSpan<const SIRResourceReadRequest> requests, SIRSpan<SIRResourceReadGrant> grants ) noexcept;
	Result reserveBatch( Group group, SIRSpan<const SIRResourceWriteRequest> requests, SIRSpan<SIRResourceWriteGrant> grants ) noexcept;
	// Process at most budget queued metadata steps; destructors run outside the lock.
	uint32_t collect( uint32_t budget ) noexcept;
	uint64_t metadataBytes( void ) const noexcept;

	// Cancels a reservation without publishing.
	void cancel( SIRResourceHandle handle, SIRResourceReservation reservation, Group group ) noexcept;

	template <class T>
	static const void *typeTag( void ) noexcept
	{
		static const char tag = 0;
		return &tag;
	}

private:
	friend class SIRResourceLease;
	template <class T>
	friend class SIRResourcePtr;
	template <class T>
	friend class SIRResourceReadPtr;
	template <class T>
	friend class SIRResourceWritePtr;
	friend class SIRFrameExecutionGraph;
	friend class SIRFrameExecutionPlan;
	friend class SIRFrameExecutionResources;

	// Intrusive, graph-owned wait nodes. The registry guard owns list links; only
	// the atomic signal crosses into the frame execution context.
	struct ReadinessWait
	{
		ReadinessWait *m_next = nullptr;
		SIRResourceHandle m_handle{};
		std::atomic<bool> m_signaled{ false };
		std::atomic<bool> m_waiting{ false };
		SIRSemaphore *m_event = nullptr;
	};
	static constexpr uint32_t INVALID = UINT32_MAX;
	static constexpr uint32_t QUEUE_END = UINT32_MAX - 1;
	struct Record
	{
		uint32_t generation = 1;
		uint32_t type = INVALID;
		uint32_t references = 0;
		uint32_t current = INVALID;
		uint32_t readMask = 0;
		uint32_t writeMask = 0;
		uint32_t auxiliary = INVALID;
		uint32_t next = INVALID; // free list or pending collection queue
	};
	static_assert( sizeof( Record ) == 32, "Compact resource record" );
	struct VersionEntry
	{
		void *data = nullptr;
		uint64_t version = 0;
		std::atomic<uint32_t> leases{ 0 };
		uint32_t owner = INVALID;
		uint32_t next = INVALID;
		uint32_t generation = 1;
		uint32_t fixedSlot = INVALID;
		uint32_t prev = INVALID;
		uint32_t queue = INVALID;
		VersionState state = VersionState::Available;

	};
	static_assert( sizeof( void * ) != 8 || sizeof( VersionEntry ) == 48, "Compact pooled version on 64-bit targets" );
	struct Type
	{
		const void *tag = nullptr;
		Destroy destroy = nullptr;
		void *context = nullptr;
		uint32_t id = 0;
	};
	struct Auxiliary
	{
		void *context = nullptr;
		void *fixedBase = nullptr;
		size_t fixedStride = 0;
		ReadinessWait *waiters = nullptr;
		uint64_t invalidation = 0;
		uint64_t readiness = 0;
		uint64_t busy = 0;
		uint64_t visit = 0;
		uint32_t incoming = INVALID;
		uint32_t outgoing = INVALID;
		uint32_t writerSlot = INVALID;
		Group writer = SIRResourceGroupInvalid;
		uint32_t next = INVALID;
		uint32_t fixedCount = 0;
		uint32_t parkedHead = INVALID;
		uint32_t parkedTail = INVALID;
		bool destroying = false;
		bool dirty = false;
		bool customContext = false;
	};
	struct Registration
	{
		uint32_t type;
		uint32_t versions;
		void *initial;
		const void *tag;
		Destroy destroy;
		void *context;
		void *fixedBase;
		size_t fixedStride;
		SIRResourcePermissions permissions;
	};
	struct Edge
	{
		uint32_t from = INVALID;
		uint32_t to = INVALID;
		uint32_t nextIncoming = INVALID;
		uint32_t prevIncoming = INVALID;
		uint32_t nextOutgoing = INVALID;
		uint32_t prevOutgoing = INVALID;
	};
	struct FixedRange
	{
		uintptr_t begin = 0;
		uintptr_t end = 0;
		uint32_t left = INVALID;
		uint32_t right = INVALID;
		uint32_t height = 1;
	};
	Result registerResource( const Registration& registration, SIRResourceHandle& handle ) noexcept;
	Record *find( SIRResourceHandle h ) noexcept;
	const Record *find( SIRResourceHandle h ) const noexcept;
	Auxiliary *aux( Record& record ) noexcept;
	const Auxiliary *aux( const Record& record ) const noexcept;
	Auxiliary *ensureAux( Record& record ) noexcept;
	void freeAux( Record& record ) noexcept;
	void trimAux( Record& record ) noexcept;
	uint32_t typeIndex( const Registration& registration ) noexcept;
	bool fixedOverlap( uintptr_t begin, uintptr_t end ) const noexcept;
	uint32_t rangeHeight( uint32_t index ) const noexcept;
	uint32_t rotateRange( uint32_t index, bool left ) noexcept;
	uint32_t balanceRange( uint32_t index ) noexcept;
	uint32_t insertRange( uint32_t root, uint32_t index ) noexcept;
	uint32_t eraseRange( uint32_t root, uintptr_t begin ) noexcept;
	uint32_t takeVersion( uint32_t owner ) noexcept;
	void freeVersion( Record& record, uint32_t index ) noexcept;
	uint32_t versionCount( const Record& record ) const noexcept;
	bool fixedBacking( SIRResourceHandle h ) const noexcept;
	static bool permitted( const Record& rRecord, Group group, uint8_t access ) noexcept;
	bool validateAccessLocked( SIRResourceHandle handle, Group group, Access access, const void *tag ) const noexcept;

	Result leaseLocked( const ExecutionGrant& grant, uint64_t version, SIRResourceLease& out, const void **data, const void *tag = nullptr ) noexcept;
	Result leaseInternal( const ExecutionGrant& grant, uint64_t version, SIRResourceLease& out, const void **data ) noexcept;
	Result beginReservation( const ExecutionGrant& grant, const void *tag, Factory factory, SIRResourceReservation& reservation, uint64_t *busyRevision ) noexcept;
	void *buildRepresentation( SIRResourceHandle handle, SIRResourceReservation reservation, Factory factory, void *context, bool modify ) noexcept;
	Result finishReservationLocked( SIRResourceHandle handle, SIRResourceReservation reservation, Group group, void *&data ) noexcept;
	Result reserveInternal( const ExecutionGrant& grant, const void *tag, Factory factory, void *context, bool fromCurrent, SIRResourceReservation& reservation, void *&data,
							uint64_t *busyRevision = nullptr ) noexcept;
	bool validReservation( SIRResourceHandle handle, SIRResourceReservation reservation, Group group, VersionState state ) const noexcept;
	void cancelLocked( SIRResourceHandle handle, SIRResourceReservation reservation, Group group, bool preparing ) noexcept;
	void signalReadiness( Record& record ) noexcept;
	void subscribeReadiness( SIRResourceHandle handle, uint64_t observed, ReadinessWait& wait ) noexcept;
	void unsubscribeReadiness( ReadinessWait& wait ) noexcept;
	void attachLease( SIRResourceHandle handle, uint32_t slot, SIRResourceLease& lease ) noexcept;
	Result validatePublication( const Publication& publication ) noexcept;
	void commitPublication( const Publication& publication ) noexcept;
	void unlease( SIRResourceHandle h, uint32_t slot, uint64_t version ) noexcept;
	void enqueue( uint32_t resource ) noexcept;
	void enqueueVersion( uint32_t version ) noexcept;
	void resumeRetirement( Record& record ) noexcept;
	bool trimPage( void ) noexcept;
	void scheduleRetirement( uint32_t resource ) noexcept;
	void unlinkEdge( uint32_t edge ) noexcept;
	void invalidate( SIRSpan<const Publication> publications ) noexcept;
	// Private sparse indexed storage. Directory changes are protected by m_mutex.
	template <typename T>
	class Pool
	{
		static constexpr uint32_t PAGE_SIZE = 256;
		static constexpr uint64_t EMPTY_PAGE_GRACE = 3;
		struct Page
		{
			T *pData = nullptr;
			uint64_t freeBits[4] = { UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX };
			uint32_t generation = 0;
			uint32_t count = 0;
			uint32_t next = INVALID, prev = INVALID;
			uint32_t emptyNext = INVALID, emptyPrev = INVALID;
			uint64_t emptyEpoch = 0;
		};
	public:
		explicit Pool( const SIRContainerAllocator *pAllocator ) noexcept : m_pages( pAllocator )
		{
		}
		~Pool( void ) noexcept
		{
			clear();
		}
		T& operator[]( uint32_t i ) noexcept
		{
			return m_pages[i / PAGE_SIZE].pData[i % PAGE_SIZE];
		}
		const T& operator[]( uint32_t i ) const noexcept
		{
			return m_pages[i / PAGE_SIZE].pData[i % PAGE_SIZE];
		}
		bool contains( uint32_t i ) const noexcept
		{
			if ( i / PAGE_SIZE >= m_pages.size() ) {
				return false;
			}
			const Page& p = m_pages[i / PAGE_SIZE];
			return p.pData && !( p.freeBits[( i % PAGE_SIZE ) / 64] & ( UINT64_C( 1 ) << ( i % 64 ) ) );
		}
		uint32_t take( uint32_t *pGeneration = nullptr ) noexcept
		{
			if ( m_available == INVALID && !grow() ) {
				return INVALID;
			}
			const uint32_t iPage = m_available;
			Page& p = m_pages[iPage];
			if ( !p.count ) {
				unlinkEmpty( iPage );
			}
			uint32_t iWord = 0;
			while ( !p.freeBits[iWord] ) {
				++iWord;
			}
			const uint32_t iBit = SIRBitOps::firstBit( p.freeBits[iWord] );
			p.freeBits[iWord] &= ~( UINT64_C( 1 ) << iBit );
			++p.count;
			if ( pGeneration ) {
				*pGeneration = ++p.generation;
			}
			if ( p.count == PAGE_SIZE || p.generation == UINT32_MAX ) {
				unlinkAvailable( iPage );
			}
			return iPage * PAGE_SIZE + iWord * 64 + iBit;
		}
		void release( uint32_t i ) noexcept
		{
			const uint32_t iPage = i / PAGE_SIZE;
			Page& p = m_pages[iPage];
			T& r = p.pData[i % PAGE_SIZE];
			r.~T();
			new ( &r ) T{};
			p.freeBits[( i % PAGE_SIZE ) / 64] |= UINT64_C( 1 ) << ( i % 64 );
			if ( p.count == PAGE_SIZE && p.generation != UINT32_MAX ) {
				linkAvailable( iPage );
			}
			if ( !--p.count ) {
				linkEmpty( iPage );
			}
		}
		bool trim( void ) noexcept
		{
			if ( m_empty == INVALID ) {
				return false;
			}
			const uint32_t i = m_emptyTail;
			Page& p = m_pages[i];
			if ( p.generation != UINT32_MAX && ( m_emptyCount <= 1 || m_epoch - p.emptyEpoch < EMPTY_PAGE_GRACE ) ) {
				return false;
			}
			unlinkEmpty( i );
			if ( p.generation != UINT32_MAX ) {
				unlinkAvailable( i );
			}
			freePage( p );
			if ( p.generation != UINT32_MAX ) {
				p.next = m_tombstone;
				m_tombstone = i;
			}
			return true;
		}
		void clear( void ) noexcept
		{
			for ( Page& p : m_pages ) {
				if ( p.pData ) {
					freePage( p );
				}
			}
			m_pages.clear();
			m_pages.shrink_to_fit();
			m_available = m_empty = m_emptyTail = m_tombstone = INVALID;
			m_emptyCount = 0;
		}
		// A short idle grace period avoids freeing pages between repeated frame batches.
		void advanceMaintenance( void ) noexcept
		{
			if ( m_epoch != UINT64_MAX ) {
				++m_epoch;
			}
		}
		uint64_t bytes( void ) const noexcept
		{
			return uint64_t( m_pages.capacity() ) * sizeof( Page ) + uint64_t( m_resident ) * PAGE_SIZE * sizeof( T );
		}
	private:
		void linkAvailable( uint32_t i ) noexcept
		{
			Page& p = m_pages[i];
			p.prev = INVALID;
			p.next = m_available;
			if ( m_available != INVALID ) {
				m_pages[m_available].prev = i;
			}
			m_available = i;
		}
		void unlinkAvailable( uint32_t i ) noexcept
		{
			Page& p = m_pages[i];
			if ( p.prev != INVALID ) {
				m_pages[p.prev].next = p.next;
			} else {
				m_available = p.next;
			}
			if ( p.next != INVALID ) {
				m_pages[p.next].prev = p.prev;
			}
			p.next = p.prev = INVALID;
		}
		void linkEmpty( uint32_t i ) noexcept
		{
			Page& p = m_pages[i];
			p.emptyPrev = INVALID;
			p.emptyNext = m_empty;
			if ( m_empty != INVALID ) {
				m_pages[m_empty].emptyPrev = i;
			} else {
				m_emptyTail = i;
			}
			m_empty = i;
			p.emptyEpoch = m_epoch;
			++m_emptyCount;
		}
		void unlinkEmpty( uint32_t i ) noexcept
		{
			Page& p = m_pages[i];
			if ( p.emptyPrev != INVALID ) {
				m_pages[p.emptyPrev].emptyNext = p.emptyNext;
			} else {
				m_empty = p.emptyNext;
			}
			if ( p.emptyNext != INVALID ) {
				m_pages[p.emptyNext].emptyPrev = p.emptyPrev;
			} else {
				m_emptyTail = p.emptyPrev;
			}
			p.emptyNext = p.emptyPrev = INVALID;
			--m_emptyCount;
		}
		bool grow( void ) noexcept
		{
			uint32_t i = m_tombstone;
			if ( i == INVALID ) {
				if ( m_pages.size() >= QUEUE_END / PAGE_SIZE || !m_pages.push_back( Page{} ) ) {
					return false;
				}
				i = m_pages.size() - 1;
				m_tombstone = i;
			}
			Page& p = m_pages[i];
			void *pStorage = nullptr;
			if ( !SIRRawStorage::tryAllocate( m_pages.get_allocator(), PAGE_SIZE * sizeof( T ), alignof( T ), &pStorage ) ) {
				return false;
			}
			m_tombstone = p.next;
			p.pData = static_cast<T *>( pStorage );
			for ( uint32_t j = 0; j < PAGE_SIZE; ++j ) {
				new ( p.pData + j ) T{};
			}
			++m_resident;
			linkAvailable( i );
			linkEmpty( i );
			return true;
		}
		void freePage( Page& p ) noexcept
		{
			for ( uint32_t j = 0; j < PAGE_SIZE; ++j ) {
				p.pData[j].~T();
			}
			SIRRawStorage::deallocate( m_pages.get_allocator(), p.pData, PAGE_SIZE * sizeof( T ), alignof( T ) );
			p.pData = nullptr;
			--m_resident;
		}
		SIRVector<Page> m_pages;
		uint32_t m_available = INVALID, m_empty = INVALID, m_emptyTail = INVALID, m_tombstone = INVALID;
		uint64_t m_epoch = 0;
		uint32_t m_resident = 0, m_emptyCount = 0;
	};
	const SIRContainerAllocator *m_pAllocator;
	mutable SIRReadMostlyMutex m_mutex;
	Pool<Record> m_records;
	Pool<VersionEntry> m_versions;
	Pool<Auxiliary> m_auxiliary;
	SIRVector<Type> m_types;
	Pool<Edge> m_edges;
	Pool<FixedRange> m_fixedRanges;
	SIRVector<uint32_t> m_batchSlots;
	SIRVector<SIRResourceLease *> m_batchLeases;
	uint32_t m_rangeRoot = INVALID;
	uint32_t m_queueHead = INVALID;
	uint32_t m_queueTail = INVALID;
	uint32_t m_versionHead = INVALID;
	uint32_t m_versionTail = INVALID;
	uint32_t m_live = 0;
	uint32_t m_collectTurn = 0;
	uint64_t m_visit = 0;
	uint64_t m_revision = 0;
	uint64_t m_readiness = 0;
	bool m_initialized = false;
	bool m_everInitialized = false;
};

struct SIRResourceReadRequest
{
	SIRResourceHandle m_handle{};
	const void *m_pTypeTag = nullptr;
	SIRResourceVersion m_nVersion = 0;
};
struct SIRResourceReadGrant
{
	SIRResourceLease m_lease;
	const void *m_pData = nullptr;
};
struct SIRResourceWriteRequest
{
	SIRResourceHandle m_handle{};
	const void *m_pTypeTag = nullptr;
	SIRResourceGraph::Factory m_pFactory = nullptr;
	void *m_pContext = nullptr;
	bool m_bModify = false;
};
struct SIRResourceWriteGrant
{
	SIRResourceReservation m_reservation{};
	void *m_pData = nullptr;
};

#include <Resources/SIRResourcePtr.h>
template <class T>
SIRResourceGraph::Result SIRResourceGraph::create( uint32_t type, T *initial, Destroy destroy, void *context, SIRResourcePtr<T>& out, SIRResourcePermissions permissions ) noexcept
{
	if ( out || !destroy ) {
		return Result::Invalid;
	}
	SIRResourceHandle handle{};
	const Result eResult = registerResource( { type, 0, initial, typeTag<T>(), destroy, context, nullptr, 0, permissions }, handle );
	if ( eResult == Result::Ok ) {
		out.m_graph = this;
		out.m_handle = handle;
	}
	return eResult;
}

template <class T>
SIRResourceGraph::Result SIRResourceGraph::createFixed( uint32_t nType, SIRSpan<T> rRepresentations, SIRResourcePtr<T>& rOut, SIRResourcePermissions permissions ) noexcept
{
	static_assert( std::is_trivially_copyable<T>::value && !std::is_const<T>::value, "Fixed versions require mutable trivial storage" );
	if ( rOut || rRepresentations.size() > UINT32_MAX || !rRepresentations.data() ) {
		return Result::Invalid;
	}
	const uint32_t nVersions = static_cast<uint32_t>( rRepresentations.size() );
	SIRResourceHandle handle{};
	const Result eResult = registerResource( { nType, nVersions, rRepresentations.data(), typeTag<T>(), nullptr, nullptr, rRepresentations.data(), sizeof( T ), permissions }, handle );
	if ( eResult == Result::Ok ) {
		rOut.m_graph = this;
		rOut.m_handle = handle;
	}
	return eResult;
}

#endif // __SIR_RESOURCE_GRAPH_H__
