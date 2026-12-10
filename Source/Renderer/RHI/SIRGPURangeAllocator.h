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

#ifndef __SIR_GPU_RANGE_ALLOCATOR_H__
#define __SIR_GPU_RANGE_ALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRGPUMemoryManager.h"
#include <cstdint>
#include <vector>

// SIRReference implementation: fixed physical pool suballocation, free-list
// coalescing and deferred release. Real SIR integration replaces std::vector
// with existing engine containers. No GPU calls are performed here.
class SIRGPURangeAllocator
{
public:
	struct SIRAllocation
	{
		uint32_t slot = UINT32_MAX;
		uint32_t generation = 0;
		SIRMemoryRange range{};
	};

	explicit SIRGPURangeAllocator( uint64_t capacity )
		: m_capacity( capacity )
	{
		if ( capacity > 0 ) {
			m_free.push_back( { 0, capacity } );
		}
	}

	SIRGPUMemoryResult Allocate( uint64_t bytes, uint64_t alignment, SIRAllocation& out )
	{
		out = {};
		if ( bytes == 0 || alignment == 0 ) {
			return SIRGPUMemoryResult::InvalidArgument;
		}
		for ( size_t index = 0; index < m_free.size(); ++index ) {
			uint64_t start = 0;
			if ( !SIRAlignUp( m_free[index].offsetBytes, alignment, start ) ) {
				continue;
			}
			const SIRMemoryRange space = m_free[index];
			const uint64_t leading = start - space.offsetBytes;
			if ( leading > space.sizeBytes || bytes > space.sizeBytes - leading ) {
				continue;
			}
			const uint64_t trailing = space.sizeBytes - leading - bytes;
			m_free.erase( m_free.begin() + static_cast<std::ptrdiff_t>( index ) );
			if ( trailing ) {
				m_free.insert( m_free.begin() + static_cast<std::ptrdiff_t>( index ), { start + bytes, trailing } );
			}
			if ( leading ) {
				m_free.insert( m_free.begin() + static_cast<std::ptrdiff_t>( index ), { space.offsetBytes, leading } );
			}
			uint32_t handle = UINT32_MAX;
			for ( uint32_t i = 0; i < m_records.size(); ++i ) {
				if ( !m_records[i].live && !m_records[i].retired ) {
					handle = i;
					break;
				}
			}
			if ( handle == UINT32_MAX ) {
				handle = static_cast<uint32_t>( m_records.size() );
				m_records.push_back( {} );
			}
			SIRRecord& record = m_records[handle];
			++record.generation;
			if ( record.generation == 0 ) {
				++record.generation;
			}
			record.range = { start, bytes };
			record.live = true;
			out = { handle, record.generation, record.range };
			m_used += bytes;
			return SIRGPUMemoryResult::Ok;
		}
		return SIRGPUMemoryResult::OutOfMemory;
	}

	// Retirement is required even if a logical resource is already destroyed.
	// required.values are actual last-use submission fence values for each queue.
	SIRGPUMemoryResult Retire( const SIRAllocation& allocation, const SIRGPUQueueProgress& required )
	{
		if ( !IsLive( allocation ) ) {
			return SIRGPUMemoryResult::InvalidState;
		}
		SIRRecord& record = m_records[allocation.slot];
		record.live = false;
		record.retired = true;
		for ( uint32_t i = 0; i < 3; ++i ) {
			record.required[i] = required.completed[i];
		}
		return SIRGPUMemoryResult::Ok;
	}

	uint32_t Collect( const SIRGPUQueueProgress& completed )
	{
		uint32_t released = 0;
		for ( SIRRecord& record : m_records ) {
			if ( !record.retired || !completed.ReachedAll( record.required ) ) {
				continue;
			}
			const SIRMemoryRange range = record.range;
			record.retired = false;
			m_used -= range.sizeBytes;
			InsertFreeRange( range );
			++released;
		}
		return released;
	}

	bool IsLive( const SIRAllocation& allocation ) const
	{
		if ( allocation.slot >= m_records.size() ) {
			return false;
		}
		const SIRRecord& record = m_records[allocation.slot];
		return record.live && record.generation == allocation.generation && record.range.offsetBytes == allocation.range.offsetBytes &&
			   record.range.sizeBytes == allocation.range.sizeBytes;
	}

	uint64_t UsedBytes() const
	{
		return m_used;
	}

	uint64_t CapacityBytes() const
	{
		return m_capacity;
	}

	uint64_t FreeBytes() const
	{
		return m_capacity - m_used;
	}

	uint64_t LargestFreeRange() const
	{
		uint64_t largest = 0;
		for ( const SIRMemoryRange& range : m_free ) {
			if ( range.sizeBytes > largest ) {
				largest = range.sizeBytes;
			}
		}
		return largest;
	}

private:
	struct SIRRecord
	{
		SIRMemoryRange range{};
		uint64_t required[3] = {};
		uint32_t generation = 0;
		bool live = false;
		bool retired = false;
	};

	void InsertFreeRange( SIRMemoryRange range )
	{
		size_t index = 0;
		while ( index < m_free.size() && m_free[index].offsetBytes < range.offsetBytes ) {
			++index;
		}
		m_free.insert( m_free.begin() + static_cast<std::ptrdiff_t>( index ), range );
		if ( index > 0 && m_free[index - 1].offsetBytes + m_free[index - 1].sizeBytes == m_free[index].offsetBytes ) {
			m_free[index - 1].sizeBytes += m_free[index].sizeBytes;
			m_free.erase( m_free.begin() + static_cast<std::ptrdiff_t>( index ) );
			--index;
		}
		if ( index + 1 < m_free.size() && m_free[index].offsetBytes + m_free[index].sizeBytes == m_free[index + 1].offsetBytes ) {
			m_free[index].sizeBytes += m_free[index + 1].sizeBytes;
			m_free.erase( m_free.begin() + static_cast<std::ptrdiff_t>( index + 1 ) );
		}
	}

	uint64_t m_capacity = 0;
	uint64_t m_used = 0;
	std::vector<SIRMemoryRange> m_free;
	std::vector<SIRRecord> m_records;
};

#endif // __SIR_GPU_RANGE_ALLOCATOR_H__
