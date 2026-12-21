/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_SIMDCONTAINEROPS_H__
#define __SIR_SIMDCONTAINEROPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/SIRCompiler.h>
#include <Core/Base/SIRBitOps.h>
#include <Core/SIMD/SIRSIMDTypes.h>
#include <Core/SIMD/Backends/SIRSIMDBackends.h>
#if SIR_SIMD_X86
#include <immintrin.h>

// Private to ISA-specific translation units. Internal linkage prevents ODR
// collisions between different compiler target options.
namespace
{
class SIRSIMDContainerOps final
{
public:
	static void flipWords( uint64_t *pWords, uint32_t nCount ) noexcept
	{
		uint32_t i = 0;
#if defined( __AVX2__ )
		const __m256i vOnes = _mm256_set1_epi32( -1 );
		for ( ; nCount - i >= 4; i += 4 ) {
			const __m256i vData = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pWords + i ) );
			_mm256_storeu_si256( reinterpret_cast<__m256i *>( pWords + i ), _mm256_xor_si256( vData, vOnes ) );
		}
#elif defined( __SSE2__ ) || defined( _M_X64 )
		const __m128i vOnes = _mm_set1_epi32( -1 );
		for ( ; nCount - i >= 2; i += 2 ) {
			const __m128i vData = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pWords + i ) );
			_mm_storeu_si128( reinterpret_cast<__m128i *>( pWords + i ), _mm_xor_si128( vData, vOnes ) );
		}
#endif
		for ( ; i < nCount; ++i ) {
			pWords[i] = ~pWords[i];
		}
	}

	static bool anyWordGroup8( const uint64_t *pWords, uint64_t nInvert ) noexcept
	{
#if defined( __AVX2__ )
		const __m256i vInvert = _mm256_set1_epi64x( static_cast<int64_t>( nInvert ) );
		const __m256i vFirst = _mm256_xor_si256( _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pWords ) ), vInvert );
		const __m256i vSecond = _mm256_xor_si256( _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pWords + 4 ) ), vInvert );
		const __m256i vCombined = _mm256_or_si256( vFirst, vSecond );
		return !_mm256_testz_si256( vCombined, vCombined );
#elif defined( __SSE2__ ) || defined( _M_X64 )
		const __m128i vInvert = _mm_set_epi32(
			static_cast<int32_t>( nInvert >> 32 ), static_cast<int32_t>( nInvert ), static_cast<int32_t>( nInvert >> 32 ), static_cast<int32_t>( nInvert ) );
		const __m128i vFirst = _mm_xor_si128( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pWords ) ), vInvert );
		const __m128i vSecond = _mm_xor_si128( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pWords + 2 ) ), vInvert );
		const __m128i vThird = _mm_xor_si128( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pWords + 4 ) ), vInvert );
		const __m128i vFourth = _mm_xor_si128( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pWords + 6 ) ), vInvert );
		const __m128i vCombined = _mm_or_si128( _mm_or_si128( vFirst, vSecond ), _mm_or_si128( vThird, vFourth ) );
		return _mm_movemask_epi8( _mm_cmpeq_epi8( vCombined, _mm_setzero_si128() ) ) != 65535;
#else
		for ( uint32_t i = 0; i < 8; ++i ) {
			if ( ( pWords[i] ^ nInvert ) != 0 ) {
				return true;
			}
		}
		return false;
#endif
	}

	static inline uint32_t maskedEqual4( const uint64_t *pWords, uint64_t nMask, uint64_t nKey ) noexcept
	{
#if defined( __AVX512VL__ ) && defined( __AVX512F__ )
		const __m256i vWords = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pWords ) );
		return uint32_t( _mm256_cmpeq_epi64_mask( _mm256_and_si256( vWords, _mm256_set1_epi64x( int64_t( nMask ) ) ), _mm256_set1_epi64x( int64_t( nKey ) ) ) );
#elif defined( __AVX2__ )
		const __m256i vWords = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pWords ) );
		const __m256i vMasked = _mm256_and_si256( vWords, _mm256_set1_epi64x( static_cast<int64_t>( nMask ) ) );
		return static_cast<uint32_t>(
			_mm256_movemask_pd( _mm256_castsi256_pd( _mm256_cmpeq_epi64( vMasked, _mm256_set1_epi64x( static_cast<int64_t>( nKey ) ) ) ) ) );
#else
		return uint32_t( ( pWords[0] & nMask ) == nKey ) | ( uint32_t( ( pWords[1] & nMask ) == nKey ) << 1 ) |
			   ( uint32_t( ( pWords[2] & nMask ) == nKey ) << 2 ) | ( uint32_t( ( pWords[3] & nMask ) == nKey ) << 3 );
#endif
	}

	static inline uint64_t selectPacked2( const uint64_t *pWords, uint64_t nMask, uint64_t nKey ) noexcept
	{
#if defined( __SSE4_1__ ) && ( defined( __x86_64__ ) || defined( _M_X64 ) )
		const __m128i vWords = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pWords ) );
		const __m128i vMatches = _mm_cmpeq_epi64( _mm_and_si128( vWords, _mm_set1_epi64x( int64_t( nMask ) ) ), _mm_set1_epi64x( int64_t( nKey ) ) );
		const __m128i vSelected = _mm_and_si128( vWords, vMatches );
		return uint64_t( _mm_cvtsi128_si64( _mm_or_si128( vSelected, _mm_srli_si128( vSelected, 8 ) ) ) );
#else
		const uint64_t nFirst = pWords[0];
		const uint64_t nSecond = pWords[1];
		return ( nFirst & ( uint64_t( 0 ) - uint64_t( ( nFirst & nMask ) == nKey ) ) ) |
			   ( nSecond & ( uint64_t( 0 ) - uint64_t( ( nSecond & nMask ) == nKey ) ) );
