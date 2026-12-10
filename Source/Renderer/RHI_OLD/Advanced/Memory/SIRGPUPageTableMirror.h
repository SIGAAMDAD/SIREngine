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

#ifndef __SIR_GPU_PAGE_TABLE_MIRROR_H__
#define __SIR_GPU_PAGE_TABLE_MIRROR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRGPUMemoryManager.h"
#include <cstdint>
#include <vector>

// BEGINNER'S GUIDE
// ================
// The page cache knows which logical page belongs in each physical GPU slot.
// This mirror turns that information into a small table that a shader can read:
// "logical page N is in physical slot S, with generation G, and is resident."
//
// Think of m_master as the latest CPU catalog and each SIRFrame as a photocopy for
// one frame. The GPU may still be reading an older photocopy while the CPU
// prepares the next frame. Keeping separate snapshots prevents us from changing
// a catalog while the GPU is using it. The render backend owns the actual GPU
// buffers; this class owns their CPU-side contents and lifetime bookkeeping.
//
// Update m_master as cache transactions publish or invalidate mappings. Before
// recording a frame, copy that master into an unused frame snapshot, upload the
// returned bytes to the matching native GPU table, then mark the submission
// with its real completion fence. A frame slot cannot be reused until that
// fence completes, so later master updates cannot alter an in-flight frame.
struct SIRGPUPageTableEntry
{
	uint32_t physicalSlot = UINT32_MAX;
	uint32_t generation = 0;
	uint32_t pageBytes = 0;
	uint32_t flags = 0; // Bit 0: resident; nonresident entries ignore slot/pageBytes.
};

static_assert( sizeof( SIRGPUPageTableEntry ) == 16, "GPU page-table wire contract is 16 bytes" );

class SIRGPUPageTableMirror
{
public:
	struct SIRSnapshot
	{
		uint64_t revision = 0;
		const SIRGPUPageTableEntry *data = nullptr;
		uint64_t bytes = 0;
	};

	SIRGPUPageTableMirror( uint32_t pages, uint32_t framesInFlight )
		: m_master( pages ),
		  m_snapshots( framesInFlight )
	{
	}

	// Updates only the CPU master. Generation must match the cache transaction
	// so shaders can reject stale translations from an older page residency.
	bool SetResident( uint32_t virtualPage, uint32_t slot, uint32_t generation, uint32_t pageBytes )
	{
		if ( virtualPage >= m_master.size() || slot == UINT32_MAX || generation == 0 || pageBytes == 0 ) {
			return false;
		}
		m_master[virtualPage] = { slot, generation, pageBytes, 1 };
		++m_revision;
		return true;
	}

	bool Invalidate( uint32_t virtualPage, uint32_t generation )
	{
		if ( virtualPage >= m_master.size() || generation == 0 || m_master[virtualPage].generation != generation ) {
			return false;
		}
		m_master[virtualPage] = { UINT32_MAX, generation, 0, 0 };
		++m_revision;
		return true;
	}

	// The CPU snapshot is immutable while its frame's GPU table is in use.
	// Upload its bytes to the selected frame's native GPU page-table buffer.
	// The returned pointer belongs to this mirror and remains valid until the
	// same frame is prepared again; do not retain it beyond that frame cycle.
	SIRGPUMemoryResult BeginSnapshot( uint32_t frameIndex, const SIRGPUQueueProgress& completed, SIRSnapshot& out )
	{
		out = {};
		if ( frameIndex >= m_snapshots.size() ) {
			return SIRGPUMemoryResult::InvalidArgument;
		}
		SIRFrame& frame = m_snapshots[frameIndex];
		if ( frame.issued && !completed.Reached( frame.completion ) ) {
			return SIRGPUMemoryResult::InvalidState;
		}
		if ( frame.prepared ) {
			return SIRGPUMemoryResult::InvalidState;
		}
		frame.entries = m_master;
		frame.revision = m_revision;
		frame.prepared = true;
		frame.issued = false;
		out = { frame.revision, frame.entries.data(), static_cast<uint64_t>( frame.entries.size() ) * sizeof( SIRGPUPageTableEntry ) };
		return SIRGPUMemoryResult::Ok;
	}

	SIRGPUMemoryResult MarkSubmitted( uint32_t frameIndex, uint64_t revision, SIRGPUFencePoint completion )
	{
		if ( frameIndex >= m_snapshots.size() || completion.value == 0 || static_cast<uint32_t>( completion.queue ) >= 3 ) {
			return SIRGPUMemoryResult::InvalidArgument;
		}
		SIRFrame& frame = m_snapshots[frameIndex];
		if ( !frame.prepared || frame.revision != revision ) {
			return SIRGPUMemoryResult::InvalidState;
		}
		frame.completion = completion;
		frame.prepared = false;
		frame.issued = true;
		return SIRGPUMemoryResult::Ok;
	}

	SIRGPUMemoryResult CancelSnapshot( uint32_t frameIndex, uint64_t revision )
	{
		if ( frameIndex >= m_snapshots.size() ) {
			return SIRGPUMemoryResult::InvalidArgument;
		}
		SIRFrame& frame = m_snapshots[frameIndex];
		if ( !frame.prepared || frame.revision != revision ) {
			return SIRGPUMemoryResult::InvalidState;
		}
		frame.prepared = false;
		return SIRGPUMemoryResult::Ok;
	}

	const SIRGPUPageTableEntry *Inspect( uint32_t page ) const
	{
		return page < m_master.size() ? &m_master[page] : nullptr;
	}

	uint64_t Revision() const
	{
		return m_revision;
	}

private:
	struct SIRFrame
	{
		std::vector<SIRGPUPageTableEntry> entries;
		SIRGPUFencePoint completion{};
		uint64_t revision = 0;
		bool prepared = false;
		bool issued = false;
	};

	std::vector<SIRGPUPageTableEntry> m_master;
	std::vector<SIRFrame> m_snapshots;
	uint64_t m_revision = 1;
};

#endif // __SIR_GPU_PAGE_TABLE_MIRROR_H__
