// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIR_SIMD_INLINE_H__
#define __SIR_SIMD_INLINE_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Platform/SIRCompiler.h>
#include <Core/Algorithms/SIRBitOps.h>
#if defined( __x86_64__ ) || defined( _M_X64 )
#include <Core/SIMD/Backends/X86/SIRSIMDX86Inline.h>
#elif defined( __aarch64__ ) || defined( _M_ARM64 )
#include <Core/SIMD/Backends/ARM/SIRSIMDNEONInline.h>
#endif
// These paths use only instructions guaranteed by the baseline architecture.
// Do not condition public inline definitions on per-translation-unit ISA flags.
class SIRSIMDInline final
{
public:
#if defined( __x86_64__ ) || defined( _M_X64 ) || defined( __aarch64__ ) || defined( _M_ARM64 )
	static constexpr bool HAS_NATIVE_128 = true;
#else
	static constexpr bool HAS_NATIVE_128 = false;
#endif
	static SIR_FORCEINLINE bool equals( const char *pLeft, const char *pRight, uint32_t nBytes ) noexcept
	{
		if ( nBytes == 0 || pLeft == pRight ) { return true; }
		if ( nBytes >= 8 && nBytes <= 16 ) {
			uint64_t nA, nB, nC, nD;
			memcpy( &nA, pLeft, 8 );
			memcpy( &nB, pRight, 8 );
			memcpy( &nC, pLeft + nBytes - 8, 8 );
			memcpy( &nD, pRight + nBytes - 8, 8 );
			return ( ( nA ^ nB ) | ( nC ^ nD ) ) == 0;
		}
#if defined( __x86_64__ ) || defined( _M_X64 )
		if ( nBytes > 16 && nBytes <= 32 ) {
			const __m128i vHead = _mm_xor_si128( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pLeft ) ), _mm_loadu_si128( reinterpret_cast<const __m128i *>( pRight ) ) );
			const __m128i vTail = _mm_xor_si128( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pLeft + nBytes - 16 ) ), _mm_loadu_si128( reinterpret_cast<const __m128i *>( pRight + nBytes - 16 ) ) );
			return _mm_movemask_epi8( _mm_cmpeq_epi8( _mm_or_si128( vHead, vTail ), _mm_setzero_si128() ) ) == 0xffff;
		}
#endif
#if defined( __x86_64__ ) || defined( _M_X64 )
		if ( nBytes > 32 && nBytes <= 64 ) {
			const __m128i vA = _mm_xor_si128( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pLeft ) ), _mm_loadu_si128( reinterpret_cast<const __m128i *>( pRight ) ) );
			const __m128i vB = _mm_xor_si128( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pLeft + 16 ) ), _mm_loadu_si128( reinterpret_cast<const __m128i *>( pRight + 16 ) ) );
			const __m128i vC = _mm_xor_si128( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pLeft + nBytes - 32 ) ), _mm_loadu_si128( reinterpret_cast<const __m128i *>( pRight + nBytes - 32 ) ) );
			const __m128i vD = _mm_xor_si128( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pLeft + nBytes - 16 ) ), _mm_loadu_si128( reinterpret_cast<const __m128i *>( pRight + nBytes - 16 ) ) );
			const __m128i vDiff = _mm_or_si128( _mm_or_si128( vA, vB ), _mm_or_si128( vC, vD ) );
			return _mm_movemask_epi8( _mm_cmpeq_epi8( vDiff, _mm_setzero_si128() ) ) == 0xffff;
		}
#endif
#if defined( __aarch64__ ) || defined( _M_ARM64 )
		if ( nBytes > 16 && nBytes <= 32 ) {
			const uint8_t *pA = reinterpret_cast<const uint8_t *>( pLeft );
			const uint8_t *pB = reinterpret_cast<const uint8_t *>( pRight );
			const uint8x16_t vA = veorq_u8( vld1q_u8( pA ), vld1q_u8( pB ) );
			const uint8x16_t vB = veorq_u8( vld1q_u8( pA + nBytes - 16 ), vld1q_u8( pB + nBytes - 16 ) );
			return vmaxvq_u8( vorrq_u8( vA, vB ) ) == 0;
		}
		if ( nBytes > 32 && nBytes <= 64 ) {
			const uint8_t *pA = reinterpret_cast<const uint8_t *>( pLeft );
			const uint8_t *pB = reinterpret_cast<const uint8_t *>( pRight );
			const uint8x16_t vA = veorq_u8( vld1q_u8( pA ), vld1q_u8( pB ) );
			const uint8x16_t vB = veorq_u8( vld1q_u8( pA + 16 ), vld1q_u8( pB + 16 ) );
			const uint8x16_t vC = veorq_u8( vld1q_u8( pA + nBytes - 32 ), vld1q_u8( pB + nBytes - 32 ) );
			const uint8x16_t vD = veorq_u8( vld1q_u8( pA + nBytes - 16 ), vld1q_u8( pB + nBytes - 16 ) );
			return vmaxvq_u8( vorrq_u8( vorrq_u8( vA, vB ), vorrq_u8( vC, vD ) ) ) == 0;
		}