#endif
	}

	static inline uint64_t selectPacked4( const uint64_t *pWords, uint64_t nMask, uint64_t nKey, bool& rTerminal ) noexcept
	{
#if defined( __AVX512VL__ ) && defined( __AVX512F__ ) && ( defined( __x86_64__ ) || defined( _M_X64 ) )
		const __m256i vWords = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pWords ) );
		const __mmask8 nMatch =
			_mm256_cmpeq_epi64_mask( _mm256_and_si256( vWords, _mm256_set1_epi64x( int64_t( nMask ) ) ), _mm256_set1_epi64x( int64_t( nKey ) ) );
		const __mmask8 nEmpty = _mm256_cmpeq_epi64_mask( vWords, _mm256_setzero_si256() );
		rTerminal = ( nMatch | nEmpty ) != 0;
		return uint64_t( _mm_cvtsi128_si64( _mm256_castsi256_si128( _mm256_maskz_compress_epi64( nMatch, vWords ) ) ) );
#elif defined( __AVX2__ ) && ( defined( __x86_64__ ) || defined( _M_X64 ) )
		const __m256i vWords = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pWords ) );
		const __m256i vMatch = _mm256_cmpeq_epi64( _mm256_and_si256( vWords, _mm256_set1_epi64x( int64_t( nMask ) ) ), _mm256_set1_epi64x( int64_t( nKey ) ) );
		const __m256i vEmpty = _mm256_cmpeq_epi64( vWords, _mm256_setzero_si256() );
		rTerminal = _mm256_movemask_pd( _mm256_castsi256_pd( _mm256_or_si256( vMatch, vEmpty ) ) ) != 0;
		const __m256i vSelected = _mm256_and_si256( vWords, vMatch );
		const __m128i vPair = _mm_or_si128( _mm256_castsi256_si128( vSelected ), _mm256_extracti128_si256( vSelected, 1 ) );
		return uint64_t( _mm_cvtsi128_si64( _mm_or_si128( vPair, _mm_srli_si128( vPair, 8 ) ) ) );
#else
		uint64_t nSelected = 0;
		rTerminal = false;
		for ( uint32_t i = 0; i < 4; ++i ) {
			const bool bMatch = ( pWords[i] & nMask ) == nKey;
			rTerminal |= bMatch | ( pWords[i] == 0 );
			nSelected |= pWords[i] & ( uint64_t( 0 ) - uint64_t( bMatch ) );
		}
		return nSelected;
#endif
	}

	static inline uint32_t maskedEqual8( const uint64_t *pWords, uint64_t nMask, uint64_t nKey ) noexcept
	{
#if defined( __AVX512F__ )
		const __m512i vWords = _mm512_loadu_si512( pWords );
		return uint32_t( _mm512_cmpeq_epi64_mask( _mm512_and_si512( vWords, _mm512_set1_epi64( int64_t( nMask ) ) ), _mm512_set1_epi64( int64_t( nKey ) ) ) );
#else
		return maskedEqual4( pWords, nMask, nKey ) | ( maskedEqual4( pWords + 4, nMask, nKey ) << 4 );
#endif
	}

	static inline uint64_t selectPacked8( const uint64_t *pWords, uint64_t nMask, uint64_t nKey, bool& rTerminal ) noexcept
	{
#if defined( __AVX512F__ ) && ( defined( __x86_64__ ) || defined( _M_X64 ) )
		const __m512i vWords = _mm512_loadu_si512( pWords );
		const __mmask8 nMatch =
			_mm512_cmpeq_epi64_mask( _mm512_and_si512( vWords, _mm512_set1_epi64( int64_t( nMask ) ) ), _mm512_set1_epi64( int64_t( nKey ) ) );
		const __mmask8 nEmpty = _mm512_cmpeq_epi64_mask( vWords, _mm512_setzero_si512() );
		rTerminal = ( nMatch | nEmpty ) != 0;
		return uint64_t( _mm_cvtsi128_si64( _mm512_castsi512_si128( _mm512_maskz_compress_epi64( nMatch, vWords ) ) ) );
#else
		bool bFirst, bSecond;
		const uint64_t nFirst = selectPacked4( pWords, nMask, nKey, bFirst );
		const uint64_t nSecond = selectPacked4( pWords + 4, nMask, nKey, bSecond );
		rTerminal = bFirst | bSecond;
		return nFirst | nSecond;
#endif
	}

	static inline uint32_t signMask4( const uint64_t *pWords ) noexcept
	{
#if defined( __AVX512VL__ ) && defined( __AVX512F__ )
		return uint32_t( _mm256_cmp_epi64_mask( _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pWords ) ), _mm256_setzero_si256(), _MM_CMPINT_LT ) );
#elif defined( __AVX2__ )
		return static_cast<uint32_t>( _mm256_movemask_pd( _mm256_castsi256_pd( _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pWords ) ) ) ) );
#else
		return uint32_t( pWords[0] >> 63 ) | ( uint32_t( pWords[1] >> 63 ) << 1 ) | ( uint32_t( pWords[2] >> 63 ) << 2 ) | ( uint32_t( pWords[3] >> 63 ) << 3 );
#endif
	}

	static inline uint32_t signMask8( const uint64_t *pWords ) noexcept
	{
#if defined( __AVX512F__ )
		return uint32_t( _mm512_cmp_epi64_mask( _mm512_loadu_si512( pWords ), _mm512_setzero_si512(), _MM_CMPINT_LT ) );
#else
		return signMask4( pWords ) | ( signMask4( pWords + 4 ) << 4 );
#endif
	}

	static uint32_t nonzeroMask4( const uint64_t *pWords, uint64_t nInvert ) noexcept
	{
#if defined( __AVX2__ )
		const __m256i vData =
			_mm256_xor_si256( _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pWords ) ), _mm256_set1_epi64x( static_cast<int64_t>( nInvert ) ) );
		return 15u & ~static_cast<uint32_t>( _mm256_movemask_pd( _mm256_castsi256_pd( _mm256_cmpeq_epi64( vData, _mm256_setzero_si256() ) ) ) );
