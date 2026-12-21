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

#include <Core/SIMD/Backends/X86/SIRSIMDAVX2.h>
#include <Core/SIMD/Backends/X86/SIRSIMDContainerOps.h>
#include <Core/SIMD/Backends/X86/SIRSIMDX86Ops.h>
#include <Core/SIMD/Backends/Scalar/SIRSIMDScalarOps.h>

#if SIR_SIMD_X86
#include <immintrin.h>
#if defined( _MSC_VER )
#include <intrin.h>
#endif

// Byte accumulators are reduced every 16 vectors: each lane is at most 128.
template <bool bIntersection, bool bExclude = false>
static inline uint64_t sirSIMDAVX2CountWordRange( const uint64_t *pLeft, const uint64_t *pRight, const uint64_t *pExcluded, uint32_t nWords ) noexcept
{
	const __m256i vLookup = _mm256_setr_epi8( 0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4, 0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4 );
	const __m256i vNibble = _mm256_set1_epi8( 0x0f );
	const __m256i vZero = _mm256_setzero_si256();
	__m256i vTotal = vZero;
	uint32_t iWord = 0;
	while ( nWords - iWord >= 4 ) {
		const uint32_t nVectors = ( nWords - iWord ) / 4;
		const uint32_t nBatch = nVectors < 16 ? nVectors : 16;
		__m256i vBytes = vZero;
		for ( uint32_t iVector = 0; iVector < nBatch; ++iVector, iWord += 4 ) {
			__m256i vData = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pLeft + iWord ) );
			if constexpr ( bIntersection ) {
				vData = _mm256_and_si256( vData, _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pRight + iWord ) ) );
			}
			if constexpr ( bExclude ) {
				vData = _mm256_andnot_si256( _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pExcluded + iWord ) ), vData );
			}
			const __m256i vLow = _mm256_shuffle_epi8( vLookup, _mm256_and_si256( vData, vNibble ) );
			const __m256i vHigh = _mm256_shuffle_epi8( vLookup, _mm256_and_si256( _mm256_srli_epi16( vData, 4 ), vNibble ) );
			vBytes = _mm256_add_epi8( vBytes, _mm256_add_epi8( vLow, vHigh ) );
		}
		vTotal = _mm256_add_epi64( vTotal, _mm256_sad_epu8( vBytes, vZero ) );
	}
	uint64_t szLanes[4];
	_mm256_storeu_si256( reinterpret_cast<__m256i *>( szLanes ), vTotal );
	uint64_t nTotal = szLanes[0] + szLanes[1] + szLanes[2] + szLanes[3];
	if constexpr ( bExclude ) {
		for ( ; iWord < nWords; ++iWord ) {
			nTotal += SIRBitOps::nativeCount( pLeft[iWord] & pRight[iWord] & ~pExcluded[iWord] );
		}
	} else if constexpr ( bIntersection ) {
		nTotal += sirSIMDScalarOpsCountIntersection( pLeft + iWord, pRight + iWord, nWords - iWord );
	} else {
		nTotal += sirSIMDScalarOpsCountBits( pLeft + iWord, nWords - iWord );
	}
	return nTotal;
}

bool SIRSIMDAVX2::equals( const void *pLeft, const void *pRight, uint32_t nBytes ) noexcept
{
	const uint8_t *pA = static_cast<const uint8_t *>( pLeft );
	const uint8_t *pB = static_cast<const uint8_t *>( pRight );
	uint32_t iByte = 0;
	for ( ; nBytes - iByte >= 32; iByte += 32 ) {
		const __m256i szA = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pA + iByte ) );
		const __m256i szB = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pB + iByte ) );
		if ( static_cast<uint32_t>( _mm256_movemask_epi8( _mm256_cmpeq_epi8( szA, szB ) ) ) != UINT32_MAX ) {
			return false;
		}
	}
	return sirSIMDX86Equals( pA + iByte, pB + iByte, nBytes - iByte );
}

static SIR_FORCEINLINE __m256i foldAscii256( __m256i vData ) noexcept
{
	const __m256i vLetters =
		_mm256_and_si256( _mm256_cmpgt_epi8( vData, _mm256_set1_epi8( 'A' - 1 ) ), _mm256_cmpgt_epi8( _mm256_set1_epi8( 'Z' + 1 ), vData ) );
	return _mm256_or_si256( vData, _mm256_and_si256( vLetters, _mm256_set1_epi8( 32 ) ) );
}

bool SIRSIMDAVX2::equalsAsciiInsensitive( const uint8_t *pLeft, const uint8_t *pRight, uint32_t nBytes ) noexcept
{
	uint32_t i = 0;
	for ( ; nBytes - i >= 32; i += 32 ) {
		const __m256i vLeft = foldAscii256( _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pLeft + i ) ) );
		const __m256i vRight = foldAscii256( _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pRight + i ) ) );
		if ( static_cast<uint32_t>( _mm256_movemask_epi8( _mm256_cmpeq_epi8( vLeft, vRight ) ) ) != UINT32_MAX ) {
			return false;
		}
	}
	return i == nBytes || sirSIMDX86EqualsAsciiInsensitive( pLeft + i, pRight + i, nBytes - i );
}

uint32_t SIRSIMDAVX2::findByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	const __m256i szTarget = _mm256_set1_epi8( static_cast<char>( nNeedle ) );
	uint32_t iByte = 0;
	for ( ; nBytes - iByte >= 32; iByte += 32 ) {
		const __m256i szData = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData + iByte ) );
		const uint32_t nMask = static_cast<uint32_t>( _mm256_movemask_epi8( _mm256_cmpeq_epi8( szData, szTarget ) ) );
		if ( nMask != 0 ) {
#if defined( _MSC_VER )
			unsigned long iMatch = 0;
			_BitScanForward( &iMatch, nMask );
			return iByte + static_cast<uint32_t>( iMatch );
#else
			return iByte + static_cast<uint32_t>( __builtin_ctz( nMask ) );
#endif
		}
	}
	const uint32_t iTail = sirSIMDX86FindByte( pData + iByte, nBytes - iByte, nNeedle );
	return iTail == UINT32_MAX ? UINT32_MAX : iByte + iTail;
}

