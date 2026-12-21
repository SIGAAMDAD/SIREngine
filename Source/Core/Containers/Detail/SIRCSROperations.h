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

#ifndef __SIR_CSROPERATIONS_H__
#define __SIR_CSROPERATIONS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/SIRSIMD.h>
#include <Core/SIMD/SIRSIMDInline.h>


#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Base/SIRSpan.h>
#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/Base/SIRBitOps.h>
#include <Core/Containers/Detail/SIRContiguousOps.h>
#include <Core/Containers/Detail/SIRPackedOps.h>

// Internal row cursor; valid only until the owning graph is edited or rebuilt.
struct SIRGraphNeighborCursor
{
	uint32_t iPosition = 0;
	uint32_t iLimit = 0;
	uint32_t iBase = 0;
	uint64_t nBits = 0;
};

// Dense vertex IDs and checked count arithmetic shared by graph representations.
class SIRCSROperations
{
public:
	static constexpr uint32_t INVALID_VERTEX = UINT32_MAX;

	// Each 64-value chunk ends on a word boundary for every supported width.
	// The destination has been sized by the graph builder; all values fit nBits.
	static void pack_destinations( SIRSpan<const uint32_t> rEdges, uint32_t nBase, uint32_t nBits, uint64_t *pWords ) noexcept
	{
		constexpr uint32_t CHUNK_SIZE = 64;
		uint64_t szValues[CHUNK_SIZE];
		const uint32_t nEdges = ( uint32_t )rEdges.size();
		for ( uint32_t iBase = 0; iBase < nEdges; ) {
			const uint32_t nCount = std::min( CHUNK_SIZE, nEdges - iBase );
			for ( uint32_t i = 0; i < nCount; ++i ) {
				szValues[i] = rEdges[iBase + i] - nBase;
			}
			const uint64_t iWord = uint64_t( iBase ) * nBits / 64;
			( void )SIRPackedOps::pack_validated( szValues, nCount, nBits, pWords + iWord );
			iBase += nCount;
		}
	}

	static constexpr bool contains_packed( const SIRSIMDPackedRange& rRange, uint32_t iVertex ) noexcept
	{
		if ( rRange.nCount == 0 ) {
			return false;
		}
		const uint64_t nTotalBits = uint64_t( rRange.nCount ) * rRange.nBits;
		if ( nTotalBits > 64 ) {
			return SIRSIMD::getKernels().containsPacked32( rRange, iVertex );
		}
		const uint64_t iWord = rRange.iBit >> 6;
		const uint32_t nShift = uint32_t( rRange.iBit & 63 );
		uint64_t nWord = rRange.pWords[iWord] >> nShift;
		if ( nShift + nTotalBits > 64 ) {
			nWord |= rRange.pWords[iWord + 1] << ( 64 - nShift );
		}
		const uint64_t nMask = ( UINT64_C( 1 ) << rRange.nBits ) - 1;
		for ( uint32_t i = 0; i < rRange.nCount; ++i ) {
			if ( ( nWord & nMask ) == iVertex ) {
				return true;
			}
			nWord >>= rRange.nBits;
		}
		return false;
	}

	static uint32_t lower_bound( const uint32_t *pValues, uint32_t nSize, uint32_t iVertex ) noexcept
	{
		return SIRAlgorithms::lowerBoundOrdered( pValues, nSize, iVertex, std::less<uint32_t>() );
	}

	static SIR_FORCEINLINE constexpr uint32_t find_small( const uint32_t *pValues, uint32_t nSize, uint32_t nKey ) noexcept
	{
		uint32_t i = 0;
		if ( nSize >= 8 ) {
			for ( ; nSize - i >= 4; i += 4 ) {
				const uint32_t nMask = SIRSIMDInline::matchU32Mask4( pValues + i, nKey );
				if ( nMask != 0 ) {
					return i + SIRBitOps::firstBit32( nMask );
				}
			}
		}
		for ( ; i < nSize; ++i ) {
			if ( pValues[i] == nKey ) {
				return i;
			}
		}
		return nSize;
	}

	// Short rows bypass backend dispatch; long sorted rows narrow before scanning.
	static bool contains( const uint32_t *pValues, uint32_t nSize, uint32_t iVertex, bool bSorted ) noexcept
	{
		if ( nSize <= 16 || ( !bSorted && nSize <= 32 ) ) {
			return SIRContiguousOps::contains_small_u32( pValues, nSize, iVertex );
		}
		if ( bSorted ) {
			while ( nSize > 64 ) {
				const uint32_t nHalf = nSize / 2;
				if ( pValues[nHalf] < iVertex ) {
					pValues += nHalf + 1;
					nSize -= nHalf + 1;
				} else {
					nSize = nHalf + 1;
				}
			}
			return SIRSIMD::getKernels().containsU32( pValues, nSize, iVertex );
		}
		return SIRAlgorithms::findU32( pValues, nSize, iVertex ) != nSize;
	}

	template <typename T, SIRContainerGrowthPolicy Growth>
	static bool resize( SIRVector<T, Growth>& rVector, uint32_t nCount ) noexcept
	{
		const bool eResult = rVector.reserve( nCount );
		if ( !eResult ) {
			return eResult;
		}
		return rVector.resize( nCount );
	}

	static constexpr bool valid_span( const void *pData, size_t nCount ) noexcept
	{
		return nCount == 0 || pData != nullptr;
	}
};

#endif // __SIR_CSROPERATIONS_H__