#elif defined( __SSE2__ ) || defined( _M_X64 )
		const __m128i vInvert = _mm_set_epi32(
			static_cast<int32_t>( nInvert >> 32 ), static_cast<int32_t>( nInvert ), static_cast<int32_t>( nInvert >> 32 ), static_cast<int32_t>( nInvert ) );
		const __m128i vFirst = _mm_xor_si128( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pWords ) ), vInvert );
		const __m128i vLast = _mm_xor_si128( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pWords + 2 ) ), vInvert );
		const __m128i vZero = _mm_setzero_si128();
		const __m128i vPacked = _mm_packs_epi32( _mm_cmpeq_epi32( vFirst, vZero ), _mm_cmpeq_epi32( vLast, vZero ) );
		const __m128i vEmpty = _mm_cmpeq_epi32( vPacked, _mm_set1_epi32( -1 ) );
		return 15u & ~static_cast<uint32_t>( _mm_movemask_ps( _mm_castsi128_ps( vEmpty ) ) );
#else
		return uint32_t( ( pWords[0] ^ nInvert ) != 0 ) | ( uint32_t( ( pWords[1] ^ nInvert ) != 0 ) << 1 ) |
			   ( uint32_t( ( pWords[2] ^ nInvert ) != 0 ) << 2 ) | ( uint32_t( ( pWords[3] ^ nInvert ) != 0 ) << 3 );
#endif
	}

	static size_t matchingBytes( const uint8_t *pLeft, const uint8_t *pRight, size_t nCount ) noexcept
	{
		size_t iOffset = 0;
#if defined( __AVX2__ )
		for ( ; nCount - iOffset >= 32; iOffset += 32 ) {
			const __m256i vLeft = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pLeft + iOffset ) );
			const __m256i vRight = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pRight + iOffset ) );
			const uint32_t nMismatch = ~static_cast<uint32_t>( _mm256_movemask_epi8( _mm256_cmpeq_epi8( vLeft, vRight ) ) );
			if ( nMismatch != 0 ) {
				return iOffset + SIRBitOps::firstBit( nMismatch );
			}
		}
#elif defined( __SSE2__ ) || defined( _M_X64 )
		for ( ; nCount - iOffset >= 16; iOffset += 16 ) {
			const __m128i vLeft = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pLeft + iOffset ) );
			const __m128i vRight = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pRight + iOffset ) );
			const uint32_t nMismatch = static_cast<uint32_t>( _mm_movemask_epi8( _mm_cmpeq_epi8( vLeft, vRight ) ) ) ^ 0xffffu;
			if ( nMismatch != 0 ) {
				return iOffset + SIRBitOps::firstBit( nMismatch );
			}
		}
#endif
#if defined( _WIN32 ) || ( defined( __BYTE_ORDER__ ) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ )
		for ( ; nCount - iOffset >= 8; iOffset += 8 ) {
			uint64_t nLeft, nRight;
			memcpy( &nLeft, pLeft + iOffset, 8 );
			memcpy( &nRight, pRight + iOffset, 8 );
			const uint64_t nDifference = nLeft ^ nRight;
			if ( nDifference != 0 ) {
				return iOffset + SIRBitOps::firstBit( nDifference ) / 8;
			}
		}
#endif
		while ( iOffset < nCount && pLeft[iOffset] == pRight[iOffset] ) {
			++iOffset;
		}
		return iOffset;
	}

	template <bool RIGHT>
	static SIR_FORCEINLINE void shiftBytes( void *pDestination, const void *pSource, size_t nBytes ) noexcept
	{
#if defined( __AVX2__ )
		unsigned char *pDst = static_cast<unsigned char *>( pDestination );
		const unsigned char *pSrc = static_cast<const unsigned char *>( pSource );
		if ( nBytes >= 32 && nBytes <= 4096 ) {
			if ( RIGHT ? reinterpret_cast<uintptr_t>( pDst ) >= reinterpret_cast<uintptr_t>( pSrc )
					   : reinterpret_cast<uintptr_t>( pDst ) <= reinterpret_cast<uintptr_t>( pSrc ) ) {
				const size_t iTail = RIGHT ? 0 : nBytes - 32;
				const __m256i vTail = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pSrc + iTail ) );
				size_t nRemaining = nBytes;
				while ( nRemaining >= 128 ) {
					const size_t iOffset = RIGHT ? nRemaining - 128 : nBytes - nRemaining;
					const __m256i v0 = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pSrc + iOffset ) );
					const __m256i v1 = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pSrc + iOffset + 32 ) );
					const __m256i v2 = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pSrc + iOffset + 64 ) );
					const __m256i v3 = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pSrc + iOffset + 96 ) );
					_mm256_storeu_si256( reinterpret_cast<__m256i *>( pDst + iOffset ), v0 );
					_mm256_storeu_si256( reinterpret_cast<__m256i *>( pDst + iOffset + 32 ), v1 );
					_mm256_storeu_si256( reinterpret_cast<__m256i *>( pDst + iOffset + 64 ), v2 );
					_mm256_storeu_si256( reinterpret_cast<__m256i *>( pDst + iOffset + 96 ), v3 );
					nRemaining -= 128;
				}
				while ( nRemaining >= 32 ) {
					const size_t iOffset = RIGHT ? nRemaining - 32 : nBytes - nRemaining;
					_mm256_storeu_si256(
						reinterpret_cast<__m256i *>( pDst + iOffset ), _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pSrc + iOffset ) ) );
					nRemaining -= 32;
				}
				if ( nRemaining != 0 ) {
					_mm256_storeu_si256( reinterpret_cast<__m256i *>( pDst + iTail ), vTail );
				}
				return;
			}
		}
#elif defined( __SSE2__ )
		if ( nBytes >= 16 && nBytes <= 64 ) {
			unsigned char *pDst = static_cast<unsigned char *>( pDestination );
			const unsigned char *pSrc = static_cast<const unsigned char *>( pSource );
			const __m128i vFirst = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pSrc ) );
			const __m128i vLast = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pSrc + nBytes - 16 ) );
			if ( nBytes > 32 ) {
				const __m128i vSecond = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pSrc + 16 ) );
				const __m128i vThird = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pSrc + nBytes - 32 ) );
				_mm_storeu_si128( reinterpret_cast<__m128i *>( pDst + 16 ), vSecond );
				_mm_storeu_si128( reinterpret_cast<__m128i *>( pDst + nBytes - 32 ), vThird );
			}
			_mm_storeu_si128( reinterpret_cast<__m128i *>( pDst ), vFirst );
			_mm_storeu_si128( reinterpret_cast<__m128i *>( pDst + nBytes - 16 ), vLast );
			return;
		}
