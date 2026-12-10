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

#ifndef __SIR_GPU_UPLOAD_RING_H__
#define __SIR_GPU_UPLOAD_RING_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRGPUMemoryManager.h"
#include <cstdint>
#include <vector>

// CPU-side ownership metadata for an API-owned persistently mapped staging
// buffer. Reserve -> record native copy -> MarkSubmitted -> Collect. Unsubmitted
// regions remain pinned. The caller alone owns queue submission and fences.
class SIRGPUUploadRing
{
public:
	struct SIRReservation
	{
		SIRGPUTransferTicket ticket{};
		SIRMemoryRange range{};
	};

	explicit SIRGPUUploadRing( uint64_t capacity )
		: m_capacity( capacity )
	{
	}

	SIRGPUMemoryResult Reserve( uint64_t bytes, uint64_t alignment, SIRReservation& out )
	{
		out = {};
		if ( bytes == 0 || alignment == 0 ) {
			return SIRGPUMemoryResult::InvalidArgument;
		}
		if ( bytes > m_capacity ) {
			return SIRGPUMemoryResult::OutOfMemory;
		}
		uint64_t position = 0;
		if ( !FindGap( { m_cursor, m_capacity, bytes, alignment }, position ) && !FindGap( { 0, m_cursor, bytes, alignment }, position ) ) {
			return SIRGPUMemoryResult::OutOfMemory;
		}
		++m_nextTicket;
		if ( m_nextTicket == 0 ) {
			++m_nextTicket;
		}
		m_active.push_back( { m_nextTicket, { position, bytes }, {}, false } );
		m_cursor = position + bytes;
		if ( m_cursor == m_capacity ) {
			m_cursor = 0;
		}
		out = { { m_nextTicket }, { position, bytes } };
		return SIRGPUMemoryResult::Ok;
	}

	SIRGPUMemoryResult MarkSubmitted( SIRGPUTransferTicket ticket, SIRGPUFencePoint point )
	{
		if ( point.value == 0 || static_cast<uint32_t>( point.queue ) >= 3 ) {
			return SIRGPUMemoryResult::InvalidArgument;
		}
		for ( SIRSlot& slot : m_active ) {
			if ( slot.id == ticket.value && !slot.submitted ) {
				slot.completion = point;
				slot.submitted = true;
				return SIRGPUMemoryResult::Ok;
			}
		}
		return SIRGPUMemoryResult::InvalidState;
	}

	SIRGPUMemoryResult Cancel( SIRGPUTransferTicket ticket )
	{
		for ( size_t i = 0; i < m_active.size(); ++i ) {
			if ( m_active[i].id == ticket.value && !m_active[i].submitted ) {
				m_active.erase( m_active.begin() + static_cast<std::ptrdiff_t>( i ) );
				return SIRGPUMemoryResult::Ok;
			}
		}
		return SIRGPUMemoryResult::InvalidState;
	}

	uint32_t Collect( const SIRGPUQueueProgress& completed )
	{
		uint32_t count = 0;
		for ( size_t i = 0; i < m_active.size(); ) {
			if ( !m_active[i].submitted || !completed.Reached( m_active[i].completion ) ) {
				++i;
				continue;
			}
			m_active.erase( m_active.begin() + static_cast<std::ptrdiff_t>( i ) );
			++count;
		}
		return count;
	}

	uint64_t CapacityBytes() const
	{
		return m_capacity;
	}

	size_t PendingCount() const
	{
		return m_active.size();
	}

private:
	struct SIRGapSearch
	{
		uint64_t begin;
		uint64_t end;
		uint64_t bytes;
		uint64_t alignment;
	};

	struct SIRSlot
	{
		uint64_t id;
		SIRMemoryRange range;
		SIRGPUFencePoint completion;
		bool submitted;
	};

	bool FindGap( const SIRGapSearch& search, uint64_t& result ) const
	{
		uint64_t candidate = 0;
		if ( !SIRAlignUp( search.begin, search.alignment, candidate ) ) {
			return false;
		}
		while ( candidate <= search.end && search.bytes <= search.end - candidate ) {
			uint64_t collisionEnd = 0;
			for ( const SIRSlot& slot : m_active ) {
				if ( candidate < slot.range.offsetBytes + slot.range.sizeBytes && slot.range.offsetBytes < candidate + search.bytes &&
					 slot.range.offsetBytes + slot.range.sizeBytes > collisionEnd ) {
					collisionEnd = slot.range.offsetBytes + slot.range.sizeBytes;
				}
			}
			if ( collisionEnd == 0 ) {
				result = candidate;
				return true;
			}
			if ( !SIRAlignUp( collisionEnd, search.alignment, candidate ) ) {
				return false;
			}
		}
		return false;
	}

	uint64_t m_capacity = 0;
	uint64_t m_cursor = 0;
	uint64_t m_nextTicket = 0;
	std::vector<SIRSlot> m_active;
};

#endif // __SIR_GPU_UPLOAD_RING_H__
