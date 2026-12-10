// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#include <Core/SIMD/Backends/X86/SIRSIMDX86Ops.h>
#include <Core/SIMD/Backends/X86/SIRSIMDSSE2.h>
#include <Core/SIMD/Backends/X86/SIRSIMDContainerOps.h>

#if SIR_SIMD_X86
#include <emmintrin.h>
#include <string.h>
#if defined( _MSC_VER )
#include <intrin.h>
#endif

#include <Core/Algorithms/SIRBitOps.h>

template <bool bIntersection, bool bExclude = false>
static uint64_t countSSE2( const uint64_t *pLeft, const uint64_t *pRight, const uint64_t *pExcluded, uint32_t nWords ) noexcept
{
	__m128i vTotal = _mm_setzero_si128();
	const __m128i vM1 = _mm_set1_epi32( 0x55555555 );
	const __m128i vM2 = _mm_set1_epi32( 0x33333333 );
	const __m128i vM4 = _mm_set1_epi32( 0x0f0f0f0f );
	uint32_t i = 0;
	for ( ; nWords - i >= 2; i += 2 ) {
		__m128i v = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pLeft + i ) );
		if constexpr ( bIntersection ) {
			v = _mm_and_si128( v, _mm_loadu_si128( reinterpret_cast<const __m128i *>( pRight + i ) ) );
		}
		if constexpr ( bExclude ) {
			v = _mm_andnot_si128( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pExcluded + i ) ), v );
		}
		v = _mm_sub_epi64( v, _mm_and_si128( _mm_srli_epi64( v, 1 ), vM1 ) );
		v = _mm_add_epi64( _mm_and_si128( v, vM2 ), _mm_and_si128( _mm_srli_epi64( v, 2 ), vM2 ) );
		v = _mm_and_si128( _mm_add_epi64( v, _mm_srli_epi64( v, 4 ) ), vM4 );
		vTotal = _mm_add_epi64( vTotal, _mm_sad_epu8( v, _mm_setzero_si128() ) );
	}
	uint64_t totals[2];
	_mm_storeu_si128( reinterpret_cast<__m128i *>( totals ), vTotal );
	uint64_t nTotal = totals[0] + totals[1];
	for ( ; i < nWords; ++i ) {
		if constexpr ( bExclude ) {
			nTotal += SIRBitOps::nativeCount( pLeft[i] & pRight[i] & ~pExcluded[i] );
		} else if constexpr ( bIntersection ) {
			nTotal += SIRBitOps::nativeCount( pLeft[i] & pRight[i] );
		} else {
			nTotal += SIRBitOps::nativeCount( pLeft[i] );
		}
	}
	return nTotal;
}

uint64_t SIRSIMDSSE2::countBits( const uint64_t *pData, uint32_t nWords ) noexcept
{
	return countSSE2<false>( pData, nullptr, nullptr, nWords );
}

uint64_t SIRSIMDSSE2::countIntersection( const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords ) noexcept
{
	return countSSE2<true>( pLeft, pRight, nullptr, nWords );
}

bool SIRSIMDSSE2::equals( const void *pLeft, const void *pRight, uint32_t nBytes ) noexcept
{
	return sirSIMDX86Equals( pLeft, pRight, nBytes );
}

bool SIRSIMDSSE2::equalsAsciiInsensitive( const uint8_t *pLeft, const uint8_t *pRight, uint32_t nBytes ) noexcept
{
	return sirSIMDX86EqualsAsciiInsensitive( pLeft, pRight, nBytes );
}

uint32_t SIRSIMDSSE2::findByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	return sirSIMDX86FindByte( pData, nBytes, nNeedle );
}

uint32_t SIRSIMDSSE2::matchMask( const uint8_t *pData, uint32_t nValid, uint8_t nNeedle ) noexcept
{
	return sirSIMDX86MatchMask( pData, nValid, nNeedle );
}

uint32_t SIRSIMDSSE2::findU32( const uint32_t *pData, uint32_t nCount, uint32_t nNeedle ) noexcept
{
	return sirSIMDX86FindU32( pData, nCount, nNeedle );
}

uint32_t SIRSIMDSSE2::asciiPrefix( const uint8_t *pData, uint32_t nBytes ) noexcept
{
	return sirSIMDX86AsciiPrefix( pData, nBytes );
}

uint32_t SIRSIMDSSE2::findLastByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	return sirSIMDX86FindLastByte( pData, nBytes, nNeedle );
}

uint32_t SIRSIMDSSE2::findNotByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	return sirSIMDX86FindNotByte( pData, nBytes, nNeedle );
}

uint32_t SIRSIMDSSE2::findEitherByte( const uint8_t *pData, uint32_t nBytes, uint8_t nFirst, uint8_t nSecond ) noexcept
{
	return sirSIMDX86FindEitherByte( pData, nBytes, nFirst, nSecond );
}

uint32_t SIRSIMDSSE2::eitherMask( const uint8_t *pData, uint32_t nValid, uint8_t nFirst, uint8_t nSecond ) noexcept
{
	return sirSIMDX86EitherMask( pData, nValid, nFirst, nSecond );
}

uint32_t SIRSIMDSSE2::highMask( const uint8_t *pData, uint32_t nValid ) noexcept
{
	return sirSIMDX86HighMask( pData, nValid );
}

uint32_t SIRSIMDSSE2::countEqualU32( const uint32_t *pData, uint32_t nCount, uint32_t nNeedle ) noexcept
{
	return sirSIMDX86CountEqualU32( pData, nCount, nNeedle );
}

uint32_t SIRSIMDSSE2::findNonzeroU64( const uint64_t *pData, uint32_t nWords ) noexcept
{
	return sirSIMDX86FindNonzeroU64( pData, nWords );
}

