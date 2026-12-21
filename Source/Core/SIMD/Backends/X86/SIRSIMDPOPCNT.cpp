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

#include <Core/SIMD/Backends/X86/SIRSIMDPOPCNT.h>

#if SIR_SIMD_X86
#include <immintrin.h>

static inline uint32_t countWord( uint64_t nWord ) noexcept
{
#if defined( __x86_64__ ) || defined( _M_X64 )
	return static_cast<uint32_t>( _mm_popcnt_u64( nWord ) );
#else
	return _mm_popcnt_u32( static_cast<uint32_t>( nWord ) ) + _mm_popcnt_u32( static_cast<uint32_t>( nWord >> 32 ) );
#endif
}

uint64_t SIRSIMDPOPCNT::countBits( const uint64_t *pData, uint32_t nWords ) noexcept
{
	uint64_t nTotal0 = 0;
	uint64_t nTotal1 = 0;
	uint32_t iWord = 0;
	for ( ; nWords - iWord >= 2; iWord += 2 ) {
		nTotal0 += countWord( pData[iWord] );
		nTotal1 += countWord( pData[iWord + 1] );
	}
	if ( iWord < nWords ) {
		nTotal0 += countWord( pData[iWord] );
	}
	return nTotal0 + nTotal1;
}

uint64_t SIRSIMDPOPCNT::countIntersection( const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords ) noexcept
{
	uint64_t nTotal0 = 0;
	uint64_t nTotal1 = 0;
	uint32_t iWord = 0;
	for ( ; nWords - iWord >= 2; iWord += 2 ) {
		nTotal0 += countWord( pLeft[iWord] & pRight[iWord] );
		nTotal1 += countWord( pLeft[iWord + 1] & pRight[iWord + 1] );
	}
	if ( iWord < nWords ) {
		nTotal0 += countWord( pLeft[iWord] & pRight[iWord] );
	}
	return nTotal0 + nTotal1;
}

uint64_t SIRSIMDPOPCNT::countIntersectionAndNot( const uint64_t *pLeft, const uint64_t *pRight, const uint64_t *pExcluded, uint32_t nWords ) noexcept
{
	uint64_t nTotal0 = 0;
	uint64_t nTotal1 = 0;
	uint32_t i = 0;
	for ( ; nWords - i >= 2; i += 2 ) {
		nTotal0 += countWord( pLeft[i] & pRight[i] & ~pExcluded[i] );
		nTotal1 += countWord( pLeft[i + 1] & pRight[i + 1] & ~pExcluded[i + 1] );
	}
	if ( i < nWords ) {
		nTotal0 += countWord( pLeft[i] & pRight[i] & ~pExcluded[i] );
	}
	return nTotal0 + nTotal1;
}

#endif
