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

#ifndef __SIR_SHARED_HEAP_REGIONS_H__
#define __SIR_SHARED_HEAP_REGIONS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>

struct SIRHeapRegionConfig
{
	uint32_t nLargeMinimumBytes = 65536;
	bool bUseTLSF = true;
};

// Shared overflow or primary variable-size backing. Contiguous equal-size
// exclusive manager segments can change role only while completely empty.
// Each region owns its lock; no backend-wide mutex is acquired.
class SIRSharedHeapRegions
{
public:
	SIRSharedHeapRegions( void ) = default;
	SIRSharedHeapRegions( const SIRSharedHeapRegions& ) = delete;
	SIRSharedHeapRegions& operator=( const SIRSharedHeapRegions& ) = delete;
	static uint64_t getRequiredMetadataBytes( uint32_t nCount, uint64_t nRegionBytes, uint64_t nPageBytes );
	bool init( SIRMemorySegment *const *ppSegments, uint32_t nCount, const SIRHeapRegionConfig& config = {} );
	void *alloc( size_t nBytes, size_t nAlignment = 16 );
	bool free( void *pMemory );
	size_t getUsableSize( const void *pMemory ) const;
	bool resizeInPlace( void *pMemory, size_t nBytes );
	bool owns( const void *pMemory ) const;
	bool overlaps( const SIRMemorySegment *pSegment ) const;
	bool isConfiguredFor( const SIRMemorySegment *pSegment ) const;
	uint64_t getLiveCount( void ) const;
	uint32_t trimEmpty( void );
	bool shutdown( void );

private:
	enum class RegionKind : uint32_t
	{
		Neutral,
		Medium,
		Large
	};
	struct Region;
	uint32_t indexFor( const void *pMemory ) const;
	bool assign( Region& region, RegionKind kind );
	bool neutralize( Region& region );
	void *allocateFrom( Region& region, size_t nBytes, size_t nAlignment );

	Region *m_pRegions = nullptr;
	uintptr_t m_nBase = 0;
	uint64_t m_nRegionBytes = 0;
	uint64_t m_nTotalBytes = 0;
	uint32_t m_nRegionCount = 0;
	uint32_t m_nRegionShift = 0;
	SIRHeapRegionConfig m_Config{};
};

#endif // __SIR_SHARED_HEAP_REGIONS_H__
