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

#ifndef __SIR_RESOURCE_DELTA_POOL_H__
#define __SIR_RESOURCE_DELTA_POOL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Resources/SIRResourcePagePool.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Containers/Views/SIRSpan.h>
#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <type_traits>
#include <atomic>

// Fixed-capacity, record-level changes over a page-COW snapshot. Change lists
// describe the delta from the immediate parent, not from the initial version.
// One writer owns a staging snapshot; published snapshots are read-only.
template <class T>
class SIRResourceDeltaPool
{
	static_assert( std::is_trivially_copyable<T>::value, "Delta records require trivial byte storage" );

public:
	struct Config
	{
		uint32_t m_records = 0;
		uint32_t m_physicalPages = 0;
		uint32_t m_pageBytes = 0;
		uint32_t m_snapshots = 0;
		uint32_t m_maxChanges = 0;
	};

	// A versioned record view backed by the page pool and its bounded dirty list.
	class Snapshot
	{
	public:
		explicit Snapshot( const SIRContainerAllocator *pAllocator ) noexcept : m_changes( pAllocator ), m_dirty( pAllocator )
		{
		}
		Snapshot( Snapshot&& ) noexcept = default;
		Snapshot& operator=( Snapshot&& ) noexcept = default;

		bool read( uint32_t nIndex, T& rValue ) const noexcept
		{
			if ( !m_pages || nIndex >= m_pool->m_config.m_records ) {
				return false;
			}
			const uint32_t nSlot = nIndex % m_pool->m_recordsPerPage;
			const uint8_t *pPage = static_cast<const uint8_t *>( m_pages->readPage( nIndex / m_pool->m_recordsPerPage ) );
			if ( !pPage || !pPage[nSlot] ) {
				return false;
			}
			SIRMemoryOps::copyBytes( &rValue, pPage + m_pool->m_recordsPerPage + size_t( nSlot ) * sizeof( T ), sizeof( T ) );
			return true;
		}

		bool set( uint32_t nIndex, const T& rValue ) noexcept
		{
			return modify( nIndex, &rValue );
		}
		bool erase( uint32_t nIndex ) noexcept
		{
			return modify( nIndex, nullptr );
		}
		SIRSpan<const uint32_t> changes( void ) const noexcept
		{
			return SIRSpan<const uint32_t>( m_changes.data(), m_changes.size() );
		}

	private:
		friend class SIRResourceDeltaPool;
		// A page stores one presence byte per record followed by tightly packed payloads.
		// Check the distinct-change budget before asking the COW pool for writable backing.
		// Only the first successful modification of an index appends to the change list;
		// subsequent edits update the same record without consuming another entry.
		// Deleting an absent record is a no-op, not a change to report.
		bool modify( uint32_t nIndex, const T *pValue ) noexcept
		{
			if ( !m_pages || nIndex >= m_pool->m_config.m_records ) {
				return false;
			}
			const uint32_t nSlot = nIndex % m_pool->m_recordsPerPage;
			const uint32_t nPage = nIndex / m_pool->m_recordsPerPage;
			const uint64_t nMask = UINT64_C( 1 ) << ( nIndex % 64 );
			uint64_t& rWord = m_dirty[nIndex / 64];
			const bool bFirst = !( rWord & nMask );
			if ( bFirst && m_changes.size() >= m_pool->m_config.m_maxChanges ) {
				m_pool->m_changeCapacityFailures.fetch_add( 1, std::memory_order_relaxed );
				return false;
			}
			const uint8_t *pOld = static_cast<const uint8_t *>( m_pages->readPage( nPage ) );
			if ( !pValue && ( !pOld || !pOld[nSlot] ) ) {
				return true;
			}
			uint8_t *pPage = static_cast<uint8_t *>( m_pages->writePage( nPage ) );
			if ( !pPage ) {
				return false;
			}
			if ( pValue ) {
				SIRMemoryOps::copyBytes( pPage + m_pool->m_recordsPerPage + size_t( nSlot ) * sizeof( T ), pValue, sizeof( T ) );
			}
			pPage[nSlot] = pValue ? 1 : 0;
			if ( bFirst ) {
				m_changes.emplace_back_reserved( nIndex );
				rWord |= nMask;
			}
			return true;
		}
		SIRResourceDeltaPool *m_pool = nullptr;
		SIRResourcePagePool::Snapshot *m_pages = nullptr;
		SIRVector<uint32_t> m_changes;
		SIRVector<uint64_t> m_dirty;
	};