#endif
		return memcmp( pLeft, pRight, nBytes ) == 0;
	}
	static SIR_FORCEINLINE uint32_t findLastByte( const char *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
	{
#if defined( _WIN32 ) || ( defined( __BYTE_ORDER__ ) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ )
		if ( nBytes >= 8 && nBytes < 16 ) {
			uint64_t nWord;
			const uint64_t nTarget = nNeedle * UINT64_C( 0x0101010101010101 );
			memcpy( &nWord, pData + nBytes - 8, 8 );
			nWord ^= nTarget;
			uint64_t nMask = ~( ( ( nWord & UINT64_C( 0x7f7f7f7f7f7f7f7f ) ) + UINT64_C( 0x7f7f7f7f7f7f7f7f ) ) | nWord ) & UINT64_C( 0x8080808080808080 );
			if ( nMask != 0 ) { return nBytes - 8 + SIRBitOps::lastBit( nMask ) / 8; }
			memcpy( &nWord, pData, 8 );
			nWord ^= nTarget;
			nMask = ~( ( ( nWord & UINT64_C( 0x7f7f7f7f7f7f7f7f ) ) + UINT64_C( 0x7f7f7f7f7f7f7f7f ) ) | nWord ) & UINT64_C( 0x8080808080808080 );
			return nMask == 0 ? UINT32_MAX : SIRBitOps::lastBit( nMask ) / 8;
		}
#endif
#if defined( __x86_64__ ) || defined( _M_X64 )
		if ( nBytes >= 16 && nBytes <= 64 ) {
			const __m128i vNeedle = _mm_set1_epi8( static_cast<char>( nNeedle ) );
			uint32_t iEnd = nBytes;
			for ( ; iEnd >= 16; iEnd -= 16 ) {
				const __m128i vBytes = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData + iEnd - 16 ) );
				const uint32_t nMask = static_cast<uint32_t>( _mm_movemask_epi8( _mm_cmpeq_epi8( vBytes, vNeedle ) ) );
				if ( nMask != 0 ) {
					return iEnd - 16 + SIRBitOps::lastBit32( nMask );
				}
			}
			if ( iEnd != 0 ) {
				const __m128i vBytes = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData ) );
				const uint32_t nMask = static_cast<uint32_t>( _mm_movemask_epi8( _mm_cmpeq_epi8( vBytes, vNeedle ) ) );
				if ( nMask != 0 ) {
					return SIRBitOps::lastBit32( nMask );
				}
			}
			return UINT32_MAX;
		}
#endif
#if defined( __aarch64__ ) || defined( _M_ARM64 )
		if ( nBytes >= 16 ) {
			const uint8x16_t vNeedle = vdupq_n_u8( nNeedle );
			uint32_t i = nBytes;
			while ( i >= 16 ) {
				i -= 16;
				if ( vmaxvq_u8( vceqq_u8( vld1q_u8( reinterpret_cast<const uint8_t *>( pData + i ) ), vNeedle ) ) != 0 ) {
					for ( uint32_t j = 16; j != 0; --j ) { if ( static_cast<uint8_t>( pData[i + j - 1] ) == nNeedle ) { return i + j - 1; } }
				}
			}
			nBytes = i;
		}
