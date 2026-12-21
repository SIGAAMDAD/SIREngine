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

#ifndef __SIR_ARITHMETIC_OPS_H__
#define __SIR_ARITHMETIC_OPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <stdint.h>
#include <stddef.h>
#if defined( _MSC_VER )
#include <intrin.h>
#endif

class SIRArithmeticOps final
{
public:
	template <typename T>
	static constexpr bool isPowerOfTwo( T nValue ) noexcept
	{
		return nValue != 0 && ( nValue & ( nValue - 1 ) ) == 0;
	}

	static bool checkedMultiply( size_t nLeft, size_t nRight, size_t *pProduct ) noexcept
	{
		if ( pProduct == nullptr || ( nRight != 0 && nLeft > SIZE_MAX / nRight ) ) {
			return false;
		}
		*pProduct = nLeft * nRight;
		return true;
	}

	static bool checkedAdd( size_t nLeft, size_t nRight, size_t *pSum ) noexcept
	{
		if ( pSum == nullptr || nLeft > SIZE_MAX - nRight ) {
			return false;
		}
		*pSum = nLeft + nRight;
		return true;
	}

	static bool applySignedOffset( uint64_t nBase, int64_t nDelta, uint64_t *pResult ) noexcept
	{
		if ( nDelta >= 0 ) {
			if ( nBase > uint64_t( INT64_MAX ) - uint64_t( nDelta ) ) {
				return false;
			}
			*pResult = nBase + uint64_t( nDelta );
			return true;
		}
		const uint64_t nMagnitude = uint64_t( -( nDelta + 1 ) ) + 1;
		if ( nMagnitude > nBase ) {
			return false;
		}
		*pResult = nBase - nMagnitude;
		return true;
	}

	static bool roundUpMultiple( uint64_t nValue, uint64_t nMultiple, uint64_t *pResult ) noexcept
	{
		if ( pResult == nullptr || nMultiple == 0 ) {
			return false;
		}
		const uint64_t nRemainder = nValue % nMultiple;
		const uint64_t nPadding = nRemainder == 0 ? 0 : nMultiple - nRemainder;
		if ( nValue > UINT64_MAX - nPadding ) {
			return false;
		}
		*pResult = nValue + nPadding;
		return true;
	}

	// Address-space-bounded alignment, including 32-bit address spaces.
	static bool alignAddress( uint64_t nValue, uint64_t nAlignment, uint64_t *pResult ) noexcept
	{
		if ( pResult == nullptr || !isPowerOfTwo( nAlignment ) || nAlignment > UINTPTR_MAX || nValue > UINTPTR_MAX - ( nAlignment - 1 ) ) {
			return false;
		}
		*pResult = ( nValue + nAlignment - 1 ) & ~( nAlignment - 1 );
		return true;
	}

	static void mul64x64( uint64_t nA, uint64_t nB, uint64_t *pnLow, uint64_t *pnHigh ) noexcept
	{
#if defined( __SIZEOF_INT128__ )
		const unsigned __int128 nProduct = static_cast<unsigned __int128>( nA ) * nB;
		*pnLow = static_cast<uint64_t>( nProduct );
		*pnHigh = static_cast<uint64_t>( nProduct >> 64 );
#elif defined( _MSC_VER ) && ( defined( _M_X64 ) || defined( _M_AMD64 ) )
		*pnLow = _umul128( nA, nB, pnHigh );
#else
		const uint64_t nALo = static_cast<uint32_t>( nA );
		const uint64_t nAHi = nA >> 32;
		const uint64_t nBLo = static_cast<uint32_t>( nB );
		const uint64_t nBHi = nB >> 32;
		const uint64_t nLoLo = nALo * nBLo;
		const uint64_t nHiLo = nAHi * nBLo;
		const uint64_t nLoHi = nALo * nBHi;
		const uint64_t nHiHi = nAHi * nBHi;
		const uint64_t nCross = ( nLoLo >> 32 ) + ( nHiLo & 0xFFFFFFFFULL ) + nLoHi;
		*pnLow = ( nCross << 32 ) | ( nLoLo & 0xFFFFFFFFULL );
		*pnHigh = ( nHiLo >> 32 ) + ( nCross >> 32 ) + nHiHi;
#endif
	}

	[[nodiscard]] static uint64_t mul64x64High( uint64_t nA, uint64_t nB ) noexcept
	{
		uint64_t nLow;
		uint64_t nHigh;
		mul64x64( nA, nB, &nLow, &nHigh );
		return nHigh;
	}

	[[nodiscard]] static uint64_t mul64x64Fold( uint64_t nA, uint64_t nB ) noexcept
	{
		uint64_t nLow;
		uint64_t nHigh;
		mul64x64( nA, nB, &nLow, &nHigh );
		return nLow ^ nHigh;
	}
};

#define SIR_IS_POWER_OF_TWO( nValue ) ( ( nValue ) != 0 && ( ( ( nValue ) & ( ( nValue ) - 1 ) ) == 0 ) )

#define SIR_ALIGN_DOWN( nValue, nAlignment ) ( static_cast<uintptr_t>( nValue ) & ~( static_cast<uintptr_t>( nAlignment ) - 1u ) )

#define SIR_ALIGN_UP( nValue, nAlignment ) \
	( ( static_cast<uintptr_t>( nValue ) + static_cast<uintptr_t>( nAlignment ) - 1u ) & ~( static_cast<uintptr_t>( nAlignment ) - 1u ) )

#define SIR_ROUND_UP_MULTIPLE( nValue, nMultiple ) ( ( ( nValue ) / ( nMultiple ) + ( ( nValue ) % ( nMultiple ) != 0 ) ) * ( nMultiple ) )

#endif // __SIR_ARITHMETIC_OPS_H__
