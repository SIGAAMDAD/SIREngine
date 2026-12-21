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

#ifndef __SIR_BIT_OPS_H__
#define __SIR_BIT_OPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <stdint.h>
#if defined( _MSC_VER )
#include <intrin.h>
#endif
#if defined( __BMI__ )
#include <immintrin.h>
#endif

class SIRBitOps final
{
public:
	static SIR_FORCEINLINE bool test_bit( const uint64_t *pWords, uint32_t iBit ) noexcept
	{
		return ( ( pWords[iBit >> 6] >> ( iBit & 63u ) ) & 1u ) != 0;
	}

	static SIR_FORCEINLINE void set_bit( uint64_t *pWords, uint32_t iBit, bool bValue ) noexcept
	{
		const uint64_t nMask = uint64_t( 1 ) << ( iBit & 63u );
		uint64_t& rWord = pWords[iBit >> 6];
		if ( bValue ) {
			rWord |= nMask;
		} else {
			rWord &= ~nMask;
		}
	}

	static SIR_FORCEINLINE void flip_bit( uint64_t *pWords, uint32_t iBit ) noexcept
	{
		pWords[iBit >> 6] ^= uint64_t( 1 ) << ( iBit & 63u );
	}

	static uint32_t nativeCount( uint64_t nWord ) noexcept
	{
#if defined( __clang__ ) || defined( __GNUC__ )
		return static_cast<uint32_t>( __builtin_popcountll( nWord ) );
#else
		return count( nWord );
#endif
	}

	static uint32_t count( uint64_t nWord ) noexcept
	{
		nWord -= ( nWord >> 1 ) & 0x5555555555555555ull;
		nWord = ( nWord & 0x3333333333333333ull ) + ( ( nWord >> 2 ) & 0x3333333333333333ull );
		nWord = ( nWord + ( nWord >> 4 ) ) & 0x0f0f0f0f0f0f0f0full;
		return static_cast<uint32_t>( ( nWord * 0x0101010101010101ull ) >> 56 );
	}

	static uint32_t maskThroughFirstSet( uint32_t nEmpty ) noexcept
	{
#if defined( __BMI__ ) && ( defined( __GNUC__ ) || defined( __clang__ ) ) && !defined( _MSC_VER )
		uint32_t nPrefix;
		__asm__( "{blsmsk %1, %0|blsmsk %0, %1}" : "=r"( nPrefix ) : "r"( nEmpty ) : "cc" );
		return nPrefix;
#elif defined( __BMI__ )
		return _blsmsk_u32( nEmpty );
#else
		return nEmpty ^ ( nEmpty - 1u );
#endif
	}

	static uint32_t firstBit32( uint32_t nMask ) noexcept
	{
#if defined( _MSC_VER )
		unsigned long iBit = 0;
		_BitScanForward( &iBit, nMask );
		return static_cast<uint32_t>( iBit );
#else
		return static_cast<uint32_t>( __builtin_ctz( nMask ) );
#endif
	}

	static uint32_t lastBit32( uint32_t nMask ) noexcept
	{
#if defined( _MSC_VER )
		unsigned long iBit = 0;
		_BitScanReverse( &iBit, nMask );
		return static_cast<uint32_t>( iBit );
#else
		return 31u - static_cast<uint32_t>( __builtin_clz( nMask ) );
#endif
	}

	static uint32_t lastBit( uint64_t nWord ) noexcept
	{
		if ( nWord == 0 ) {
			return 64;
		}
#if defined( _MSC_VER ) && defined( _M_X64 )
		unsigned long iBit = 0;
		_BitScanReverse64( &iBit, nWord );
		return static_cast<uint32_t>( iBit );
#elif defined( _MSC_VER )
		unsigned long iBit = 0;
		const uint32_t nHigh = static_cast<uint32_t>( nWord >> 32 );
		if ( nHigh != 0 ) {
			_BitScanReverse( &iBit, nHigh );
			return static_cast<uint32_t>( iBit ) + 32;
		}
		_BitScanReverse( &iBit, static_cast<uint32_t>( nWord ) );
		return static_cast<uint32_t>( iBit );
#else
		return 63u - static_cast<uint32_t>( __builtin_clzll( nWord ) );
#endif
	}

	static uint32_t firstBit( uint64_t nWord ) noexcept
	{
#if defined( SIR_INTEL_X64_OPTIMIZATIONS ) && SIR_INTEL_X64_OPTIMIZATIONS && defined( __BMI__ ) && defined( __x86_64__ )
		return static_cast<uint32_t>( _tzcnt_u64( nWord ) );
#else
		if ( nWord == 0 ) {
			return 64;
		}
#if defined( _MSC_VER ) && defined( _M_X64 )
		unsigned long iBit = 0;
		_BitScanForward64( &iBit, nWord );
		return static_cast<uint32_t>( iBit );
#elif defined( _MSC_VER )
		unsigned long iBit = 0;
		if ( static_cast<uint32_t>( nWord ) != 0 ) {
			_BitScanForward( &iBit, static_cast<uint32_t>( nWord ) );
			return static_cast<uint32_t>( iBit );
		}
		_BitScanForward( &iBit, static_cast<uint32_t>( nWord >> 32 ) );
		return static_cast<uint32_t>( iBit ) + 32;
#else
		return static_cast<uint32_t>( __builtin_ctzll( nWord ) );
#endif
#endif
	}

	[[nodiscard]] static uint32_t bswap32( uint32_t nValue ) noexcept
	{
#if defined( _MSC_VER )
		return _byteswap_ulong( nValue );
#else
		return __builtin_bswap32( nValue );
#endif
	}

	[[nodiscard]] static uint64_t bswap64( uint64_t nValue ) noexcept
	{
#if defined( _MSC_VER )
		return _byteswap_uint64( nValue );
#else
		return __builtin_bswap64( nValue );
#endif
	}

	[[nodiscard]] static uint32_t rotl32( uint32_t nValue, int nShift ) noexcept
	{
#if defined( _MSC_VER )
		return _rotl( nValue, nShift );
#else
		return ( nValue << ( nShift & 31 ) ) | ( nValue >> ( ( 0u - static_cast<unsigned>( nShift ) ) & 31 ) );
#endif
	}

	[[nodiscard]] static uint64_t rotl64( uint64_t nValue, int nShift ) noexcept
	{
#if defined( _MSC_VER )
		return _rotl64( nValue, nShift );
#else
		return ( nValue << ( nShift & 63 ) ) | ( nValue >> ( ( 0u - static_cast<unsigned>( nShift ) ) & 63 ) );
#endif
	}

	[[nodiscard]] static uint64_t rotr64( uint64_t nValue, int nShift ) noexcept
	{
#if defined( _MSC_VER )
		return _rotr64( nValue, nShift );
#else
		return ( nValue >> ( nShift & 63 ) ) | ( nValue << ( ( 0u - static_cast<unsigned>( nShift ) ) & 63 ) );
#endif
	}

	static uint32_t rotr32( uint32_t nValue, unsigned nShift ) noexcept
	{
		return ( nValue >> ( nShift & 31u ) ) | ( nValue << ( ( 0u - nShift ) & 31u ) );
	}
};

#endif // __SIR_BIT_OPS_H__