#endif
		for ( uint32_t i = nBytes; i != 0; --i ) {
			if ( static_cast<uint8_t>( pData[i - 1] ) == nNeedle ) { return i - 1; }
		}
		return UINT32_MAX;
	}
	static constexpr uint8_t foldAsciiByte( uint8_t nByte ) noexcept
	{
		return nByte >= 'A' && nByte <= 'Z' ? static_cast<uint8_t>( nByte | 32 ) : nByte;
	}
	static SIR_FORCEINLINE bool equalsAsciiInsensitive( const char *pLeft, const char *pRight, uint32_t nBytes ) noexcept
	{
		uint32_t i = 0;
		if ( nBytes >= 8 ) {
			uint64_t nLeft, nRight;
			memcpy( &nLeft, pLeft, 8 );
			memcpy( &nRight, pRight, 8 );
			const uint64_t nHigh = UINT64_C( 0x8080808080808080 );
			const uint64_t nMask = UINT64_C( 0x7f7f7f7f7f7f7f7f );
			const uint64_t nL = nLeft & nMask;
			const uint64_t nR = nRight & nMask;
			const uint64_t nUpperL = ( ( nL + UINT64_C( 0x3f3f3f3f3f3f3f3f ) ) & ~( nL + UINT64_C( 0x2525252525252525 ) ) & ~nLeft & nHigh ) >> 2;
			const uint64_t nUpperR = ( ( nR + UINT64_C( 0x3f3f3f3f3f3f3f3f ) ) & ~( nR + UINT64_C( 0x2525252525252525 ) ) & ~nRight & nHigh ) >> 2;
			if ( ( nLeft | nUpperL ) != ( nRight | nUpperR ) ) { return false; }
			i = 8;
		}
		for ( ; i < nBytes; ++i ) {
			if ( foldAsciiByte( static_cast<uint8_t>( pLeft[i] ) ) != foldAsciiByte( static_cast<uint8_t>( pRight[i] ) ) ) {
				return false;
			}
		}
		return true;
	}
	static SIR_FORCEINLINE uint32_t findNeedle( const char *pText, const char *pNeedle, uint32_t nNeedle, uint32_t nCandidates, bool bReverse ) noexcept
	{
		if ( nCandidates == 0 ) { return UINT32_MAX; }
		const uint32_t iTail = nNeedle - 1;
		if ( bReverse ) {
			while ( nCandidates != 0 ) {
				const uint32_t i = --nCandidates;
				if ( pText[i] == pNeedle[0] && pText[static_cast<size_t>( i ) + iTail] == pNeedle[iTail] && equals( pText + i, pNeedle, nNeedle ) ) { return i; }
			}
			return UINT32_MAX;
		}
		uint32_t iStart = 0;
		while ( iStart < nCandidates ) {
			const char *pMatch = static_cast<const char *>( memchr( pText + iStart + iTail, static_cast<unsigned char>( pNeedle[iTail] ), nCandidates - iStart ) );
			if ( pMatch == nullptr ) { return UINT32_MAX; }
			iStart = static_cast<uint32_t>( pMatch - ( pText + iTail ) );
			if ( pText[iStart] == pNeedle[0] && equals( pText + iStart, pNeedle, nNeedle ) ) { return iStart; }
			++iStart;
		}
		return UINT32_MAX;
	}
	
	static SIR_FORCEINLINE uint32_t findShortNeedle( const char *pText, const char *pNeedle, uint32_t nNeedle, uint32_t nCandidates ) noexcept
	{
		uint32_t i = 0;
#if defined( __x86_64__ ) || defined( _M_X64 )
		const uint32_t iTail = nNeedle - 1;
		const uint32_t iMiddle = nNeedle / 2;
		const __m128i vFirst = _mm_set1_epi8( pNeedle[0] );
		const __m128i vMiddle = _mm_set1_epi8( pNeedle[iMiddle] );
		const __m128i vLast = _mm_set1_epi8( pNeedle[iTail] );
		for ( ; nCandidates - i >= 16; i += 16 ) {
			const __m128i vA = _mm_cmpeq_epi8( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pText + i ) ), vFirst );
			const __m128i vB = _mm_cmpeq_epi8( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pText + i + iMiddle ) ), vMiddle );
			const __m128i vC = _mm_cmpeq_epi8( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pText + i + iTail ) ), vLast );
			uint32_t nMask = static_cast<uint32_t>( _mm_movemask_epi8( _mm_and_si128( _mm_and_si128( vA, vB ), vC ) ) );
			while ( nMask != 0 ) {
				const uint32_t iCandidate = i + SIRBitOps::firstBit32( nMask );
				if ( equals( pText + iCandidate, pNeedle, nNeedle ) ) { return iCandidate; }
				nMask &= nMask - 1;
			}
		}
#elif defined( __aarch64__ ) || defined( _M_ARM64 )
		const uint32_t iTail = nNeedle - 1;
		const uint32_t iMiddle = nNeedle / 2;
		const uint8x16_t vFirst = vdupq_n_u8( static_cast<uint8_t>( pNeedle[0] ) );
		const uint8x16_t vMiddle = vdupq_n_u8( static_cast<uint8_t>( pNeedle[iMiddle] ) );
		const uint8x16_t vLast = vdupq_n_u8( static_cast<uint8_t>( pNeedle[iTail] ) );
		for ( ; nCandidates - i >= 16; i += 16 ) {
			const uint8x16_t vA = vceqq_u8( vld1q_u8( reinterpret_cast<const uint8_t *>( pText + i ) ), vFirst );
			const uint8x16_t vB = vceqq_u8( vld1q_u8( reinterpret_cast<const uint8_t *>( pText + i + iMiddle ) ), vMiddle );
			const uint8x16_t vC = vceqq_u8( vld1q_u8( reinterpret_cast<const uint8_t *>( pText + i + iTail ) ), vLast );
			const uint8x16_t vMatches = vandq_u8( vandq_u8( vA, vB ), vC );
			if ( vmaxvq_u8( vMatches ) != 0 ) {
				uint8_t szMatches[16];
				vst1q_u8( szMatches, vMatches );
				for ( uint32_t j = 0; j < 16; ++j ) {
					if ( szMatches[j] != 0 && memcmp( pText + i + j, pNeedle, nNeedle ) == 0 ) { return i + j; }
				}
			}
		}
