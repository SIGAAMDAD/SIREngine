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

#ifndef __SIR_RENDERER_GPU_PAGE_CACHE_H__
#define __SIR_RENDERER_GPU_PAGE_CACHE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRGPUMemoryManager.h"
#include <cstdint>
#include <limits>
#include <vector>

// BEGINNER'S GUIDE
// ================
// Imagine a very large book but only a small set of shelves. The book is split
// into logical pages, and each shelf is a physical slot in GPU memory. A page
// can have any page number, but only a limited number of pages fit on the
// shelves at once. This class is the notebook that remembers which page is on
// which shelf. It does not own the shelves or copy the book itself.
//
// Important words:
//   * Logical page: a fixed-size piece of the resource the renderer wants.
//   * Physical slot: a fixed-size piece of real GPU memory holding one page.
//   * Resident: the page's bytes and GPU mapping are ready for shader use.
//   * SIRFrame executor: engine code that records/submits GPU work. This class
//     only records decisions; the executor performs the actual GPU operations.
//   * Queue: a GPU work stream. Graphics, compute, and transfer can progress
//     independently, so each has its own completion number.
//   * SIRFence: a GPU completion number. Submitting work does not mean it has
//     finished; the executor must observe its fence completing.
//   * Eviction: removing a mapping so its physical slot can hold another page.
//   * Generation: a transaction version that rejects late callbacks belonging
//     to an older use of the same logical page.
//
// This is a one-thread state machine. All methods must be called by the same
// owning thread; there is no internal locking.
//
// Rules:
//   * Only free physical slots can be reserved for uploads.
//   * A resident mapping is not exposed until upload + GPU table publication
//     have completed, with explicit fence evidence.
//   * Eviction may be requested only when all queue readers have retired.
//   * A slot remains owned during GPU page-table invalidation and is not
//     available for reuse until its invalidation fence completes.
//   * Generation changes invalidate old transactions/handles.
//
// Typical frame-executor flow:
//   1. SIRRequest a page. If no slot is free, choose and complete an eviction.
//   2. Reserve a slot, record a backend upload, then queue and submit it here.
//   3. Poll observed queue progress and complete the upload.
//   4. SIRRecord GPU page-table publication, queue its fence, then activate it.
//   5. Publish Lookup() results to shaders and record every submitted GPU use.
//
// A state such as Uploading is therefore a progress label, not proof that the
// GPU has finished. Only ActivatePublished() makes Lookup() return the page.
// In the shelf analogy, SIRRequest() chooses a book page, ReserveFreeSlot() claims
// a shelf, upload fills it, and publication updates the library catalog.
//
// The executor must repeat completion calls that return FencePending after
// newer observed queue progress arrives. All queue progress must describe
// actual native API completion, not merely command recording or submission.
class SIRGPUPageCache
{
public:
	static constexpr uint32_t INVALID_SLOT = std::numeric_limits<uint32_t>::max();

	// A page moves through these states in order while being loaded. Only
	// Resident means "usable by new GPU work"; every earlier state is pending.
	enum class SIRState : uint8_t
	{
		Unmapped,
		Requested,
		BackingReserved,
		UploadQueued,
		Uploading,
		ReadyToPublish,
		Resident,
		EvictPending
	};

	enum class SIRResult : uint8_t
	{
		Ok,
		AlreadyResident,
		InProgress,
		OutOfRange,
		NoSafeSlot,
		InvalidTransition,
		FencePending,
		StaleGeneration
	};

	struct SIREntry
	{
		// Logical-to-physical ownership remains valid until ClearSlot(), even
		// while the entry is not resident or its GPU mapping is being removed.
		uint32_t physicalSlot = INVALID_SLOT;

		// Callers must supply this value on every transaction transition. It
		// prevents late upload/eviction completions from affecting a new use.
		uint32_t generation = 0;

		// Highest submitted use per SIRGPUQueue, not a CPU timestamp. Eviction
		// waits for all three queues and compares these values for LRU order.
		uint64_t lastGPUUse[3] = {};

