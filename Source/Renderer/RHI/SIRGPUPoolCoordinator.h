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

#ifndef __SIR_GPU_POOL_COORDINATOR_H__
#define __SIR_GPU_POOL_COORDINATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRGPUBudgetManager.h"
#include <cstdint>
#include <vector>

// BEGINNER'S GUIDE
// ================
// This class is the arena accountant, not the page-cache frame coordinator.
// Before a backend creates GPU storage, it reserves room in an engine budget.
// After creation, it commits the actual reported allocation size. If any step
// fails, it destroys partial native storage and returns the reserved budget.
//
// "Single-writer" means one owning thread must call Create/Destroy; there is
// no internal locking. A SIRRecord remembers each live backend and how much budget
// must eventually be returned. Destroy() returns that budget only after the
// caller has proven that all GPU work using the arena has finished.
//
// Native GetStats may be an estimate on implicit-driver APIs. This accounts for
// engine allocations, not third-party driver or operating-system allocations.
// Sparse arenas are rejected because their pages need separate commit charges.
class SIRGPUPoolCoordinator
{
public:
	explicit SIRGPUPoolCoordinator( SIRGPUBudgetManager& budgets )
		: m_budgets( budgets )
	{
	}

	SIRGPUMemoryResult Create( SIRGPUMemoryManager& backend, uint32_t budgetPool, const SIRMemoryArenaDesc& desc )
	{
		if ( desc.capacityBytes == 0 ) {
			return SIRGPUMemoryResult::InvalidArgument;
		}
		// Sparse virtual address ranges are not charged as committed VRAM.
		// Their native per-page budget accounting requires a separate commit
		// transaction policy, so this fixed-arena coordinator rejects them.
		if ( desc.backing != SIRMemoryBacking::Fixed ) {
			return SIRGPUMemoryResult::Unsupported;
		}
		for ( const SIRRecord& record : m_records ) {
			if ( record.backend == &backend ) {
				return SIRGPUMemoryResult::InvalidState;
			}
		}
		SIRGPUMemoryResult result = m_budgets.Reserve( budgetPool, desc.capacityBytes );
		if ( result != SIRGPUMemoryResult::Ok ) {
			return result;
		}
		result = backend.CreateArena( desc );
		if ( result != SIRGPUMemoryResult::Ok ) {
			m_budgets.Cancel( budgetPool, desc.capacityBytes );
			return result;
		}

		const uint64_t actual = backend.GetStats().allocatedBytes;
		if ( actual < desc.capacityBytes ) {
			backend.DestroyArena();
			m_budgets.Cancel( budgetPool, desc.capacityBytes );
			return SIRGPUMemoryResult::InvalidState;
		}
		uint64_t reserved = desc.capacityBytes;
		if ( actual > reserved ) {
			const uint64_t additional = actual - reserved;
			result = m_budgets.Reserve( budgetPool, additional );
			if ( result != SIRGPUMemoryResult::Ok ) {
				backend.DestroyArena();
				m_budgets.Cancel( budgetPool, reserved );
				return result;
			}
			reserved = actual;
		}
		result = m_budgets.Commit( budgetPool, reserved );
		if ( result != SIRGPUMemoryResult::Ok ) {
			backend.DestroyArena();
			m_budgets.Cancel( budgetPool, reserved );
			return result;
		}
		m_records.push_back( { &backend, budgetPool, reserved } );
		return SIRGPUMemoryResult::Ok;
	}

	SIRGPUMemoryResult Destroy( SIRGPUMemoryManager& backend )
	{
		for ( size_t index = 0; index < m_records.size(); ++index ) {
			if ( m_records[index].backend != &backend ) {
				continue;
			}
			const SIRRecord record = m_records[index];
			// Caller must first prove all work referencing the arena retired.
			backend.DestroyArena();
			m_records.erase( m_records.begin() + static_cast<std::ptrdiff_t>( index ) );
			return m_budgets.Release( record.pool, record.committed );
		}
		return SIRGPUMemoryResult::InvalidState;
	}

	size_t PoolCount() const
	{
		return m_records.size();
	}

private:
	struct SIRRecord
	{
		SIRGPUMemoryManager *backend;
		uint32_t pool;
		uint64_t committed;
	};

	SIRGPUBudgetManager& m_budgets;
	std::vector<SIRRecord> m_records;
};

#endif // __SIR_GPU_POOL_COORDINATOR_H__