uint32_t SIRSIMDAVX2::matchMask( const uint8_t *pData, uint32_t nValid, uint8_t nNeedle ) noexcept
{
	if ( nValid < 32 ) {
		return sirSIMDX86MatchMask( pData, nValid, static_cast<uint8_t>( nNeedle ) );
	}
	const __m256i szTarget = _mm256_set1_epi8( static_cast<char>( nNeedle ) );
	const __m256i szData = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData ) );
	return static_cast<uint32_t>( _mm256_movemask_epi8( _mm256_cmpeq_epi8( szData, szTarget ) ) );
}

uint32_t SIRSIMDAVX2::findU32( const uint32_t *pData, uint32_t nCount, uint32_t nNeedle ) noexcept
{
	const __m256i szTarget = _mm256_set1_epi32( static_cast<int>( nNeedle ) );
	uint32_t iValue = 0;
	for ( ; nCount - iValue >= 8; iValue += 8 ) {
		const __m256i szData = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData + iValue ) );
		const uint32_t nMask = static_cast<uint32_t>( _mm256_movemask_ps( _mm256_castsi256_ps( _mm256_cmpeq_epi32( szData, szTarget ) ) ) );
		if ( nMask != 0 ) {
#if defined( _MSC_VER )
			unsigned long iMatch = 0;
			_BitScanForward( &iMatch, nMask );
			return iValue + static_cast<uint32_t>( iMatch );
#else
			return iValue + static_cast<uint32_t>( __builtin_ctz( nMask ) );
#endif
		}
	}
	const uint32_t iTail = sirSIMDX86FindU32( pData + iValue, nCount - iValue, nNeedle );
	return iTail == UINT32_MAX ? UINT32_MAX : iValue + iTail;
}

uint64_t SIRSIMDAVX2::countBits( const uint64_t *pData, uint32_t nWords ) noexcept
{
	if ( nWords >= 1024 ) {
		return sirSIMDAVX2CountWordRange<false>( pData, nullptr, nullptr, nWords );
	}
	const __m256i szLookup = _mm256_setr_epi8( 0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4, 0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4 );
	const __m256i szNibble = _mm256_set1_epi8( 0x0f );
	const __m256i szZero = _mm256_setzero_si256();
	__m256i vTotal = _mm256_setzero_si256();
	uint32_t iWord = 0;
	for ( ; nWords - iWord >= 4; iWord += 4 ) {
		const __m256i szData = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData + iWord ) );
		const __m256i szLo = _mm256_and_si256( szData, szNibble );
		const __m256i szHi = _mm256_and_si256( _mm256_srli_epi16( szData, 4 ), szNibble );
		const __m256i szCounts = _mm256_add_epi8( _mm256_shuffle_epi8( szLookup, szLo ), _mm256_shuffle_epi8( szLookup, szHi ) );
		const __m256i szSum = _mm256_sad_epu8( szCounts, szZero );
		vTotal = _mm256_add_epi64( vTotal, szSum );
	}
	uint64_t szTotals[4];
	_mm256_storeu_si256( reinterpret_cast<__m256i *>( szTotals ), vTotal );
	return szTotals[0] + szTotals[1] + szTotals[2] + szTotals[3] + sirSIMDScalarOpsCountBits( pData + iWord, nWords - iWord );
}

uint32_t SIRSIMDAVX2::asciiPrefix( const uint8_t *pData, uint32_t nBytes ) noexcept
{
	uint32_t iByte = 0;
	for ( ; nBytes - iByte >= 32; iByte += 32 ) {
		const __m256i szData = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData + iByte ) );
		const uint32_t nMask = static_cast<uint32_t>( _mm256_movemask_epi8( szData ) );
		if ( nMask != 0 ) {
			return iByte + SIRBitOps::firstBit32( nMask );
		}
	}
	return iByte + sirSIMDX86AsciiPrefix( pData + iByte, nBytes - iByte );
}

uint32_t SIRSIMDAVX2::findLastByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	const __m256i szNeedle = _mm256_set1_epi8( static_cast<char>( nNeedle ) );
	uint32_t iEnd = nBytes;
	for ( ; iEnd >= 32; iEnd -= 32 ) {
		const __m256i szData = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData + iEnd - 32 ) );
		const uint32_t nMask = static_cast<uint32_t>( _mm256_movemask_epi8( _mm256_cmpeq_epi8( szData, szNeedle ) ) );
		if ( nMask != 0 ) {
			return iEnd - 32 + SIRBitOps::lastBit32( nMask );
		}
	}
	return sirSIMDX86FindLastByte( pData, iEnd, nNeedle );
}

uint32_t SIRSIMDAVX2::findNotByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	const __m256i szNeedle = _mm256_set1_epi8( static_cast<char>( nNeedle ) );
	uint32_t iByte = 0;
	for ( ; nBytes - iByte >= 32; iByte += 32 ) {
		const __m256i szData = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData + iByte ) );
		const uint32_t nMask = ~static_cast<uint32_t>( _mm256_movemask_epi8( _mm256_cmpeq_epi8( szData, szNeedle ) ) );
		if ( nMask != 0 ) {
			return iByte + SIRBitOps::firstBit32( nMask );
		}
	}
	const uint32_t iTail = sirSIMDX86FindNotByte( pData + iByte, nBytes - iByte, nNeedle );
	return iTail == UINT32_MAX ? UINT32_MAX : iByte + iTail;
}

uint32_t SIRSIMDAVX2::findEitherByte( const uint8_t *pData, uint32_t nBytes, uint8_t nFirst, uint8_t nSecond ) noexcept
{
	const __m256i szFirst = _mm256_set1_epi8( static_cast<char>( nFirst ) );
	const __m256i szSecond = _mm256_set1_epi8( static_cast<char>( nSecond ) );
	uint32_t iByte = 0;
	for ( ; nBytes - iByte >= 32; iByte += 32 ) {
		const __m256i szData = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData + iByte ) );
		const __m256i szMatch = _mm256_or_si256( _mm256_cmpeq_epi8( szData, szFirst ), _mm256_cmpeq_epi8( szData, szSecond ) );
		const uint32_t nMask = static_cast<uint32_t>( _mm256_movemask_epi8( szMatch ) );
		if ( nMask != 0 ) {
			return iByte + SIRBitOps::firstBit32( nMask );
		}
	}
	const uint32_t iTail = sirSIMDX86FindEitherByte( pData + iByte, nBytes - iByte, nFirst, nSecond );
	return iTail == UINT32_MAX ? UINT32_MAX : iByte + iTail;
}

