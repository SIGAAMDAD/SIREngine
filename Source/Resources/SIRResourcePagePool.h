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

#ifndef __SIR_RESOURCE_PAGE_POOL_H__
#define __SIR_RESOURCE_PAGE_POOL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/PageTables/SIRPageTable.h>
#include <Core/Containers/Bitwise/SIRBitVector.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Core/Memory/Storage/SIRRawStorage.h>

// Bounded page-level copy-on-write backing for a GRDG resource. A snapshot owns
// only its page-table entries; immutable physical pages may be shared across versions.
// The graph must retire all snapshots before destroying their pool.
class SIRResourcePagePool
{
public:
	struct Config
	{
		uint32_t virtualPages = 0;
		uint32_t physicalPages = 0;
		uint32_t pageBytes = 0;
		uint32_t snapshots = 0;
	};

	// One version of the virtual page mapping; owns references to physical pages.
	// The pool performs copy-on-write when a shared physical page is modified.
	class Snapshot
	{
	public:
		explicit Snapshot( const SIRContainerAllocator *allocator ) noexcept : m_table( allocator ), m_mappedPages( allocator )
		{
		}
		Snapshot( Snapshot&& ) noexcept = default;
		Snapshot& operator=( Snapshot&& ) noexcept = default;
		const void *readPage( uint32_t page ) const noexcept;
		void *writePage( uint32_t page ) noexcept;
		bool discardPage( uint32_t page ) noexcept;

	private:
		friend class SIRResourcePagePool;
		SIRPageTable<uint32_t, true, false> m_table;
		SIRBitVector m_mappedPages;
		SIRResourcePagePool *m_pool = nullptr;
		bool m_live = false;
	};

	explicit SIRResourcePagePool( const SIRContainerAllocator *allocator ) noexcept;
	~SIRResourcePagePool( void ) noexcept;
	SIRResourcePagePool( const SIRResourcePagePool& ) = delete;
	SIRResourcePagePool& operator=( const SIRResourcePagePool& ) = delete;
	bool initialize( const Config& config ) noexcept;
	Snapshot *create( const Snapshot *source = nullptr ) noexcept;
	static void *factory( const void *source, void *context ) noexcept;
	static void destroy( void *snapshot, void *context ) noexcept;
	uint32_t activePages( void ) noexcept;
	uint32_t peakPages( void ) noexcept;
	uint64_t copiedBytes( void ) noexcept;
	struct Stats
	{
		uint32_t m_capacityPages = 0;
		uint32_t m_activePages = 0;
		uint32_t m_peakPages = 0;
		uint32_t m_sharedPages = 0;
		uint32_t m_activeSnapshots = 0;
		uint64_t m_copiedBytes = 0;
		uint64_t m_capacityFailures = 0;
	};
	Stats getStats( void ) noexcept;

private:
	struct CloneVisitor
	{
		SIRResourcePagePool& m_pool;
		Snapshot& m_destination;
		const Snapshot& m_source;
		void operator()( uint32_t iPage ) const noexcept;
	};
	struct RetireVisitor
	{
		SIRResourcePagePool& m_pool;
		Snapshot& m_snapshot;
		void operator()( uint32_t iPage ) const noexcept;
	};
	void retire( Snapshot& snapshot ) noexcept;
	void releasePage( uint32_t physical ) noexcept;
	void *physicalPage( uint32_t physical ) const noexcept;
	const SIRContainerAllocator *m_allocator;
	SIRMutex m_mutex;
	Config m_config{};
	SIRVector<Snapshot> m_snapshots;
	SIRVector<uint32_t> m_pins, m_freePages;
	void *m_data = nullptr;
	uint32_t m_peakPages = 0;
	uint64_t m_copiedBytes = 0;
	uint64_t m_capacityFailures = 0;
	bool m_initialized = false;
};

#endif // __SIR_RESOURCE_PAGE_POOL_H__
