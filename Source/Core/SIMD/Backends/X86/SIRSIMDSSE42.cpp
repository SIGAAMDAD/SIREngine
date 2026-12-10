// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#include <Core/SIMD/Backends/X86/SIRSIMDSSE42.h>
#if SIR_SIMD_X86
#include <nmmintrin.h>
#include <string.h>

uint32_t SIRSIMDSSE42::crc32( const uint8_t *pData, uint32_t nBytes, uint32_t nSeed ) noexcept
{
	uint32_t nCRC = ~nSeed;
	uint32_t iByte = 0;
#if defined( __x86_64__ ) || defined( _M_X64 )
	uint64_t nWide = nCRC;
	for ( ; nBytes - iByte >= 8; iByte += 8 ) {
		uint64_t nInput = 0;
		memcpy( &nInput, pData + iByte, sizeof( nInput ) );
		nWide = _mm_crc32_u64( nWide, nInput );
	}
	nCRC = ( uint32_t )nWide;
#endif
	for ( ; iByte < nBytes; ++iByte ) {
		nCRC = _mm_crc32_u8( nCRC, pData[iByte] );
	}
	return ~nCRC;
}
#endif