uint32_t SIRSIMDAVX2::eitherMask( const uint8_t *pData, uint32_t nValid, uint8_t nFirst, uint8_t nSecond ) noexcept
{
	if ( nValid < 32 ) {
		return sirSIMDX86EitherMask( pData, nValid, nFirst, nSecond );
	}
	const __m256i szData = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData ) );
	const __m256i szMatch = _mm256_or_si256( _mm256_cmpeq_epi8( szData, _mm256_set1_epi8( static_cast<char>( nFirst ) ) ),
		_mm256_cmpeq_epi8( szData, _mm256_set1_epi8( static_cast<char>( nSecond ) ) ) );
	return static_cast<uint32_t>( _mm256_movemask_epi8( szMatch ) );
}

uint32_t SIRSIMDAVX2::highMask( const uint8_t *pData, uint32_t nValid ) noexcept
{
	if ( nValid < 32 ) {
		return sirSIMDX86HighMask( pData, nValid );
	}
	return static_cast<uint32_t>( _mm256_movemask_epi8( _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData ) ) ) );
}

uint32_t SIRSIMDAVX2::countEqualU32( const uint32_t *pData, uint32_t nCount, uint32_t nNeedle ) noexcept
{
	const __m256i szNeedle = _mm256_set1_epi32( static_cast<int>( nNeedle ) );
	uint32_t nTotal = 0;
	uint32_t iValue = 0;
	for ( ; nCount - iValue >= 8; iValue += 8 ) {
		const __m256i szData = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData + iValue ) );
		const uint32_t nMask = static_cast<uint32_t>( _mm256_movemask_ps( _mm256_castsi256_ps( _mm256_cmpeq_epi32( szData, szNeedle ) ) ) );
#if defined( _MSC_VER )
		nTotal += static_cast<uint32_t>( __popcnt( nMask ) );
#else
		nTotal += static_cast<uint32_t>( __builtin_popcount( nMask ) );
#endif
	}
	return nTotal + sirSIMDX86CountEqualU32( pData + iValue, nCount - iValue, nNeedle );
}

uint32_t SIRSIMDAVX2::findNonzeroU64( const uint64_t *pData, uint32_t nWords ) noexcept
{
	const __m256i szZero = _mm256_setzero_si256();
	uint32_t iWord = 0;
	for ( ; nWords - iWord >= 4; iWord += 4 ) {
		const __m256i szData = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData + iWord ) );
		const uint32_t nZeroMask = static_cast<uint32_t>( _mm256_movemask_pd( _mm256_castsi256_pd( _mm256_cmpeq_epi64( szData, szZero ) ) ) );
		if ( nZeroMask != 15 ) {
			return iWord + SIRBitOps::firstBit32( ( ~nZeroMask ) & 15u );
		}
	}
	const uint32_t iTail = sirSIMDX86FindNonzeroU64( pData + iWord, nWords - iWord );
	return iTail == UINT32_MAX ? UINT32_MAX : iWord + iTail;
}

void SIRSIMDAVX2::bitwiseWords( uint64_t *pOutput, const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords, SIRSIMDBitwiseOp eOp ) noexcept
{
	uint32_t iWord = 0;
	for ( ; nWords - iWord >= 4; iWord += 4 ) {
		const __m256i szLeft = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pLeft + iWord ) );
		const __m256i szRight = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pRight + iWord ) );
		__m256i szResult;
		switch ( eOp ) {
		case SIRSIMDBitwiseOp::And:
			szResult = _mm256_and_si256( szLeft, szRight );
			break;
		case SIRSIMDBitwiseOp::Or:
			szResult = _mm256_or_si256( szLeft, szRight );
			break;
		case SIRSIMDBitwiseOp::Xor:
			szResult = _mm256_xor_si256( szLeft, szRight );
			break;
		case SIRSIMDBitwiseOp::AndNot:
			szResult = _mm256_andnot_si256( szRight, szLeft );
			break;
		default:
			return;
		}
		_mm256_storeu_si256( reinterpret_cast<__m256i *>( pOutput + iWord ), szResult );
	}
	sirSIMDX86BitwiseWords( pOutput + iWord, pLeft + iWord, pRight + iWord, nWords - iWord, eOp );
}

uint64_t SIRSIMDAVX2::countIntersection( const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords ) noexcept
{
	if ( nWords >= 32 ) {
		return sirSIMDAVX2CountWordRange<true>( pLeft, pRight, nullptr, nWords );
	}
	const __m256i szLookup = _mm256_setr_epi8( 0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4, 0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4 );
	const __m256i szNibble = _mm256_set1_epi8( 0x0f );
	const __m256i szZero = _mm256_setzero_si256();
	uint64_t nTotal = 0;
	uint32_t iWord = 0;
	for ( ; nWords - iWord >= 4; iWord += 4 ) {
		const __m256i szLeft = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pLeft + iWord ) );
		const __m256i szRight = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pRight + iWord ) );
		const __m256i szBits = _mm256_and_si256( szLeft, szRight );
		const __m256i szLo = _mm256_and_si256( szBits, szNibble );
		const __m256i szHi = _mm256_and_si256( _mm256_srli_epi16( szBits, 4 ), szNibble );
		const __m256i szCounts = _mm256_add_epi8( _mm256_shuffle_epi8( szLookup, szLo ), _mm256_shuffle_epi8( szLookup, szHi ) );
		const __m256i szSum = _mm256_sad_epu8( szCounts, szZero );
		alignas( 32 ) uint64_t szLanes[4];
		_mm256_store_si256( reinterpret_cast<__m256i *>( szLanes ), szSum );
		nTotal += szLanes[0] + szLanes[1] + szLanes[2] + szLanes[3];
	}
	return nTotal + sirSIMDScalarOpsCountIntersection( pLeft + iWord, pRight + iWord, nWords - iWord );
}

