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

#ifndef __SIR_GPU_BUDGET_MANAGER_H__
#define __SIR_GPU_BUDGET_MANAGER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRGPUMemoryManager.h"
#include <cstdint>
#include <vector>

// One authority for reservations across all pools sharing a memory heap/segment.
// Backend-reported OS budgets are inputs (SetHeapBudget); capacity reservations
// are engine accounting, not claims of driver-enforced physical residency.
class SIRGPUBudgetManager
{
public:
	struct SIRPool
	{
		uint32_t heap = UINT32_MAX;
		SIRGPUMemoryClass memoryClass = SIRGPUMemoryClass::DeviceLocal;
		uint64_t committed = 0;
		uint64_t reserved = 0;
	};

	struct SIRHeap
	{
		uint64_t budget = 0;
		uint64_t committed = 0;
		uint64_t reserved = 0;
	};

	uint32_t AddHeap( uint64_t budget )
	{
		m_heaps.push_back( { budget, 0, 0 } );
		return static_cast<uint32_t>( m_heaps.size() - 1 );
	}

	uint32_t AddPool( uint32_t heap, SIRGPUMemoryClass type )
	{
		if ( heap >= m_heaps.size() ) {
			return UINT32_MAX;
		}
		m_pools.push_back( { heap, type, 0, 0 } );
		return static_cast<uint32_t>( m_pools.size() - 1 );
	}

	SIRGPUMemoryResult Reserve( uint32_t poolIndex, uint64_t bytes )
	{
		if ( poolIndex >= m_pools.size() || bytes == 0 ) {
			return SIRGPUMemoryResult::InvalidArgument;
		}
		SIRPool& pool = m_pools[poolIndex];
		SIRHeap& heap = m_heaps[pool.heap];
		if ( heap.committed > heap.budget || heap.reserved > heap.budget - heap.committed || bytes > heap.budget - heap.committed - heap.reserved ) {
			return SIRGPUMemoryResult::OutOfBudget;
		}
		pool.reserved += bytes;
		heap.reserved += bytes;
		return SIRGPUMemoryResult::Ok;
	}

	SIRGPUMemoryResult Commit( uint32_t poolIndex, uint64_t bytes )
	{
		if ( poolIndex >= m_pools.size() || bytes == 0 || m_pools[poolIndex].reserved < bytes ) {
			return SIRGPUMemoryResult::InvalidArgument;
		}
		SIRPool& pool = m_pools[poolIndex];
		SIRHeap& heap = m_heaps[pool.heap];
		pool.reserved -= bytes;
		heap.reserved -= bytes;
		pool.committed += bytes;
		heap.committed += bytes;
		return SIRGPUMemoryResult::Ok;
	}

	SIRGPUMemoryResult Cancel( uint32_t poolIndex, uint64_t bytes )
	{
		if ( poolIndex >= m_pools.size() || bytes == 0 || m_pools[poolIndex].reserved < bytes ) {
			return SIRGPUMemoryResult::InvalidArgument;
		}
		SIRPool& pool = m_pools[poolIndex];
		SIRHeap& heap = m_heaps[pool.heap];
		pool.reserved -= bytes;
		heap.reserved -= bytes;
		return SIRGPUMemoryResult::Ok;
	}

	SIRGPUMemoryResult Release( uint32_t poolIndex, uint64_t bytes )
	{
		if ( poolIndex >= m_pools.size() || bytes == 0 || m_pools[poolIndex].committed < bytes ) {
			return SIRGPUMemoryResult::InvalidArgument;
		}
		SIRPool& pool = m_pools[poolIndex];
		SIRHeap& heap = m_heaps[pool.heap];
		pool.committed -= bytes;
		heap.committed -= bytes;
		return SIRGPUMemoryResult::Ok;
	}

	bool SetHeapBudget( uint32_t heap, uint64_t budget )
	{
		if ( heap >= m_heaps.size() ) {
			return false;
		}
		m_heaps[heap].budget = budget;
		return true;
	}

	const SIRHeap *InspectHeap( uint32_t index ) const
	{
		return index < m_heaps.size() ? &m_heaps[index] : nullptr;
	}

	const SIRPool *InspectPool( uint32_t index ) const
	{
		return index < m_pools.size() ? &m_pools[index] : nullptr;
	}

private:
	std::vector<SIRHeap> m_heaps;
	std::vector<SIRPool> m_pools;
};

#endif // __SIR_GPU_BUDGET_MANAGER_H__