#endif
		if ( nBytes != 0 ) {
			memmove( pDestination, pSource, nBytes );
		}
	}

	template <typename T>
	static void compactEight( T *pOutput, const T *pInput, uint32_t nMask ) noexcept
	{
		static_assert( std::is_integral<T>::value && sizeof( T ) == 4, "Compaction requires 32-bit integral lanes" );
#if defined( __AVX2__ )
		const __m256i vInput = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pInput ) );
		const __m256i vPermute = _mm256_cvtepu8_epi32( _mm_loadl_epi64( reinterpret_cast<const __m128i *>( permutationTable().lanes[nMask & 255u] ) ) );
		_mm256_storeu_si256( reinterpret_cast<__m256i *>( pOutput ), _mm256_permutevar8x32_epi32( vInput, vPermute ) );
#elif ( defined( __SSSE3__ ) || defined( SIR_SIMD_SSSE3_KERNELS ) ) || defined( __AVX2__ )
		const uint32_t nLowMask = nMask & 15u;
		const uint32_t nHighMask = ( nMask >> 4 ) & 15u;
		const CompactFourTable& rTable = compactFourTable();
		const __m128i vLow = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pInput ) );
		const __m128i vHigh = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pInput + 4 ) );
		const __m128i vLowPerm = _mm_loadu_si128( reinterpret_cast<const __m128i *>( rTable.masks[nLowMask] ) );
		const __m128i vHighPerm = _mm_loadu_si128( reinterpret_cast<const __m128i *>( rTable.masks[nHighMask] ) );
		_mm_storeu_si128( reinterpret_cast<__m128i *>( pOutput ), _mm_shuffle_epi8( vLow, vLowPerm ) );
		_mm_storeu_si128( reinterpret_cast<__m128i *>( pOutput + rTable.counts[nLowMask] ), _mm_shuffle_epi8( vHigh, vHighPerm ) );
#else
		uint32_t iOutput = 0;
		for ( uint32_t iLane = 0; iLane < 8; ++iLane ) {
			if ( ( nMask & ( 1u << iLane ) ) != 0 ) {
				pOutput[iOutput++] = pInput[iLane];
			}
		}
#endif
	}

#if ( defined( __SSSE3__ ) || defined( SIR_SIMD_SSSE3_KERNELS ) ) && !defined( __AVX2__ )
	struct CompactFourTable
	{
		uint8_t masks[16][16]{};
		uint8_t counts[16]{};

		constexpr CompactFourTable( void ) noexcept
		{
			for ( uint32_t iMask = 0; iMask < 16; ++iMask ) {
				uint32_t iByte = 0;
				for ( uint32_t iLane = 0; iLane < 4; ++iLane ) {
					if ( ( iMask & ( 1u << iLane ) ) != 0 ) {
						for ( uint32_t j = 0; j < 4; ++j ) {
							masks[iMask][iByte++] = static_cast<uint8_t>( iLane * 4 + j );
						}
						++counts[iMask];
					}
				}
				for ( ; iByte < 16; ++iByte ) {
					masks[iMask][iByte] = 0x80u;
				}
			}
		}
	};

	static const CompactFourTable& compactFourTable( void ) noexcept
	{
		static constexpr CompactFourTable table{};
		return table;
	}
#endif
#if defined( __AVX2__ )
	struct PermutationTable
	{
		uint8_t lanes[256][8]{};

		constexpr PermutationTable( void ) noexcept
		{
			for ( uint32_t iMask = 0; iMask < 256; ++iMask ) {
				uint32_t iOutput = 0;
				for ( uint32_t iLane = 0; iLane < 8; ++iLane ) {
					if ( ( iMask & ( 1u << iLane ) ) != 0 ) {
						lanes[iMask][iOutput++] = static_cast<uint8_t>( iLane );
					}
				}
			}
		}
	};

	static const PermutationTable& permutationTable( void ) noexcept
	{
		static constexpr PermutationTable table{};
		return table;
	}
#endif

	static uint32_t validPrefix( const uint64_t *pValues, uint32_t nCount, uint64_t nLimit ) noexcept
	{
		uint32_t iValue = 0;
#if defined( __AVX2__ )
		const __m256i nSign = _mm256_set1_epi64x( INT64_MIN );
		const __m256i nBound = _mm256_xor_si256( _mm256_set1_epi64x( static_cast<int64_t>( nLimit ) ), nSign );
		for ( ; nCount - iValue >= 4; iValue += 4 ) {
			const __m256i nInput = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pValues + iValue ) );
			const __m256i nInvalid = _mm256_cmpgt_epi64( _mm256_xor_si256( nInput, nSign ), nBound );
			if ( _mm256_movemask_pd( _mm256_castsi256_pd( nInvalid ) ) != 0 ) {
				break;
			}
		}
#endif
		while ( iValue < nCount && pValues[iValue] <= nLimit ) {
			++iValue;
		}
		return iValue;
	}

	static uint32_t unpack12( const uint8_t *pBytes, uint32_t *pValues, uint32_t nCount ) noexcept
	{
		uint32_t i = 0;
#if ( defined( __SSSE3__ ) || defined( SIR_SIMD_SSSE3_KERNELS ) ) || defined( __AVX2__ )
		const __m128i vShuffle = _mm_setr_epi8( 0, 1, 1, 2, 3, 4, 4, 5, 6, 7, 7, 8, 9, 10, 10, 11 );
		const __m128i vEven = _mm_setr_epi16( -1, 0, -1, 0, -1, 0, -1, 0 );
		const __m128i vMask = _mm_set1_epi16( 0xfff );
		const __m128i vZero = _mm_setzero_si128();
		for ( ; nCount - i >= 11; i += 8 ) {
			const __m128i vWords = _mm_shuffle_epi8( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pBytes + size_t( i / 2 ) * 3 ) ), vShuffle );
			const __m128i vValues =
				_mm_and_si128( _mm_or_si128( _mm_and_si128( vWords, vEven ), _mm_andnot_si128( vEven, _mm_srli_epi16( vWords, 4 ) ) ), vMask );
			_mm_storeu_si128( reinterpret_cast<__m128i *>( pValues + i ), _mm_unpacklo_epi16( vValues, vZero ) );
			_mm_storeu_si128( reinterpret_cast<__m128i *>( pValues + i + 4 ), _mm_unpackhi_epi16( vValues, vZero ) );
		}