void SIRSIMDAVX2::unpackFixedU8( uint8_t *pOutput, const uint8_t *pPacked, uint32_t nValues, uint8_t nBits ) noexcept
{
	if ( nBits != 4 ) {
		sirSIMDScalarOpsUnpackFixedU8( pOutput, pPacked, nValues, nBits );
		return;
	}
	const __m256i szNibble = _mm256_set1_epi8( 0x0f );
	uint32_t iValue = 0;
	for ( ; nValues - iValue >= 64; iValue += 64 ) {
		const __m256i szPacked = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pPacked + iValue / 2 ) );
		const __m256i szLo = _mm256_and_si256( szPacked, szNibble );
		const __m256i szHi = _mm256_and_si256( _mm256_srli_epi16( szPacked, 4 ), szNibble );
		const __m256i szUnpack0 = _mm256_unpacklo_epi8( szLo, szHi );
		const __m256i szUnpack1 = _mm256_unpackhi_epi8( szLo, szHi );
		const __m256i szFirst = _mm256_permute2x128_si256( szUnpack0, szUnpack1, 0x20 );
		const __m256i szSecond = _mm256_permute2x128_si256( szUnpack0, szUnpack1, 0x31 );
		_mm256_storeu_si256( reinterpret_cast<__m256i *>( pOutput + iValue ), szFirst );
		_mm256_storeu_si256( reinterpret_cast<__m256i *>( pOutput + iValue + 32 ), szSecond );
	}
	sirSIMDX86UnpackFixedU8( pOutput + iValue, pPacked + iValue / 2, nValues - iValue, nBits );
}

void SIRSIMDAVX2::lowerAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept
{
	const __m256i szLow = _mm256_set1_epi8( 'A' - 1 );
	const __m256i szHigh = _mm256_set1_epi8( 'Z' + 1 );
	const __m256i szCaseBit = _mm256_set1_epi8( 32 );
	uint32_t iByte = 0;
	for ( ; nBytes - iByte >= 32; iByte += 32 ) {
		const __m256i szInput = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pInput + iByte ) );
		const __m256i szLetters = _mm256_and_si256( _mm256_cmpgt_epi8( szInput, szLow ), _mm256_cmpgt_epi8( szHigh, szInput ) );
		const __m256i szOutput = _mm256_or_si256( szInput, _mm256_and_si256( szLetters, szCaseBit ) );
		_mm256_storeu_si256( reinterpret_cast<__m256i *>( pOutput + iByte ), szOutput );
	}
	sirSIMDX86LowerAscii( pOutput + iByte, pInput + iByte, nBytes - iByte );
}

void SIRSIMDAVX2::upperAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept
{
	const __m256i szLow = _mm256_set1_epi8( 'a' - 1 );
	const __m256i szHigh = _mm256_set1_epi8( 'z' + 1 );
	const __m256i szCaseBit = _mm256_set1_epi8( 32 );
	uint32_t iByte = 0;
	for ( ; nBytes - iByte >= 32; iByte += 32 ) {
		const __m256i szInput = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pInput + iByte ) );
		const __m256i szLetters = _mm256_and_si256( _mm256_cmpgt_epi8( szInput, szLow ), _mm256_cmpgt_epi8( szHigh, szInput ) );
		const __m256i szOutput = _mm256_andnot_si256( _mm256_and_si256( szLetters, szCaseBit ), szInput );
		_mm256_storeu_si256( reinterpret_cast<__m256i *>( pOutput + iByte ), szOutput );
	}
	sirSIMDX86UpperAscii( pOutput + iByte, pInput + iByte, nBytes - iByte );
}

size_t SIRSIMDAVX2::matchingBytes( const uint8_t *pLeft, const uint8_t *pRight, size_t nCount ) noexcept
{
	return SIRSIMDContainerOps::matchingBytes( pLeft, pRight, nCount );
}

bool SIRSIMDAVX2::containsU32( const uint32_t *pData, uint32_t nCount, uint32_t nKey ) noexcept
{
	return SIRSIMDContainerOps::containsU32( pData, nCount, nKey );
}

uint32_t SIRSIMDAVX2::matchU32Mask( const uint32_t *pData, uint32_t nCount, uint32_t nKey ) noexcept
{
	return SIRSIMDContainerOps::matchU32Mask( pData, nCount, nKey );
}

uint32_t SIRSIMDAVX2::lowerBound32( const SIRSIMDKeyRange& rRange, uint32_t nKey ) noexcept
{
	return SIRSIMDContainerOps::lowerBound32( rRange, nKey );
}

uint32_t SIRSIMDAVX2::findProjected32( const SIRSIMDKeyRange& rRange, uint32_t nKey ) noexcept
{
	return SIRSIMDContainerOps::findProjected32( rRange, nKey );
}

void SIRSIMDAVX2::flipWords( uint64_t *pWords, uint32_t nCount ) noexcept
{
	SIRSIMDContainerOps::flipWords( pWords, nCount );
}

bool SIRSIMDAVX2::anyWordGroup8( const uint64_t *pWords, uint64_t nInvert ) noexcept
{
	return SIRSIMDContainerOps::anyWordGroup8( pWords, nInvert );
}

uint32_t SIRSIMDAVX2::nonzeroMask4( const uint64_t *pWords, uint64_t nInvert ) noexcept
{
	return SIRSIMDContainerOps::nonzeroMask4( pWords, nInvert );
}

uint32_t SIRSIMDAVX2::maskedEqual4( const uint64_t *pWords, uint64_t nMask, uint64_t nKey ) noexcept
{
	return SIRSIMDContainerOps::maskedEqual4( pWords, nMask, nKey );
}

uint64_t SIRSIMDAVX2::selectPacked4( const uint64_t *pWords, uint64_t nMask, uint64_t nKey, bool& rTerminal ) noexcept
{
	return SIRSIMDContainerOps::selectPacked4( pWords, nMask, nKey, rTerminal );
}