		// Separate completion domains: copying bytes, publishing the mapping,
		// and removing the old mapping are three distinct GPU operations.
		SIRGPUTransferTicket uploadTicket{};
		SIRGPUFencePoint uploadFence{};
		SIRGPUFencePoint publicationFence{};
		SIRGPUFencePoint invalidationFence{};
		// Pinned pages cannot be selected for eviction. The two queued flags
		// prevent accidentally recording the same GPU operation more than once.
		bool pinned = false;
		bool publicationQueued = false;
		bool invalidationQueued = false;
		SIRState state = SIRState::Unmapped;
	};

	SIRGPUPageCache( uint32_t logicalPages, uint32_t physicalSlots )
		: m_entries( logicalPages ),
		  m_slotOwners( physicalSlots, INVALID_SLOT )
	{
	}

	SIRResult SIRRequest( uint32_t page, uint32_t& generation )
	{
		generation = 0;
		if ( page >= m_entries.size() ) {
			return SIRResult::OutOfRange;
		}
		SIREntry& entry = m_entries[page];
		if ( entry.state == SIRState::Resident ) {
			generation = entry.generation;
			return SIRResult::AlreadyResident;
		}
		if ( entry.state != SIRState::Unmapped ) {
			return SIRResult::InProgress;
		}
		ResetTransient( entry );
		entry.state = SIRState::Requested;
		++entry.generation;
		if ( entry.generation == 0 ) {
			++entry.generation;
		}
		generation = entry.generation;
		return SIRResult::Ok;
	}

	SIRResult ReserveFreeSlot( uint32_t page, uint32_t generation, uint32_t& slot )
	{
		slot = INVALID_SLOT;
		SIREntry *entry = Mutable( page, generation );
		if ( !entry ) {
			return MissingOrStale( page );
		}
		if ( entry->state != SIRState::Requested ) {
			return SIRResult::InvalidTransition;
		}
		for ( uint32_t i = 0; i < m_slotOwners.size(); ++i ) {
			if ( m_slotOwners[i] != INVALID_SLOT ) {
				continue;
			}
			m_slotOwners[i] = page;
			entry->physicalSlot = i;
			entry->state = SIRState::BackingReserved;
			slot = i;
			return SIRResult::Ok;
		}
		return SIRResult::NoSafeSlot;
	}

	SIRResult QueueUpload( uint32_t page, uint32_t generation, SIRGPUTransferTicket ticket )
	{
		SIREntry *entry = Mutable( page, generation );
		if ( !entry ) {
			return MissingOrStale( page );
		}
		if ( entry->state != SIRState::BackingReserved || ticket.value == 0 ) {
			return SIRResult::InvalidTransition;
		}
		entry->uploadTicket = ticket;
		entry->state = SIRState::UploadQueued;
		return SIRResult::Ok;
	}

	SIRResult SubmitUpload( uint32_t page, uint32_t generation, SIRGPUTransferTicket ticket, SIRGPUFencePoint fence )
	{
		SIREntry *entry = Mutable( page, generation );
		if ( !entry ) {
			return MissingOrStale( page );
		}
		if ( entry->state != SIRState::UploadQueued || entry->uploadTicket.value != ticket.value || !ValidFence( fence ) ) {
			return SIRResult::InvalidTransition;
		}
		entry->uploadFence = fence;
		entry->state = SIRState::Uploading;
		return SIRResult::Ok;
	}

	SIRResult CompleteUpload( uint32_t page, uint32_t generation, const SIRGPUQueueProgress& completed, bool success )
	{
		SIREntry *entry = Mutable( page, generation );
		if ( !entry ) {
			return MissingOrStale( page );
		}
		if ( entry->state != SIRState::Uploading ) {
			return SIRResult::InvalidTransition;
		}
		if ( !completed.Reached( entry->uploadFence ) ) {
			return SIRResult::FencePending;
		}
		if ( !success ) {
			ClearSlot( page, *entry );
			return SIRResult::Ok;
		}
		entry->state = SIRState::ReadyToPublish;
		return SIRResult::Ok;
	}