#else
		( void )pBytes;
		( void )pValues;
		( void )nCount;
#endif
		return i;
	}

	template <uint32_t Bits>
	static uint32_t unpackAligned( const uint8_t *pBytes, uint32_t *pValues, uint32_t nCount ) noexcept
	{
		static_assert( Bits == 4 || Bits == 8 || Bits == 16 || Bits == 20 || Bits == 24 || Bits == 32, "Unsupported vector width" );
		uint32_t i = 0;
#if defined( __AVX2__ )
		if constexpr ( Bits == 8 ) {
			for ( ; nCount - i >= 8; i += 8 ) {
				const __m128i v = _mm_loadl_epi64( reinterpret_cast<const __m128i *>( pBytes + i ) );
				_mm256_storeu_si256( reinterpret_cast<__m256i *>( pValues + i ), _mm256_cvtepu8_epi32( v ) );
			}
		} else if constexpr ( Bits == 16 ) {
			for ( ; nCount - i >= 8; i += 8 ) {
				const __m128i v = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pBytes + size_t( i ) * 2 ) );
				_mm256_storeu_si256( reinterpret_cast<__m256i *>( pValues + i ), _mm256_cvtepu16_epi32( v ) );
			}
		} else if constexpr ( Bits == 32 ) {
			memcpy( pValues, pBytes, size_t( nCount ) * sizeof( uint32_t ) );
			i = nCount;
		} else {
			constexpr uint32_t B = Bits / 2;
			const __m128i vShuffle = _mm_setr_epi8( 0,
				1,
				2,
				3,
				Bits / 8,
				Bits / 8 + 1,
				Bits / 8 + 2,
				Bits / 8 + 3,
				Bits / 4,
				Bits / 4 + 1,
				Bits / 4 + 2,
				Bits / 4 + 3,
				Bits * 3 / 8,
				Bits * 3 / 8 + 1,
				Bits * 3 / 8 + 2,
				Bits * 3 / 8 + 3 );
			const __m128i vShifts = _mm_setr_epi32( 0, Bits & 7, ( Bits * 2 ) & 7, ( Bits * 3 ) & 7 );
			const __m128i vMask = _mm_set1_epi32( int32_t( ( uint32_t( 1 ) << Bits ) - 1 ) );
			for ( ; nCount - i >= ( 128 + Bits - 1 ) / Bits; i += 4 ) {
				const __m128i v = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pBytes + size_t( i / 4 ) * B ) );
				const __m128i vResult = _mm_and_si128( _mm_srlv_epi32( _mm_shuffle_epi8( v, vShuffle ), vShifts ), vMask );
				_mm_storeu_si128( reinterpret_cast<__m128i *>( pValues + i ), vResult );
			}
		}
#else
		( void )pBytes;
		( void )pValues;
		( void )nCount;
#endif
		return i;
	}

	template <uint32_t Bits>
	static uint32_t packAligned( const uint32_t *pValues, uint8_t *pBytes, uint32_t nCount ) noexcept
	{
		static_assert( Bits == 4 || Bits == 8 || Bits == 12 || Bits == 16 || Bits == 20 || Bits == 24 || Bits == 32, "Unsupported vector width" );
		uint32_t i = 0;
#if defined( __AVX2__ )
		if constexpr ( Bits == 32 ) {
			memcpy( pBytes, pValues, size_t( nCount ) * sizeof( uint32_t ) );
			return nCount;
		} else {
			for ( ; nCount - i >= 4; i += 4 ) {
				const __m128i v = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pValues + i ) );
				__m128i vPacked;
				if constexpr ( Bits == 4 ) {
					const __m128i vPairs = _mm_madd_epi16( _mm_packus_epi32( v, _mm_setzero_si128() ), _mm_setr_epi16( 1, 16, 1, 16, 1, 16, 1, 16 ) );
					vPacked = _mm_shuffle_epi8( vPairs, _mm_setr_epi8( 0, 4, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 ) );
				} else if constexpr ( Bits == 8 ) {
					vPacked = _mm_shuffle_epi8( v, _mm_setr_epi8( 0, 4, 8, 12, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 ) );
				} else if constexpr ( Bits == 16 ) {
					vPacked = _mm_packus_epi32( v, _mm_setzero_si128() );
				} else if constexpr ( Bits == 24 ) {
					vPacked = _mm_shuffle_epi8( v, _mm_setr_epi8( 0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 13, 14, -1, -1, -1, -1 ) );
				} else {
					const __m128i vPairs = _mm_or_si128( _mm_and_si128( v, _mm_set1_epi64x( UINT32_MAX ) ), _mm_slli_epi64( _mm_srli_epi64( v, 32 ), Bits ) );
					if constexpr ( Bits == 12 ) {
						vPacked = _mm_shuffle_epi8( vPairs, _mm_setr_epi8( 0, 1, 2, 8, 9, 10, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 ) );
					} else {
						vPacked = _mm_shuffle_epi8( vPairs, _mm_setr_epi8( 0, 1, 2, 3, 4, 8, 9, 10, 11, 12, -1, -1, -1, -1, -1, -1 ) );
					}
				}
				uint8_t bytes[16];
				_mm_storeu_si128( reinterpret_cast<__m128i *>( bytes ), vPacked );
				memcpy( pBytes + size_t( i / 4 ) * ( Bits / 2 ), bytes, Bits / 2 );
			}
		}