void SIRSIMDSSE2::bitwiseWords( uint64_t *pOutput, const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords, SIRSIMDBitwiseOp eOp ) noexcept
{
	sirSIMDX86BitwiseWords( pOutput, pLeft, pRight, nWords, eOp );
}

void SIRSIMDSSE2::unpackFixedU8( uint8_t *pOutput, const uint8_t *pPacked, uint32_t nValues, uint8_t nBits ) noexcept
{
	sirSIMDX86UnpackFixedU8( pOutput, pPacked, nValues, nBits );
}

void SIRSIMDSSE2::lowerAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept
{
	sirSIMDX86LowerAscii( pOutput, pInput, nBytes );
}

void SIRSIMDSSE2::upperAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept
{
	sirSIMDX86UpperAscii( pOutput, pInput, nBytes );
}

size_t SIRSIMDSSE2::matchingBytes( const uint8_t *pLeft, const uint8_t *pRight, size_t nCount ) noexcept
{
	return SIRSIMDContainerOps::matchingBytes( pLeft, pRight, nCount );
}

bool SIRSIMDSSE2::containsU32( const uint32_t *pData, uint32_t nCount, uint32_t nKey ) noexcept
{
	return SIRSIMDContainerOps::containsU32( pData, nCount, nKey );
}

uint32_t SIRSIMDSSE2::matchU32Mask( const uint32_t *pData, uint32_t nCount, uint32_t nKey ) noexcept
{
	return SIRSIMDContainerOps::matchU32Mask( pData, nCount, nKey );
}

uint32_t SIRSIMDSSE2::lowerBound32( const SIRSIMDKeyRange& rRange, uint32_t nKey ) noexcept
{
	return SIRSIMDContainerOps::lowerBound32( rRange, nKey );
}

uint32_t SIRSIMDSSE2::findProjected32( const SIRSIMDKeyRange& rRange, uint32_t nKey ) noexcept
{
	return SIRSIMDContainerOps::findProjected32( rRange, nKey );
}

void SIRSIMDSSE2::flipWords( uint64_t *pWords, uint32_t nCount ) noexcept
{
	SIRSIMDContainerOps::flipWords( pWords, nCount );
}

bool SIRSIMDSSE2::anyWordGroup8( const uint64_t *pWords, uint64_t nInvert ) noexcept
{
	return SIRSIMDContainerOps::anyWordGroup8( pWords, nInvert );
}

uint32_t SIRSIMDSSE2::nonzeroMask4( const uint64_t *pWords, uint64_t nInvert ) noexcept
{
	return SIRSIMDContainerOps::nonzeroMask4( pWords, nInvert );
}

SIRSIMDControlMasks SIRSIMDSSE2::compareControl( const uint8_t *pControl, uint32_t nCount, uint8_t nFingerprint ) noexcept
{
	return SIRSIMDContainerOps::compareControl( pControl, nCount, nFingerprint );
}

uint32_t SIRSIMDSSE2::compactControlMask( const uint8_t *pControl, uint32_t iStart, uint32_t nCount, uint8_t nState ) noexcept
{
	return SIRSIMDContainerOps::compactControlMask( pControl, iStart, nCount, nState, false );
}

uint32_t SIRSIMDSSE2::compactLiveMask( const uint8_t *pControl, uint32_t iStart, uint32_t nCount ) noexcept
{
	return SIRSIMDContainerOps::compactControlMask( pControl, iStart, nCount, 0, true );
}

SIRSIMDControlMasks SIRSIMDSSE2::compareCompactControl( const uint8_t *pControl, uint32_t nCount, uint8_t nFingerprint ) noexcept
{
	return SIRSIMDContainerOps::compareCompactControl( pControl, nCount, nFingerprint );
}

void SIRSIMDSSE2::shiftBytes( void *pDestination, const void *pSource, size_t nBytes, bool bRight ) noexcept
{
	if ( bRight ) {
		SIRSIMDContainerOps::shiftBytes<true>( pDestination, pSource, nBytes );
	} else {
		SIRSIMDContainerOps::shiftBytes<false>( pDestination, pSource, nBytes );
	}
}

uint64_t SIRSIMDSSE2::countIntersectionAndNot( const uint64_t *pLeft, const uint64_t *pRight, const uint64_t *pExcluded, uint32_t nWords ) noexcept
{
	return countSSE2<true, true>( pLeft, pRight, pExcluded, nWords );
}

bool SIRSIMDSSE2::containsPacked32( const SIRSIMDPackedRange& rRange, uint32_t nKey ) noexcept
{
	if ( rRange.nCount == 0 ) {
		return false;
	}
	if ( rRange.nBits != 16 || ( rRange.iBit & 7 ) != 0 || nKey > std::numeric_limits<uint16_t>::max() ) {
		return SIRSIMDScalar::containsPacked32( rRange, nKey );
	}
	const uint8_t *pData = reinterpret_cast<const uint8_t *>( rRange.pWords ) + ( rRange.iBit >> 3 );
	const __m128i vKey = _mm_set1_epi16( static_cast<short>( nKey ) );
	uint32_t i = 0;
	for ( ; rRange.nCount - i >= 8; i += 8 ) {
		const __m128i vData = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData + size_t( i ) * 2 ) );
		if ( _mm_movemask_epi8( _mm_cmpeq_epi16( vData, vKey ) ) != 0 ) {
			return true;
		}
	}
	for ( ; i < rRange.nCount; ++i ) {
		if ( sirSIMDReadPacked32( rRange.pWords, rRange.iBit + uint64_t( i ) * 16, 16 ) == nKey ) {
			return true;
		}
	}
	return false;
}

#endif