uint32_t SIRSIMDAVX2::signMask4( const uint64_t *pWords ) noexcept
{
	return SIRSIMDContainerOps::signMask4( pWords );
}

uint32_t SIRSIMDAVX2::maskedEqual8( const uint64_t *pWords, uint64_t nMask, uint64_t nKey ) noexcept
{
	return SIRSIMDContainerOps::maskedEqual8( pWords, nMask, nKey );
}

uint64_t SIRSIMDAVX2::selectPacked8( const uint64_t *pWords, uint64_t nMask, uint64_t nKey, bool& rTerminal ) noexcept
{
	return SIRSIMDContainerOps::selectPacked8( pWords, nMask, nKey, rTerminal );
}

uint32_t SIRSIMDAVX2::signMask8( const uint64_t *pWords ) noexcept
{
	return SIRSIMDContainerOps::signMask8( pWords );
}

uint64_t SIRSIMDAVX2::selectPacked2( const uint64_t *pWords, uint64_t nMask, uint64_t nKey ) noexcept
{
	return SIRSIMDContainerOps::selectPacked2( pWords, nMask, nKey );
}

SIRSIMDControlMasks SIRSIMDAVX2::compareControl( const uint8_t *pControl, uint32_t nCount, uint8_t nFingerprint ) noexcept
{
	return SIRSIMDContainerOps::compareControl( pControl, nCount, nFingerprint );
}

uint32_t SIRSIMDAVX2::compactControlMask( const uint8_t *pControl, uint32_t iStart, uint32_t nCount, uint8_t nState ) noexcept
{
	return SIRSIMDContainerOps::compactControlMask( pControl, iStart, nCount, nState, false );
}

uint32_t SIRSIMDAVX2::compactLiveMask( const uint8_t *pControl, uint32_t iStart, uint32_t nCount ) noexcept
{
	return SIRSIMDContainerOps::compactControlMask( pControl, iStart, nCount, 0, true );
}

SIRSIMDControlMasks SIRSIMDAVX2::compareCompactControl( const uint8_t *pControl, uint32_t nCount, uint8_t nFingerprint ) noexcept
{
	return SIRSIMDContainerOps::compareCompactControl( pControl, nCount, nFingerprint );
}

void SIRSIMDAVX2::shiftBytes( void *pDestination, const void *pSource, size_t nBytes, bool bRight ) noexcept
{
	if ( bRight ) {
		SIRSIMDContainerOps::shiftBytes<true>( pDestination, pSource, nBytes );
	} else {
		SIRSIMDContainerOps::shiftBytes<false>( pDestination, pSource, nBytes );
	}
}

void SIRSIMDAVX2::compactEight( uint32_t *pOutput, const uint32_t *pInput, uint32_t nMask ) noexcept
{
	SIRSIMDContainerOps::compactEight( pOutput, pInput, nMask );
}

uint32_t SIRSIMDAVX2::validPrefix( const uint64_t *pValues, uint32_t nCount, uint64_t nLimit ) noexcept
{
	return SIRSIMDContainerOps::validPrefix( pValues, nCount, nLimit );
}

// Four 9..14-bit fields occupy at most 63 bits including initial byte offset.
// The original R4 shuffle/shift decode is compiled only in the AVX2 backend.
template <uint32_t Bits>
static SIR_FORCEINLINE __m128i sirSIMDAVX2PackedFour( const uint64_t *pWords, uint64_t iBit ) noexcept
{
	constexpr int A = Bits / 8;
	constexpr int B = 2 * Bits / 8;
	constexpr int C = 3 * Bits / 8;
	const __m128i vShuffle = _mm_setr_epi8( 0, 1, 2, 3, A, A + 1, A + 2, A + 3, B, B + 1, B + 2, B + 3, C, C + 1, C + 2, C + 3 );
	const __m128i vShift = _mm_add_epi32( _mm_setr_epi32( 0, Bits & 7, ( 2 * Bits ) & 7, ( 3 * Bits ) & 7 ), _mm_set1_epi32( static_cast<int>( iBit & 7 ) ) );
	__m128i vBytes = _mm_setzero_si128();
	memcpy( &vBytes, reinterpret_cast<const uint8_t *>( pWords ) + ( iBit >> 3 ), sizeof( uint64_t ) );
	return _mm_and_si128( _mm_srlv_epi32( _mm_shuffle_epi8( vBytes, vShuffle ), vShift ), _mm_set1_epi32( ( 1 << Bits ) - 1 ) );
}

template <uint32_t Bits>
static uint32_t sirSIMDAVX2UnpackPacked( const SIRSIMDPackedRange& rRange, uint32_t *pValues ) noexcept
{
	uint32_t i = 0;
	for ( ; rRange.nCount - i >= 4; i += 4 ) {
		const __m128i vValues = sirSIMDAVX2PackedFour<Bits>( rRange.pWords, rRange.iBit + uint64_t( i ) * Bits );
		_mm_storeu_si128( reinterpret_cast<__m128i *>( pValues + i ), vValues );
	}
	return i;
}

template <uint32_t Bits>
static bool sirSIMDAVX2ContainsPacked( const SIRSIMDPackedRange& rRange, uint32_t nKey ) noexcept
{
	const __m128i vKey = _mm_set1_epi32( static_cast<int>( nKey ) );
	uint32_t i = 0;
	for ( ; rRange.nCount - i >= 4; i += 4 ) {
		const __m128i vValues = sirSIMDAVX2PackedFour<Bits>( rRange.pWords, rRange.iBit + uint64_t( i ) * Bits );
		if ( _mm_movemask_epi8( _mm_cmpeq_epi32( vValues, vKey ) ) != 0 ) {
			return true;
		}
	}
	for ( ; i < rRange.nCount; ++i ) {
		if ( sirSIMDReadPacked32( rRange.pWords, rRange.iBit + uint64_t( i ) * Bits, Bits ) == nKey ) {
			return true;
		}
	}
	return false;
}