#else
		( void )pValues;
		( void )pBytes;
		( void )nCount;
#endif
		return i;
	}

#if defined( __AVX2__ )
	template <uint32_t BITS>
	static uint32_t packNarrow( const uint64_t *pValues, uint32_t nCount, uint64_t *pWords ) noexcept
	{
		static_assert( BITS == 8 || BITS == 16 || BITS == 32, "Narrowing width must be 8, 16 or 32" );
		const __m256i nPermutation = _mm256_setr_epi32( 0, 2, 4, 6, 0, 2, 4, 6 );
		uint32_t iValue = 0;
		for ( ; nCount - iValue >= 8; iValue += 8 ) {
			const __m256i nLow = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pValues + iValue ) );
			const __m256i nHigh = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pValues + iValue + 4 ) );
			const __m128i n0 = _mm256_castsi256_si128( _mm256_permutevar8x32_epi32( nLow, nPermutation ) );
			const __m128i n1 = _mm256_castsi256_si128( _mm256_permutevar8x32_epi32( nHigh, nPermutation ) );
			uint8_t *pDestination = reinterpret_cast<uint8_t *>( pWords ) + static_cast<size_t>( iValue ) * ( BITS / 8 );
			if constexpr ( BITS == 32 ) {
				_mm_storeu_si128( reinterpret_cast<__m128i *>( pDestination ), n0 );
				_mm_storeu_si128( reinterpret_cast<__m128i *>( pDestination + 16 ), n1 );
			} else if constexpr ( BITS == 16 ) {
				_mm_storeu_si128( reinterpret_cast<__m128i *>( pDestination ), _mm_packus_epi32( n0, n1 ) );
			} else {
				const __m128i nPacked = _mm_packus_epi32( n0, n1 );
				_mm_storel_epi64( reinterpret_cast<__m128i *>( pDestination ), _mm_packus_epi16( nPacked, nPacked ) );
			}
		}
		return iValue;
	}
#endif

#if defined( __AVX2__ )
	template <uint32_t STRIDE, bool SIGNED>
	static SIR_FORCEINLINE uint32_t rankMaskAvx2( const unsigned char *pData, __m256i vNeedle, __m256i vFlip ) noexcept
	{
		__m256i vKeys = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData ) );
		if constexpr ( STRIDE == 8 ) {
			const __m256i vSecond = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData + 32 ) );
			const __m256 vPacked = _mm256_shuffle_ps( _mm256_castsi256_ps( vKeys ), _mm256_castsi256_ps( vSecond ), _MM_SHUFFLE( 2, 0, 2, 0 ) );
			vKeys = _mm256_permute4x64_epi64( _mm256_castps_si256( vPacked ), _MM_SHUFFLE( 3, 1, 2, 0 ) );
		}
		const __m256i vLess = _mm256_cmpgt_epi32( vNeedle, SIGNED ? vKeys : _mm256_xor_si256( vKeys, vFlip ) );
		return static_cast<uint32_t>( _mm256_movemask_ps( _mm256_castsi256_ps( vLess ) ) );
	}

	template <uint32_t STRIDE, bool SIGNED = false>
	static uint32_t lowerBoundGroupsAvx2( const void *pKeys, uint32_t nCount, uint32_t nKey ) noexcept
	{
		static_assert( STRIDE == 4 || STRIDE == 8, "Unsupported key stride" );
		const __m256i vFlip = _mm256_set1_epi32( INT32_MIN );
		const __m256i vNeedle = _mm256_set1_epi32( static_cast<int32_t>( SIGNED ? nKey : nKey ^ 0x80000000u ) );
		const unsigned char *pData = static_cast<const unsigned char *>( pKeys );
		if ( nCount < 8 ) {
			return 0;
		}
		uint32_t nRank = 0;
		uint32_t iEntry = 0;
		for ( ; iEntry + 8 <= nCount; iEntry += 8 ) {
			nRank += SIRBitOps::nativeCount( rankMaskAvx2<STRIDE, SIGNED>( pData + size_t( iEntry ) * STRIDE, vNeedle, vFlip ) );
		}
		if ( iEntry != nCount ) {
			const uint32_t nMask = rankMaskAvx2<STRIDE, SIGNED>( pData + size_t( nCount - 8 ) * STRIDE, vNeedle, vFlip );
			nRank += SIRBitOps::nativeCount( nMask >> ( iEntry + 8 - nCount ) );
		}
		return nRank;
	}

#endif

	static bool containsU32( const uint32_t *pKeys, uint32_t nCount, uint32_t nKey ) noexcept
	{
#if defined( __AVX512F__ )
		if ( nCount >= 16 ) {
			const __m512i vKey = _mm512_set1_epi32( static_cast<int32_t>( nKey ) );
			uint32_t nMatches = 0;
			for ( uint32_t i = 0; i + 16 < nCount; i += 16 ) {
				nMatches |= _mm512_cmpeq_epi32_mask( _mm512_loadu_si512( pKeys + i ), vKey );
			}
			nMatches |= _mm512_cmpeq_epi32_mask( _mm512_loadu_si512( pKeys + nCount - 16 ), vKey );
			return nMatches != 0;
		}
#endif
#if defined( __AVX2__ )
		if ( nCount >= 8 ) {
			const __m256i vKey = _mm256_set1_epi32( static_cast<int32_t>( nKey ) );
			__m256i vMatches = _mm256_setzero_si256();
			for ( uint32_t i = 0; i + 8 < nCount; i += 8 ) {
				vMatches = _mm256_or_si256( vMatches, _mm256_cmpeq_epi32( _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pKeys + i ) ), vKey ) );
			}
			vMatches = _mm256_or_si256( vMatches, _mm256_cmpeq_epi32( _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pKeys + nCount - 8 ) ), vKey ) );
			return _mm256_movemask_epi8( vMatches ) != 0;
		}