	// The executor calls this after recording the GPU page-table write and
	// supply the actual signal point of the queue that makes it visible.
	SIRResult QueuePublication( uint32_t page, uint32_t generation, SIRGPUFencePoint fence )
	{
		SIREntry *entry = Mutable( page, generation );
		if ( !entry ) {
			return MissingOrStale( page );
		}
		if ( entry->state != SIRState::ReadyToPublish || entry->publicationQueued || !ValidFence( fence ) ) {
			return SIRResult::InvalidTransition;
		}
		entry->publicationFence = fence;
		entry->publicationQueued = true;
		return SIRResult::Ok;
	}

	SIRResult ActivatePublished( uint32_t page, uint32_t generation, const SIRGPUQueueProgress& completed )
	{
		SIREntry *entry = Mutable( page, generation );
		if ( !entry ) {
			return MissingOrStale( page );
		}
		if ( entry->state != SIRState::ReadyToPublish || !entry->publicationQueued ) {
			return SIRResult::InvalidTransition;
		}
		if ( !completed.Reached( entry->publicationFence ) ) {
			return SIRResult::FencePending;
		}
		entry->state = SIRState::Resident;
		return SIRResult::Ok;
	}

	SIRResult MarkGPUUse( uint32_t page, uint32_t generation, SIRGPUFencePoint fence )
	{
		SIREntry *entry = Mutable( page, generation );
		if ( !entry ) {
			return MissingOrStale( page );
		}
		if ( entry->state != SIRState::Resident || !ValidFence( fence ) ) {
			return SIRResult::InvalidTransition;
		}
		const uint32_t queue = static_cast<uint32_t>( fence.queue );
		if ( fence.value > entry->lastGPUUse[queue] ) {
			entry->lastGPUUse[queue] = fence.value;
		}
		return SIRResult::Ok;
	}

	SIRResult SetPinned( uint32_t page, bool pinned )
	{
		if ( page >= m_entries.size() ) {
			return SIRResult::OutOfRange;
		}
		m_entries[page].pinned = pinned;
		return SIRResult::Ok;
	}

	// Selects the least-recently-used safe page. This only chooses a victim;
	// BeginEviction/QueueInvalidation/CompleteEviction actually release it.
	SIRResult ChooseEviction( const SIRGPUQueueProgress& completed, uint32_t& victim ) const
	{
		victim = INVALID_SLOT;
		uint64_t oldest = std::numeric_limits<uint64_t>::max();
		for ( uint32_t i = 0; i < m_entries.size(); ++i ) {
			const SIREntry& entry = m_entries[i];
			if ( entry.state != SIRState::Resident || entry.pinned || !completed.ReachedAll( entry.lastGPUUse ) ) {
				continue;
			}
			uint64_t mostRecent = 0;
			for ( uint32_t queue = 0; queue < 3; ++queue ) {
				if ( entry.lastGPUUse[queue] > mostRecent ) {
					mostRecent = entry.lastGPUUse[queue];
				}
			}
			if ( mostRecent < oldest ) {
				oldest = mostRecent;
				victim = i;
			}
		}
		return victim == INVALID_SLOT ? SIRResult::NoSafeSlot : SIRResult::Ok;
	}

	SIRResult BeginEviction( uint32_t page, uint32_t generation, const SIRGPUQueueProgress& completed )
	{
		SIREntry *entry = Mutable( page, generation );
		if ( !entry ) {
			return MissingOrStale( page );
		}
		if ( entry->state != SIRState::Resident || entry->pinned ) {
			return SIRResult::InvalidTransition;
		}
		if ( !completed.ReachedAll( entry->lastGPUUse ) ) {
			return SIRResult::FencePending;
		}
		entry->state = SIRState::EvictPending;
		return SIRResult::Ok;
	}

	SIRResult QueueInvalidation( uint32_t page, uint32_t generation, SIRGPUFencePoint fence )
	{
		SIREntry *entry = Mutable( page, generation );
		if ( !entry ) {
			return MissingOrStale( page );
		}
		if ( entry->state != SIRState::EvictPending || entry->invalidationQueued || !ValidFence( fence ) ) {
			return SIRResult::InvalidTransition;
		}
		entry->invalidationFence = fence;
		entry->invalidationQueued = true;
		return SIRResult::Ok;
	}

