// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#include <Core/SIMD/Backends/X86/SIRSIMDBMI2.h>
#if SIR_SIMD_X86 && ( defined( __x86_64__ ) || defined( _M_X64 ) )
#include <Core/Algorithms/SIRBitOps.h>
#include <immintrin.h>

uint32_t SIRSIMDBMI2::unpackVarint32( uint64_t nPacked ) noexcept
{
	return static_cast<uint32_t>( _pext_u64( nPacked, UINT64_C( 0x7f7f7f7f7f ) ) );
}

uint64_t SIRSIMDBMI2::extractBits( uint64_t nValue, uint64_t nMask ) noexcept
{
	return _pext_u64( nValue, nMask );
}

uint64_t SIRSIMDBMI2::depositBits( uint64_t nValue, uint64_t nMask ) noexcept
{
	return _pdep_u64( nValue, nMask );
}

uint32_t SIRSIMDBMI2::selectSetBit( uint64_t nWord, uint32_t nOrdinal ) noexcept
{
	return nOrdinal < 64 ? SIRBitOps::firstBit( _pdep_u64( uint64_t( 1 ) << nOrdinal, nWord ) ) : 64;
}
#endif