void SIRSIMDAVX2::unpackBitRange32( const SIRSIMDPackedRange& rRange, uint32_t *pValues ) noexcept
{
	if ( rRange.nCount == 0 ) {
		return;
	}
	uint32_t i = 0;
	if ( ( rRange.iBit & 7 ) == 0 ) {
		i = unpackAligned( reinterpret_cast<const uint8_t *>( rRange.pWords ) + ( rRange.iBit >> 3 ), pValues, rRange.nCount, rRange.nBits );
	}
	if ( i == 0 ) {
		switch ( rRange.nBits ) {
		case 9:
			i = sirSIMDAVX2UnpackPacked<9>( rRange, pValues );
			break;
		case 10:
			i = sirSIMDAVX2UnpackPacked<10>( rRange, pValues );
			break;
		case 11:
			i = sirSIMDAVX2UnpackPacked<11>( rRange, pValues );
			break;
		case 12:
			i = sirSIMDAVX2UnpackPacked<12>( rRange, pValues );
			break;
		case 13:
			i = sirSIMDAVX2UnpackPacked<13>( rRange, pValues );
			break;
		case 14:
			i = sirSIMDAVX2UnpackPacked<14>( rRange, pValues );
			break;
		default:
			break;
		}
	}
	for ( ; i < rRange.nCount; ++i ) {
		pValues[i] = sirSIMDReadPacked32( rRange.pWords, rRange.iBit + uint64_t( i ) * rRange.nBits, rRange.nBits );
	}
}

bool SIRSIMDAVX2::containsPacked32( const SIRSIMDPackedRange& rRange, uint32_t nKey ) noexcept
{
	if ( rRange.nCount == 0 ) {
		return false;
	}
	if ( uint64_t( nKey ) >= ( UINT64_C( 1 ) << rRange.nBits ) ) {
		return false;
	}
	switch ( rRange.nBits ) {
	case 9:
		return sirSIMDAVX2ContainsPacked<9>( rRange, nKey );
	case 10:
		return sirSIMDAVX2ContainsPacked<10>( rRange, nKey );
	case 11:
		return sirSIMDAVX2ContainsPacked<11>( rRange, nKey );
	case 12:
		return sirSIMDAVX2ContainsPacked<12>( rRange, nKey );
	case 13:
		return sirSIMDAVX2ContainsPacked<13>( rRange, nKey );
	case 14:
		return sirSIMDAVX2ContainsPacked<14>( rRange, nKey );
	default:
		break;
	}
	uint32_t i = 0;
	if ( rRange.nBits == 16 && ( rRange.iBit & 7 ) == 0 ) {
		const uint8_t *pData = reinterpret_cast<const uint8_t *>( rRange.pWords ) + ( rRange.iBit >> 3 );
		const __m256i vKey = _mm256_set1_epi16( static_cast<short>( nKey ) );
		for ( ; rRange.nCount - i >= 16; i += 16 ) {
			const __m256i vData = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData + size_t( i ) * 2 ) );
			if ( _mm256_movemask_epi8( _mm256_cmpeq_epi16( vData, vKey ) ) != 0 ) {
				return true;
			}
		}
	}
	for ( ; i < rRange.nCount; ++i ) {
		if ( sirSIMDReadPacked32( rRange.pWords, rRange.iBit + uint64_t( i ) * rRange.nBits, rRange.nBits ) == nKey ) {
			return true;
		}
	}
	return false;
}

uint32_t SIRSIMDAVX2::unpackAligned( const uint8_t *pBytes, uint32_t *pValues, uint32_t nCount, uint32_t nBits ) noexcept
{
	switch ( nBits ) {
	case 4:
		return SIRSIMDContainerOps::unpackAligned<4>( pBytes, pValues, nCount );
	case 8:
		return SIRSIMDContainerOps::unpackAligned<8>( pBytes, pValues, nCount );
	case 12:
		return SIRSIMDContainerOps::unpack12( pBytes, pValues, nCount );
	case 16:
		return SIRSIMDContainerOps::unpackAligned<16>( pBytes, pValues, nCount );
	case 20:
		return SIRSIMDContainerOps::unpackAligned<20>( pBytes, pValues, nCount );
	case 24:
		return SIRSIMDContainerOps::unpackAligned<24>( pBytes, pValues, nCount );
	case 32:
		return SIRSIMDContainerOps::unpackAligned<32>( pBytes, pValues, nCount );
	default:
		return 0;
	}
}

uint32_t SIRSIMDAVX2::packAligned( const uint32_t *pValues, uint8_t *pBytes, uint32_t nCount, uint32_t nBits ) noexcept
{
	switch ( nBits ) {
	case 4:
		return SIRSIMDContainerOps::packAligned<4>( pValues, pBytes, nCount );
	case 8:
		return SIRSIMDContainerOps::packAligned<8>( pValues, pBytes, nCount );
	case 12:
		return SIRSIMDContainerOps::packAligned<12>( pValues, pBytes, nCount );
	case 16:
		return SIRSIMDContainerOps::packAligned<16>( pValues, pBytes, nCount );
	case 20:
		return SIRSIMDContainerOps::packAligned<20>( pValues, pBytes, nCount );
	case 24:
		return SIRSIMDContainerOps::packAligned<24>( pValues, pBytes, nCount );
	case 32:
		return SIRSIMDContainerOps::packAligned<32>( pValues, pBytes, nCount );
	default:
		return 0;
	}
}

uint32_t SIRSIMDAVX2::packNarrow( const uint64_t *pValues, uint32_t nCount, uint32_t nBits, uint64_t *pWords ) noexcept
{
	switch ( nBits ) {
	case 8:
		return SIRSIMDContainerOps::packNarrow<8>( pValues, nCount, pWords );
	case 16:
		return SIRSIMDContainerOps::packNarrow<16>( pValues, nCount, pWords );
	case 32:
		return SIRSIMDContainerOps::packNarrow<32>( pValues, nCount, pWords );
	default:
		return 0;
	}
}

