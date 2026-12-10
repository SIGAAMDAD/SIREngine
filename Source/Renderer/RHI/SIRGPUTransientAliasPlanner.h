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

#ifndef __SIR_GPU_TRANSIENT_ALIAS_PLANNER_H__
#define __SIR_GPU_TRANSIENT_ALIAS_PLANNER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRGPURangeAllocator.h"
#include <cstdint>
#include <vector>

// SIRFrame-graph helper for buffer-compatible transient resources in one pool.
// Pass intervals are inclusive; two resources may alias only if last < first.
// The executor must emit native aliasing/memory barriers before first use of
// each placement with needsAliasingBarrier=true. The planner never binds GPU
// memory and intentionally does not alias incompatible native image formats.
class SIRGPUTransientAliasPlanner
{
public:
	struct SIRRequest
	{
		uint32_t resourceId = 0;
		uint32_t firstPass = 0;
		uint32_t lastPass = 0;
		uint64_t bytes = 0;
		uint64_t alignment = 1;
	};

	struct SIRPlacement
	{
		uint32_t resourceId = 0;
		SIRMemoryRange range{};
		bool needsAliasingBarrier = false;
	};

	SIRGPUMemoryResult Build( uint64_t capacity, const std::vector<SIRRequest>& requests, std::vector<SIRPlacement>& placements, uint64_t& peakBytes )
	{
		placements.clear();
		peakBytes = 0;
		std::vector<SIRRequest> sorted = requests;
		for ( size_t i = 0; i < sorted.size(); ++i ) {
			if ( sorted[i].bytes == 0 || sorted[i].alignment == 0 || sorted[i].firstPass > sorted[i].lastPass ) {
				return SIRGPUMemoryResult::InvalidArgument;
			}
			for ( size_t j = i + 1; j < sorted.size(); ++j ) {
				if ( sorted[i].resourceId == sorted[j].resourceId ) {
					return SIRGPUMemoryResult::InvalidArgument;
				}
			}
		}
		// A deterministic insertion sort is adequate for small per-frame
		// resource lists; replace with SIR container sorting for integration.
		for ( size_t i = 1; i < sorted.size(); ++i ) {
			SIRRequest item = sorted[i];
			size_t j = i;
			while ( j > 0 && ( sorted[j - 1].firstPass > item.firstPass ||
								 ( sorted[j - 1].firstPass == item.firstPass && sorted[j - 1].resourceId > item.resourceId ) ) ) {
				sorted[j] = sorted[j - 1];
				--j;
			}
			sorted[j] = item;
		}

		SIRGPURangeAllocator allocator( capacity );

		struct SIRActive
		{
			uint32_t lastPass = 0;
			SIRGPURangeAllocator::SIRAllocation allocation{};
		};

		std::vector<SIRActive> active;
		std::vector<SIRPlacement> historical;
		for ( const SIRRequest& request : sorted ) {
			for ( size_t i = 0; i < active.size(); ) {
				if ( active[i].lastPass >= request.firstPass ) {
					++i;
					continue;
				}
				allocator.Retire( active[i].allocation, {} );
				active.erase( active.begin() + static_cast<std::ptrdiff_t>( i ) );
			}
			allocator.Collect( {} );

			SIRGPURangeAllocator::SIRAllocation allocation{};
			const SIRGPUMemoryResult result = allocator.Allocate( request.bytes, request.alignment, allocation );
			if ( result != SIRGPUMemoryResult::Ok ) {
				placements.clear();
				peakBytes = 0;
				return result;
			}
			bool overlapsHistory = false;
			for ( const SIRPlacement& previous : historical ) {
				const uint64_t firstEnd = previous.range.offsetBytes + previous.range.sizeBytes;
				const uint64_t secondEnd = allocation.range.offsetBytes + allocation.range.sizeBytes;
				if ( previous.range.offsetBytes < secondEnd && allocation.range.offsetBytes < firstEnd ) {
					overlapsHistory = true;
					break;
				}
			}
			SIRPlacement placement{ request.resourceId, allocation.range, overlapsHistory };
			active.push_back( { request.lastPass, allocation } );
			historical.push_back( placement );
			placements.push_back( placement );
			if ( allocator.UsedBytes() > peakBytes ) {
				peakBytes = allocator.UsedBytes();
			}
		}
		return SIRGPUMemoryResult::Ok;
	}
};

#endif // __SIR_GPU_TRANSIENT_ALIAS_PLANNER_H__