#endif
		if ( i == nCandidates ) { return UINT32_MAX; }
		const uint32_t iFound = findNeedle( pText + i, pNeedle, nNeedle, nCandidates - i, false );
		return iFound == UINT32_MAX ? UINT32_MAX : i + iFound;
	}

	static SIR_FORCEINLINE void writeDecimal8Scalar( uint32_t nValue, char *pOutput ) noexcept
	{
		for ( uint32_t i = 8; i != 0; --i ) {
			const uint32_t nQuotient = nValue / 10;
			pOutput[i - 1] = static_cast<char>( '0' + nValue - nQuotient * 10 );
			nValue = nQuotient;
		}
	}
	
	static constexpr uint64_t packCodes( uint64_t nCodes ) noexcept
	{
		nCodes = ( nCodes & UINT64_C( 0x003f003f003f003f ) ) | ( ( nCodes >> 2 ) & UINT64_C( 0x0fc00fc00fc00fc0 ) );
		nCodes = ( nCodes & UINT64_C( 0x00000fff00000fff ) ) | ( ( nCodes >> 4 ) & UINT64_C( 0x00fff00000fff000 ) );
		return ( nCodes & UINT64_C( 0x0000000000ffffff ) ) | ( ( nCodes >> 8 ) & UINT64_C( 0x0000ffffff000000 ) );
	}
	
	static constexpr uint64_t unpackCodes( uint64_t nPacked ) noexcept
	{
		nPacked = ( nPacked & UINT64_C( 0x0000000000ffffff ) ) | ( ( nPacked & UINT64_C( 0x0000ffffff000000 ) ) << 8 );
		nPacked = ( nPacked & UINT64_C( 0x00000fff00000fff ) ) | ( ( nPacked & UINT64_C( 0x00fff00000fff000 ) ) << 4 );
		return ( nPacked & UINT64_C( 0x003f003f003f003f ) ) | ( ( nPacked & UINT64_C( 0x0fc00fc00fc00fc0 ) ) << 2 );
	}
	static SIR_FORCEINLINE bool isValidUtf8Scalar( const char *pText, size_t nBytes ) noexcept
	{
		if ( pText == nullptr ) { return nBytes == 0; }
		size_t i = 0;
		while ( i < nBytes ) {
			const uint8_t nLead = static_cast<uint8_t>( pText[i] );
			if ( nLead < 128 ) {
				uint64_t nWord;
				if ( nBytes - i >= 8 ) {
					memcpy( &nWord, pText + i, 8 );
					if ( ( nWord & UINT64_C( 0x8080808080808080 ) ) == 0 ) { i += 8; continue; }
				}
				++i;
				continue;
			}
			uint32_t nMore;
			if ( nLead >= 0xc2 && nLead <= 0xdf ) { nMore = 1; }
			else if ( nLead >= 0xe0 && nLead <= 0xef ) { nMore = 2; }
			else if ( nLead >= 0xf0 && nLead <= 0xf4 ) { nMore = 3; }
			else { return false; }
			if ( nMore >= nBytes - i ) { return false; }
			const uint8_t nNext = static_cast<uint8_t>( pText[i + 1] );
			if ( nLead == 0xe0 && nNext < 0xa0 ) { return false; }
			if ( nLead == 0xed && nNext >= 0xa0 ) { return false; }
			if ( nLead == 0xf0 && nNext < 0x90 ) { return false; }
			if ( nLead == 0xf4 && nNext >= 0x90 ) { return false; }
			for ( uint32_t j = 1; j <= nMore; ++j ) {
				if ( ( static_cast<uint8_t>( pText[i + j] ) & 0xc0u ) != 0x80u ) { return false; }
			}
			i += nMore + 1;
		}
		return true;
	}
	static SIR_FORCEINLINE void writeDecimal8( uint32_t nValue, char *pOutput ) noexcept
	{
#if defined( __x86_64__ ) || defined( _M_X64 )
		SIRSIMDX86Inline::writeDecimal8( nValue, pOutput );
#elif defined( __aarch64__ ) || defined( _M_ARM64 )
		SIRSIMDNEONInline::writeDecimal8( nValue, pOutput );
#else
		writeDecimal8Scalar( nValue, pOutput );
#endif
	}
};
#endif