uint32_t SIRSIMDAVX2::findBestFit32( const SIRSIMDExtentRange& rRange, uint32_t nMinimum, uint32_t nAlignment ) noexcept
{
	if ( rRange.nCount < 16 || nMinimum == UINT32_MAX ) {
		return sirSIMDScalarOpsBestFit32( rRange, nMinimum, nAlignment, UINT32_MAX );
	}
	uint32_t nBest = UINT32_MAX;
	uint32_t nBestBytes = UINT32_MAX;
	const __m256i vMinimum = _mm256_set1_epi32( static_cast<int32_t>( nMinimum ) );
	const __m256i vInvalid = _mm256_set1_epi32( -1 );
	const __m256i vAlignMask = _mm256_set1_epi32( static_cast<int32_t>( nAlignment - 1 ) );
	__m256i vBest = vInvalid;
	__m256i vBestIndex = vInvalid;
	__m256i vIndices = _mm256_setr_epi32( 0, 1, 2, 3, 4, 5, 6, 7 );
	const __m256i vStep = _mm256_set1_epi32( 8 );
	uint32_t i = 0;
	for ( ; rRange.nCount - i >= 8; i += 8 ) {
		const __m256i vSizes = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( rRange.pSizes + i ) );
		__m256i vExact = _mm256_cmpeq_epi32( vSizes, vMinimum );
		const __m256i vOffsets = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( rRange.pOffsets + i ) );
		const __m256i vPadding = _mm256_and_si256( _mm256_sub_epi32( _mm256_setzero_si256(), vOffsets ), vAlignMask );
		const __m256i vRemaining = _mm256_sub_epi32( vSizes, vMinimum );
		const __m256i vValid = _mm256_and_si256(
			_mm256_cmpeq_epi32( _mm256_max_epu32( vSizes, vMinimum ), vSizes ), _mm256_cmpeq_epi32( _mm256_max_epu32( vRemaining, vPadding ), vRemaining ) );
		vExact = _mm256_and_si256( vExact, vValid );
		const uint32_t nExact = static_cast<uint32_t>( _mm256_movemask_ps( _mm256_castsi256_ps( vExact ) ) );
		if ( nExact != 0 ) {
			return i + SIRBitOps::firstBit32( nExact );
		}
		const __m256i vCandidate = _mm256_blendv_epi8( vInvalid, vSizes, vValid );
		const __m256i vNewBest = _mm256_min_epu32( vBest, vCandidate );
		const __m256i vKeepIndex = _mm256_cmpeq_epi32( vNewBest, vBest );
		vBestIndex = _mm256_blendv_epi8( vIndices, vBestIndex, vKeepIndex );
		vBest = vNewBest;
		vIndices = _mm256_add_epi32( vIndices, vStep );
	}
	__m128i vMin = _mm_min_epu32( _mm256_castsi256_si128( vBest ), _mm256_extracti128_si256( vBest, 1 ) );
	vMin = _mm_min_epu32( vMin, _mm_shuffle_epi32( vMin, _MM_SHUFFLE( 1, 0, 3, 2 ) ) );
	vMin = _mm_min_epu32( vMin, _mm_shuffle_epi32( vMin, _MM_SHUFFLE( 2, 3, 0, 1 ) ) );
	nBestBytes = static_cast<uint32_t>( _mm_cvtsi128_si32( vMin ) );
	const __m256i vWanted = _mm256_set1_epi32( static_cast<int32_t>( nBestBytes ) );
	const __m256i vMatches = _mm256_cmpeq_epi32( vBest, vWanted );
	const __m256i vMatchingIndices = _mm256_blendv_epi8( vInvalid, vBestIndex, vMatches );
	__m128i vMinIndex = _mm_min_epu32( _mm256_castsi256_si128( vMatchingIndices ), _mm256_extracti128_si256( vMatchingIndices, 1 ) );
	vMinIndex = _mm_min_epu32( vMinIndex, _mm_shuffle_epi32( vMinIndex, _MM_SHUFFLE( 1, 0, 3, 2 ) ) );
	vMinIndex = _mm_min_epu32( vMinIndex, _mm_shuffle_epi32( vMinIndex, _MM_SHUFFLE( 2, 3, 0, 1 ) ) );
	nBest = static_cast<uint32_t>( _mm_cvtsi128_si32( vMinIndex ) );
	const uint32_t iTail = sirSIMDScalarOpsBestFit32( { rRange.pOffsets + i, rRange.pSizes + i, rRange.nCount - i }, nMinimum, nAlignment, nBestBytes );
	return iTail == UINT32_MAX ? nBest : i + iTail;
}

bool SIRSIMDAVX2::anyMasked32( const SIRSIMDKeyRange& rRange, uint32_t nOffset, uint32_t nMask ) noexcept
{
	if ( rRange.nStride != 4 && rRange.nStride != 8 && rRange.nStride != 16 ) {
		return sirSIMDScalarOpsAnyMasked32( rRange, nOffset, nMask );
	}
	const uint8_t *pBytes = static_cast<const uint8_t *>( rRange.pData );
	const __m256i vMask = _mm256_set1_epi32( static_cast<int32_t>( nMask ) );
	const __m256i vIndices = _mm256_mullo_epi32( _mm256_setr_epi32( 0, 1, 2, 3, 4, 5, 6, 7 ), _mm256_set1_epi32( rRange.nStride ) );
	uint32_t i = 0;
	for ( ; rRange.nCount - i >= 8; i += 8 ) {
		const uint8_t *pGroup = pBytes + size_t( i ) * rRange.nStride + nOffset;
		const __m256i vValues = rRange.nStride == 4 ? _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pGroup ) )
													: _mm256_i32gather_epi32( reinterpret_cast<const int *>( pGroup ), vIndices, 1 );
		if ( !_mm256_testz_si256( vValues, vMask ) ) {
			return true;
		}
	}
	if ( i == rRange.nCount ) {
		return false;
	}
	return sirSIMDScalarOpsAnyMasked32( { pBytes + size_t( i ) * rRange.nStride, rRange.nCount - i, rRange.nStride, rRange.bSigned }, nOffset, nMask );
}

uint64_t SIRSIMDAVX2::countIntersectionAndNot( const uint64_t *pLeft, const uint64_t *pRight, const uint64_t *pExcluded, uint32_t nWords ) noexcept
{
	return sirSIMDAVX2CountWordRange<true, true>( pLeft, pRight, pExcluded, nWords );
}