	explicit SIRResourceDeltaPool( const SIRContainerAllocator *pAllocator ) noexcept : m_allocator( pAllocator ), m_pages( pAllocator ), m_snapshots( pAllocator )
	{
	}
	SIRResourceDeltaPool( const SIRResourceDeltaPool& ) = delete;
	SIRResourceDeltaPool& operator=( const SIRResourceDeltaPool& ) = delete;

	bool initialize( const Config& rConfig ) noexcept
	{
		if ( m_initialized || !m_snapshots.empty() || !rConfig.m_records ) {
			return false;
		}
		if ( !rConfig.m_maxChanges || rConfig.m_maxChanges > rConfig.m_records || !rConfig.m_snapshots ) {
			return false;
		}
		m_recordsPerPage = rConfig.m_pageBytes / ( sizeof( T ) + 1 );
		if ( !m_recordsPerPage ) {
			return false;
		}
		const uint32_t nVirtual = 1 + ( rConfig.m_records - 1 ) / m_recordsPerPage;
		if ( !m_snapshots.reserve( rConfig.m_snapshots ) || !m_pages.initialize( { nVirtual, rConfig.m_physicalPages, rConfig.m_pageBytes, rConfig.m_snapshots } ) ) {
			return false;
		}
		for ( uint32_t i = 0; i < rConfig.m_snapshots; ++i ) {
			if ( !m_snapshots.emplace_back( m_allocator ) ) {
				return false;
			}
			Snapshot& rSlot = m_snapshots.back();
			if ( !rSlot.m_changes.reserve( rConfig.m_maxChanges ) || !rSlot.m_dirty.resize( 1 + ( rConfig.m_records - 1 ) / 64 ) ) {
				return false;
			}
			rSlot.m_pool = this;
			for ( uint64_t& rWord : rSlot.m_dirty ) {
				rWord = 0;
			}
		}
		m_config = rConfig;
		m_initialized = true;
		return true;
	}

	Snapshot *create( const Snapshot *pSource = nullptr ) noexcept
	{
		SIRScopedLock<SIRMutex> lock( m_mutex );
		if ( !m_initialized || ( pSource && pSource->m_pool != this ) ) {
			return nullptr;
		}
		if ( pSource && !pSource->m_pages ) {
			return nullptr;
		}
		for ( Snapshot& rSlot : m_snapshots ) {
			if ( rSlot.m_pages ) {
				continue;
			}
			rSlot.m_pages = m_pages.create( pSource ? pSource->m_pages : nullptr );
			return rSlot.m_pages ? &rSlot : nullptr;
		}
		return nullptr;
	}

	static void *factory( const void *pSource, void *pContext ) noexcept
	{
		return pContext ? static_cast<SIRResourceDeltaPool *>( pContext )->create( static_cast<const Snapshot *>( pSource ) ) : nullptr;
	}

	static void destroy( void *pSnapshot, void *pContext ) noexcept
	{
		if ( pSnapshot && pContext ) {
			static_cast<SIRResourceDeltaPool *>( pContext )->retire( *static_cast<Snapshot *>( pSnapshot ) );
		}
	}

	uint64_t copiedBytes( void ) noexcept
	{
		return m_pages.copiedBytes();
	}
	uint32_t activePages( void ) noexcept
	{
		return m_pages.activePages();
	}
	SIRResourcePagePool::Stats getPageStats( void ) noexcept
	{
		return m_pages.getStats();
	}
	uint64_t changeCapacityFailures( void ) const noexcept
	{
		return m_changeCapacityFailures.load( std::memory_order_relaxed );
	}

private:
	// Lock order is delta pool then page pool, matching snapshot creation. Clear only
	// dirty words referenced by the old change list; the recycled snapshot starts
	// with an empty delta even when its parent contains many populated records.
	void retire( Snapshot& rSlot ) noexcept
	{
		SIRScopedLock<SIRMutex> lock( m_mutex );
		if ( rSlot.m_pool != this || !rSlot.m_pages ) {
			return;
		}
		SIRResourcePagePool::destroy( rSlot.m_pages, &m_pages );
		rSlot.m_pages = nullptr;
		for ( uint32_t nIndex : rSlot.m_changes ) {
			rSlot.m_dirty[nIndex / 64] = 0;
		}
		rSlot.m_changes.clear();
	}

	const SIRContainerAllocator *m_allocator;
	SIRMutex m_mutex;
	SIRResourcePagePool m_pages;
	SIRVector<Snapshot> m_snapshots;
	Config m_config{};
	uint32_t m_recordsPerPage = 0;
	std::atomic<uint64_t> m_changeCapacityFailures{ 0 };
	bool m_initialized = false;
};

#endif // __SIR_RESOURCE_DELTA_POOL_H__