#endif
#if defined( __SSE2__ ) || defined( _M_X64 )
		if ( nCount >= 4 ) {
			const __m128i vKey = _mm_set1_epi32( static_cast<int32_t>( nKey ) );
			__m128i vMatches = _mm_setzero_si128();
			for ( uint32_t i = 0; i + 4 < nCount; i += 4 ) {
				vMatches = _mm_or_si128( vMatches, _mm_cmpeq_epi32( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pKeys + i ) ), vKey ) );
			}
			vMatches = _mm_or_si128( vMatches, _mm_cmpeq_epi32( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pKeys + nCount - 4 ) ), vKey ) );
			return _mm_movemask_epi8( vMatches ) != 0;
		}
#endif
		for ( uint32_t i = 0; i < nCount; ++i ) {
			if ( pKeys[i] == nKey ) {
				return true;
			}
		}
		return false;
	}

	static uint32_t matchU32Mask( const uint32_t *pData, uint32_t nCount, uint32_t nKey ) noexcept
	{
		uint32_t nMask = 0, i = 0;
#if defined( __AVX2__ )
		const __m256i vKey = _mm256_set1_epi32( int32_t( nKey ) );
		for ( ; nCount - i >= 8; i += 8 ) {
			const __m256i vData = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData + i ) );
			nMask |= uint32_t( _mm256_movemask_ps( _mm256_castsi256_ps( _mm256_cmpeq_epi32( vData, vKey ) ) ) ) << i;
		}
#endif
		const __m128i vKey128 = _mm_set1_epi32( int32_t( nKey ) );
		for ( ; nCount - i >= 4; i += 4 ) {
			const __m128i vData = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData + i ) );
			nMask |= uint32_t( _mm_movemask_ps( _mm_castsi128_ps( _mm_cmpeq_epi32( vData, vKey128 ) ) ) ) << i;
		}
		for ( ; i < nCount; ++i ) {
			nMask |= uint32_t( pData[i] == nKey ) << i;
		}
		return nMask;
	}

	static uint32_t lowerBound32( const SIRSIMDKeyRange& rRange, uint32_t nKey ) noexcept
	{
#if defined( __AVX2__ )
		if ( rRange.nCount >= 8 && rRange.nCount <= 32 ) {
			if ( rRange.nStride == 4 ) {
				return rRange.bSigned ? lowerBoundGroupsAvx2<4, true>( rRange.pData, rRange.nCount, nKey )
									  : lowerBoundGroupsAvx2<4, false>( rRange.pData, rRange.nCount, nKey );
			}
			if ( rRange.nStride == 8 ) {
				return rRange.bSigned ? lowerBoundGroupsAvx2<8, true>( rRange.pData, rRange.nCount, nKey )
									  : lowerBoundGroupsAvx2<8, false>( rRange.pData, rRange.nCount, nKey );
			}
		}
#endif
		const uint8_t *pBytes = static_cast<const uint8_t *>( rRange.pData );
		const uint32_t nSign = rRange.bSigned ? 0x80000000u : 0u;
		uint32_t i = 0;
		if ( rRange.nStride == 4 && rRange.nCount <= 32 ) {
			const __m128i vFlip = _mm_set1_epi32( int32_t( nSign ^ 0x80000000u ) );
			const __m128i vNeedle = _mm_set1_epi32( int32_t( nKey ^ nSign ^ 0x80000000u ) );
			for ( ; rRange.nCount - i >= 4; i += 4 ) {
				const __m128i vData = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pBytes + size_t( i ) * 4 ) );
				const uint32_t nMask = uint32_t( _mm_movemask_ps( _mm_castsi128_ps( _mm_cmpgt_epi32( vNeedle, _mm_xor_si128( vData, vFlip ) ) ) ) ) ^ 15u;
				if ( nMask ) {
					return i + SIRBitOps::firstBit32( nMask );
				}
			}
		}
		uint32_t nRemaining = rRange.nCount - i;
		while ( nRemaining != 0 ) {
			const uint32_t nHalf = nRemaining / 2;
			uint32_t nValue;
			memcpy( &nValue, pBytes + size_t( i + nHalf ) * rRange.nStride, 4 );
			if ( ( nValue ^ nSign ) < ( nKey ^ nSign ) ) {
				i += nHalf + 1;
				nRemaining -= nHalf + 1;
			} else {
				nRemaining = nHalf;
			}
		}
		return i;
	}

	static uint32_t findProjected32( const SIRSIMDKeyRange& rRange, uint32_t nKey ) noexcept
	{
		const uint8_t *pBytes = static_cast<const uint8_t *>( rRange.pData );
		const __m128i vKey = _mm_set1_epi32( int32_t( nKey ) );
		uint32_t i = 0;
		for ( ; rRange.nCount - i >= 4; i += 4 ) {
			__m128i vKeys;
			if ( rRange.nStride == 4 ) {
				vKeys = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pBytes + size_t( i ) * 4 ) );
			} else if ( rRange.nStride == 8 ) {
				const __m128i vFirst = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pBytes + size_t( i ) * 8 ) );
				const __m128i vSecond = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pBytes + size_t( i + 2 ) * 8 ) );
				vKeys = _mm_castps_si128( _mm_shuffle_ps( _mm_castsi128_ps( vFirst ), _mm_castsi128_ps( vSecond ), _MM_SHUFFLE( 2, 0, 2, 0 ) ) );
			} else {
				uint32_t szKeys[4];
				for ( uint32_t j = 0; j < 4; ++j ) {
					memcpy( szKeys + j, pBytes + size_t( i + j ) * rRange.nStride, 4 );
				}
				vKeys = _mm_loadu_si128( reinterpret_cast<const __m128i *>( szKeys ) );
			}
			const uint32_t nMask = uint32_t( _mm_movemask_ps( _mm_castsi128_ps( _mm_cmpeq_epi32( vKeys, vKey ) ) ) );
			if ( nMask ) {
				return i + SIRBitOps::firstBit32( nMask );
			}
		}
		for ( ; i < rRange.nCount; ++i ) {
			uint32_t nValue;
			memcpy( &nValue, pBytes + size_t( i ) * rRange.nStride, 4 );
			if ( nValue == nKey ) {
				return i;
			}
		}
		return rRange.nCount;
	}

	static SIRSIMDControlMasks compareControl( const uint8_t *pControl, uint32_t nCount, uint8_t nFingerprint ) noexcept
	{
#if defined( __AVX2__ )
		if ( nCount == 32 ) {
			const __m256i vData = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pControl ) );
			return { uint32_t( _mm256_movemask_epi8( _mm256_cmpeq_epi8( vData, _mm256_set1_epi8( char( nFingerprint ) ) ) ) ),
				uint32_t( _mm256_movemask_epi8( _mm256_cmpeq_epi8( vData, _mm256_setzero_si256() ) ) ),
				uint32_t( _mm256_movemask_epi8( _mm256_cmpeq_epi8( vData, _mm256_set1_epi8( 2 ) ) ) ) };
		}