	SIRResult CompleteEviction( uint32_t page, uint32_t generation, const SIRGPUQueueProgress& completed )
	{
		SIREntry *entry = Mutable( page, generation );
		if ( !entry ) {
			return MissingOrStale( page );
		}
		if ( entry->state != SIRState::EvictPending || !entry->invalidationQueued ) {
			return SIRResult::InvalidTransition;
		}
		if ( !completed.Reached( entry->invalidationFence ) || !completed.ReachedAll( entry->lastGPUUse ) ) {
			return SIRResult::FencePending;
		}
		ClearSlot( page, *entry );
		return SIRResult::Ok;
	}

	// Aborts an upload before any GPU-visible page-table mapping was published.
	// The caller must first guarantee any submitted upload copy has retired.
	SIRResult AbortUpload( uint32_t page, uint32_t generation, const SIRGPUQueueProgress& completed )
	{
		SIREntry *entry = Mutable( page, generation );
		if ( !entry ) {
			return MissingOrStale( page );
		}
		if ( entry->state == SIRState::Resident || entry->state == SIRState::EvictPending || entry->publicationQueued ) {
			return SIRResult::InvalidTransition;
		}
		if ( entry->state == SIRState::Uploading && !completed.Reached( entry->uploadFence ) ) {
			return SIRResult::FencePending;
		}
		if ( entry->state == SIRState::Unmapped ) {
			return SIRResult::InvalidTransition;
		}
		ClearSlot( page, *entry );
		return SIRResult::Ok;
	}

	// Only Resident entries are safe to translate for new GPU work. Use
	// Inspect() for diagnostics or for driving an in-progress transaction.
	const SIREntry *Lookup( uint32_t page ) const
	{
		if ( page >= m_entries.size() ) {
			return nullptr;
		}
		const SIREntry& entry = m_entries[page];
		return entry.state == SIRState::Resident ? &entry : nullptr;
	}

	const SIREntry *Inspect( uint32_t page ) const
	{
		return page < m_entries.size() ? &m_entries[page] : nullptr;
	}

	uint32_t PhysicalSlotCount() const
	{
		return static_cast<uint32_t>( m_slotOwners.size() );
	}

	uint32_t LogicalPageCount() const
	{
		return static_cast<uint32_t>( m_entries.size() );
	}

	uint32_t PhysicalOwner( uint32_t slot ) const
	{
		return slot < m_slotOwners.size() ? m_slotOwners[slot] : INVALID_SLOT;
	}

private:
	static bool ValidFence( SIRGPUFencePoint point )
	{
		return point.value != 0 && static_cast<uint32_t>( point.queue ) < 3;
	}

	SIREntry *Mutable( uint32_t page, uint32_t generation )
	{
		if ( page >= m_entries.size() || m_entries[page].generation != generation ) {
			return nullptr;
		}
		return &m_entries[page];
	}

	SIRResult MissingOrStale( uint32_t page ) const
	{
		return page >= m_entries.size() ? SIRResult::OutOfRange : SIRResult::StaleGeneration;
	}

	static void ResetTransient( SIREntry& entry )
	{
		for ( uint32_t i = 0; i < 3; ++i ) {
			entry.lastGPUUse[i] = 0;
		}
		entry.uploadTicket = {};
		entry.uploadFence = {};
		entry.publicationFence = {};
		entry.invalidationFence = {};
		entry.publicationQueued = false;
		entry.invalidationQueued = false;
	}

	void ClearSlot( uint32_t page, SIREntry& entry )
	{
		if ( entry.physicalSlot != INVALID_SLOT ) {
			m_slotOwners[entry.physicalSlot] = INVALID_SLOT;
		}
		entry.physicalSlot = INVALID_SLOT;
		entry.state = SIRState::Unmapped;
		entry.pinned = false;
		ResetTransient( entry );
		++entry.generation;
		if ( entry.generation == 0 ) {
			++entry.generation;
		}
		( void )page;
	}

	std::vector<SIREntry> m_entries;
	std::vector<uint32_t> m_slotOwners;
};

#endif // __SIR_RENDERER_GPU_PAGE_CACHE_H__
