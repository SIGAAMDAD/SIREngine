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

#ifndef __SIR_RESOURCE_MAPPED_FILE_POOL_H__
#define __SIR_RESOURCE_MAPPED_FILE_POOL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/VFS/Files/SIRVFSFile.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <Core/Memory/Storage/SIRStorageTypes.h>
#include <Core/Containers/Views/SIRSpan.h>

struct SIRResourceMappedFileRequest
{
	SIRVFSFile *m_file = nullptr;
	uint64_t m_offset = 0;
	uint64_t m_bytes = 0;
};

// Immutable file views. The VFS handle is borrowed only while mapping; the
// file content must remain immutable and untruncated through all GRDG leases.
// Slot storage is preallocated; OS mappings are created on streaming paths.
class SIRResourceMappedFilePool
{
public:
	// A pool-owned read-only mapping; its lease keeps the mapped bytes alive.
	class View
	{
	public:
		SIRSpan<const uint8_t, uint64_t> bytes( void ) const noexcept
		{
			return SIRSpan<const uint8_t, uint64_t>( m_mapping.getData(), m_mapping.getSize() );
		}

	private:
		friend class SIRResourceMappedFilePool;
		SIRPlatformFileMapping m_mapping{};
		uint64_t m_charge = 0;
		SIRResourceMappedFilePool *m_owner = nullptr;
	};
	struct FactoryContext
	{
		SIRResourceMappedFilePool *m_pool = nullptr;
		SIRResourceMappedFileRequest m_request{};
	};
	struct Stats
	{
		uint64_t m_mappedBytes = 0;
		uint64_t m_peakMappedBytes = 0;
		uint64_t m_budgetBytes = 0;
		uint32_t m_activeViews = 0;
		uint32_t m_peakViews = 0;
		uint64_t m_capacityFailures = 0;
	};

	explicit SIRResourceMappedFilePool( const SIRContainerAllocator *pAllocator ) noexcept;
	~SIRResourceMappedFilePool( void ) noexcept;
	SIRResourceMappedFilePool( const SIRResourceMappedFilePool& ) = delete;
	SIRResourceMappedFilePool& operator=( const SIRResourceMappedFilePool& ) = delete;
	bool initialize( uint32_t nViews, uint64_t nMappingBudget ) noexcept;
	View *create( const SIRResourceMappedFileRequest& rRequest ) noexcept;
	void retire( View& rView ) noexcept;
	Stats getStats( void ) noexcept;
	static void *factory( const void *pSource, void *pContext ) noexcept;
	static void destroy( void *pView, void *pPool ) noexcept;

private:
	bool chargeFor( const SIRResourceMappedFileRequest& rRequest, uint64_t& rCharge ) const noexcept;
	const SIRContainerAllocator *m_allocator;
	SIRMutex m_mutex;
	View *m_views = nullptr;
	uint32_t m_capacity = 0;
	uint64_t m_alignment = 0;
	uint64_t m_pageBytes = 0;
	Stats m_stats{};
};

#endif // __SIR_RESOURCE_MAPPED_FILE_POOL_H__