void SIRSIMDAVX2::mathBinaryFloat( float *pOutput, const float *pLeft, const float *pRight, uint32_t nCount, SIRSIMDBinaryOp eOp ) noexcept
{
	uint32_t i = 0;
	for ( ; nCount - i >= 8; i += 8 ) {
		const __m256 vL = _mm256_loadu_ps( pLeft + i );
		const __m256 vR = _mm256_loadu_ps( pRight + i );
		__m256 vRes;
		switch ( eOp ) {
		case SIRSIMDBinaryOp::Add:
			vRes = _mm256_add_ps( vL, vR );
			break;
		case SIRSIMDBinaryOp::Subtract:
			vRes = _mm256_sub_ps( vL, vR );
			break;
		case SIRSIMDBinaryOp::Multiply:
			vRes = _mm256_mul_ps( vL, vR );
			break;
		case SIRSIMDBinaryOp::Divide:
			vRes = _mm256_div_ps( vL, vR );
			break;
		default:
			vRes = vL;
			break;
		}
		_mm256_storeu_ps( pOutput + i, vRes );
	}
	// Fall back to SSE2 for the remaining 1-7 elements.
	if ( i < nCount ) {
		SIRSIMDSSE2::mathBinaryFloat( pOutput + i, pLeft + i, pRight + i, nCount - i, eOp );
	}
}

void SIRSIMDAVX2::mathScalarFloat( float *pOutput, const float *pInput, float s, uint32_t nCount, SIRSIMDScalarOp eOp ) noexcept
{
	const __m256 vS = _mm256_set1_ps( s );
	uint32_t i = 0;
	for ( ; nCount - i >= 8; i += 8 ) {
		const __m256 vIn = _mm256_loadu_ps( pInput + i );
		__m256 vRes;
		switch ( eOp ) {
		case SIRSIMDScalarOp::Multiply:
			vRes = _mm256_mul_ps( vIn, vS );
			break;
		case SIRSIMDScalarOp::Divide:
			vRes = _mm256_div_ps( vIn, vS );
			break;
		default:
			vRes = vIn;
			break;
		}
		_mm256_storeu_ps( pOutput + i, vRes );
	}
	if ( i < nCount ) {
		SIRSIMDSSE2::mathScalarFloat( pOutput + i, pInput + i, s, nCount - i, eOp );
	}
}

void SIRSIMDAVX2::mathUnaryFloat( float *pOutput, const float *pInput, uint32_t nCount, SIRSIMDUnaryOp eOp ) noexcept
{
	const __m256 vZero = _mm256_setzero_ps();
	uint32_t i = 0;
	for ( ; nCount - i >= 8; i += 8 ) {
		const __m256 vIn = _mm256_loadu_ps( pInput + i );
		__m256 vRes;
		switch ( eOp ) {
		case SIRSIMDUnaryOp::Negate:
			vRes = _mm256_sub_ps( vZero, vIn );
			break;
		default:
			vRes = vIn;
			break;
		}
		_mm256_storeu_ps( pOutput + i, vRes );
	}
	if ( i < nCount ) {
		SIRSIMDSSE2::mathUnaryFloat( pOutput + i, pInput + i, nCount - i, eOp );
	}
}

void SIRSIMDAVX2::mathMultiplyFloat( float *pC, const float *pA, const float *pB, uint32_t nRowsA, uint32_t nInner, uint32_t nColsB ) noexcept
{
	// AVX2 genuinely wider matrix multiply: process 8 elements of the inner
	// dimension per iteration using 256-bit vectors.
	for ( uint32_t r = 0; r < nRowsA; ++r ) {
		for ( uint32_t c = 0; c < nColsB; ++c ) {
			float acc = 0.0f;
			uint32_t k = 0;
			for ( ; nInner - k >= 8; k += 8 ) {
				const __m256 vA = _mm256_loadu_ps( pA + r * nInner + k );
				__m256 vAcc = _mm256_set1_ps( acc );
				for ( uint32_t lane = 0; lane < 8; ++lane ) {
					const __m256 vALane = _mm256_set1_ps( pA[r * nInner + k + lane] );
					const __m256 vB = _mm256_set1_ps( pB[( k + lane ) * nColsB + c] );
					vAcc = _mm256_add_ps( vAcc, _mm256_mul_ps( vALane, vB ) );
				}
				alignas( 32 ) float lanes[8];
				_mm256_store_ps( lanes, vAcc );
				acc = lanes[0] + lanes[1] + lanes[2] + lanes[3] + lanes[4] + lanes[5] + lanes[6] + lanes[7];
			}
			for ( ; k < nInner; ++k ) {
				acc += pA[r * nInner + k] * pB[k * nColsB + c];
			}
			pC[r * nColsB + c] = acc;
		}
	}
}

bool SIRSIMDAVX2::mathEqualFloat( const float *pLeft, const float *pRight, uint32_t nCount ) noexcept
{
	uint32_t i = 0;
	for ( ; nCount - i >= 8; i += 8 ) {
		const __m256 vL = _mm256_loadu_ps( pLeft + i );
		const __m256 vR = _mm256_loadu_ps( pRight + i );
		const __m256 vEq = _mm256_cmp_ps( vL, vR, _CMP_EQ_OQ );
		if ( _mm256_movemask_ps( _mm256_castps256_ps128( vEq ) ) != 0xF ||
		     _mm256_movemask_ps( _mm256_castps256_ps128( _mm256_permute2f128_ps( vEq, vEq, 1 ) ) ) != 0xF ) {
			return false;
		}
	}
	if ( i < nCount ) {
		return SIRSIMDSSE2::mathEqualFloat( pLeft + i, pRight + i, nCount - i );
	}
	return true;
}

void SIRSIMDAVX2::mathTransposeFloat( float *pOutput, const float *pInput, uint32_t nRows, uint32_t nCols ) noexcept
{
	for ( uint32_t r = 0; r < nRows; ++r ) {
		for ( uint32_t c = 0; c < nCols; ++c ) {
			pOutput[c * nRows + r] = pInput[r * nCols + c];
		}
	}
}

#endif