#endif
		SIRSIMDControlMasks masks{};
		uint32_t i = 0;
		for ( ; nCount - i >= 16; i += 16 ) {
			const __m128i vData = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pControl + i ) );
			masks.nCandidates |= uint32_t( _mm_movemask_epi8( _mm_cmpeq_epi8( vData, _mm_set1_epi8( char( nFingerprint ) ) ) ) ) << i;
			masks.nEmpty |= uint32_t( _mm_movemask_epi8( _mm_cmpeq_epi8( vData, _mm_setzero_si128() ) ) ) << i;
			masks.nDeleted |= uint32_t( _mm_movemask_epi8( _mm_cmpeq_epi8( vData, _mm_set1_epi8( 2 ) ) ) ) << i;
		}
		for ( ; i < nCount; ++i ) {
			masks.nCandidates |= uint32_t( pControl[i] == nFingerprint ) << i;
			masks.nEmpty |= uint32_t( pControl[i] == 0 ) << i;
			masks.nDeleted |= uint32_t( pControl[i] == 2 ) << i;
		}
		return masks;
	}

	static SIRSIMDControlMasks compareCompactControl( const uint8_t *pControl, uint32_t nCount, uint8_t nFingerprint ) noexcept
	{
#if defined( __AVX2__ )
		if ( nCount == 32 ) {
			const __m256i vPacked = _mm256_cvtepu8_epi16( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pControl ) ) );
			const __m256i vData = _mm256_or_si256(
				_mm256_and_si256( vPacked, _mm256_set1_epi16( 15 ) ), _mm256_slli_epi16( _mm256_and_si256( vPacked, _mm256_set1_epi16( 240 ) ), 4 ) );
			return { uint32_t( _mm256_movemask_epi8( _mm256_cmpeq_epi8( vData, _mm256_set1_epi8( char( nFingerprint ) ) ) ) ),
				uint32_t( _mm256_movemask_epi8( _mm256_cmpeq_epi8( vData, _mm256_setzero_si256() ) ) ),
				uint32_t( _mm256_movemask_epi8( _mm256_cmpeq_epi8( vData, _mm256_set1_epi8( 2 ) ) ) ) };
		}
#endif
		SIRSIMDControlMasks masks{};
		uint32_t i = 0;
		const __m128i vLowMask = _mm_set1_epi8( 15 );
		for ( ; nCount - i >= 16; i += 16 ) {
			const __m128i vPacked = _mm_loadl_epi64( reinterpret_cast<const __m128i *>( pControl + i / 2 ) );
			const __m128i vData = _mm_unpacklo_epi8( _mm_and_si128( vPacked, vLowMask ), _mm_and_si128( _mm_srli_epi16( vPacked, 4 ), vLowMask ) );
			masks.nCandidates |= uint32_t( _mm_movemask_epi8( _mm_cmpeq_epi8( vData, _mm_set1_epi8( char( nFingerprint ) ) ) ) ) << i;
			masks.nEmpty |= uint32_t( _mm_movemask_epi8( _mm_cmpeq_epi8( vData, _mm_setzero_si128() ) ) ) << i;
			masks.nDeleted |= uint32_t( _mm_movemask_epi8( _mm_cmpeq_epi8( vData, _mm_set1_epi8( 2 ) ) ) ) << i;
		}
		for ( ; i < nCount; ++i ) {
			const uint8_t nValue = ( pControl[i / 2] >> ( ( i & 1u ) * 4 ) ) & 15u;
			masks.nCandidates |= uint32_t( nValue == nFingerprint ) << i;
			masks.nEmpty |= uint32_t( nValue == 0 ) << i;
			masks.nDeleted |= uint32_t( nValue == 2 ) << i;
		}
		return masks;
	}

	static uint32_t compactControlMask( const uint8_t *pControl, uint32_t iStart, uint32_t nCount, uint8_t nState, bool bLive ) noexcept
	{
		uint32_t nMask = 0, i = 0;
		if ( ( iStart & 1u ) == 0 ) {
			const __m128i vLowMask = _mm_set1_epi8( 15 );
			for ( ; nCount - i >= 16; i += 16 ) {
				const __m128i vPacked = _mm_loadl_epi64( reinterpret_cast<const __m128i *>( pControl + ( iStart + i ) / 2 ) );
				const __m128i vData = _mm_unpacklo_epi8( _mm_and_si128( vPacked, vLowMask ), _mm_and_si128( _mm_srli_epi16( vPacked, 4 ), vLowMask ) );
				const __m128i vMatch = bLive ? _mm_cmpgt_epi8( vData, _mm_set1_epi8( 7 ) ) : _mm_cmpeq_epi8( vData, _mm_set1_epi8( char( nState ) ) );
				nMask |= uint32_t( _mm_movemask_epi8( vMatch ) ) << i;
			}
		}
		for ( ; i < nCount; ++i ) {
			const uint32_t iSlot = iStart + i;
			const uint8_t nValue = ( pControl[iSlot / 2] >> ( ( iSlot & 1u ) * 4 ) ) & 15u;
			nMask |= uint32_t( bLive ? nValue >= 8 : nValue == nState ) << i;
		}
		return nMask;
	}
};
}
#endif
#endif // __SIR_SIMDCONTAINEROPS_H__
