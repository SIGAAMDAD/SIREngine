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

#ifndef __SIR_BITWORDS_H__
#define __SIR_BITWORDS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/SIRSIMDInline.h>
#include <Core/Base/SIRBitOps.h>
#include <Core/SIMD/SIRSIMD.h>

#include <Core/SIMD/SIRSIMDTypes.h>


#include <stdint.h>
#include <cassert>
#include <cstring>
#if defined( _MSC_VER )
#include <intrin.h>
#endif

class SIRBitWords
{
public:
	static void bitwise( uint64_t *pWords, const uint64_t *pOther, uint32_t nWords, SIRSIMDBitwiseOp eOp ) noexcept
	{
		if ( nWords != 0 ) {
			SIRSIMD::getKernels().bitwiseWords( pWords, pWords, pOther, nWords, eOp );
		}
	}

	template <bool bSkipEmptyGroups = false, typename Visitor>
	static void visit_set_bits( const uint64_t *pWords, uint32_t nWords, Visitor& rVisitor )
	{
		for ( uint32_t iWord = 0; iWord < nWords; ++iWord ) {
			uint64_t nBits = pWords[iWord];
			if constexpr ( bSkipEmptyGroups ) {
				if ( nBits == 0 ) {
					while ( nWords - iWord >= 4 && ( pWords[iWord] | pWords[iWord + 1] | pWords[iWord + 2] | pWords[iWord + 3] ) == 0 ) {
						iWord += 4;
					}
					if ( iWord == nWords ) {
						return;
					}
					nBits = pWords[iWord];
				}
			}
			while ( nBits != 0 ) {
				rVisitor( iWord * 64 + SIRBitOps::firstBit( nBits ) );
				nBits &= nBits - 1;
			}
		}
	}

	static bool any_words( const uint64_t *pWords, uint32_t nWords ) noexcept
	{
		uint32_t iWord = 0;
		for ( ; nWords - iWord >= 8; iWord += 8 ) {
			if ( SIRSIMDInline::anyWordGroup8( pWords + iWord, 0 ) ) {
				return true;
			}
		}
		for ( ; nWords - iWord >= 4; iWord += 4 ) {
			if ( ( pWords[iWord] | pWords[iWord + 1] | pWords[iWord + 2] | pWords[iWord + 3] ) != 0 ) {
				return true;
			}
		}
		for ( ; iWord < nWords; ++iWord ) {
			if ( pWords[iWord] != 0 ) {
				return true;
			}
		}
		return false;
	}

	static uint32_t bit_width( uint64_t nWord ) noexcept
	{
		return nWord == 0 ? 0 : SIRBitOps::lastBit( nWord ) + 1;
	}

	static constexpr uint32_t BITS_PER_WORD = 64;

	static SIR_FORCEINLINE bool test_bit( const uint64_t *pWords, uint32_t iBit ) noexcept
	{
		return SIRBitOps::test_bit( pWords, iBit );
	}

	static SIR_FORCEINLINE void set_bit( uint64_t *pWords, uint32_t iBit, bool bValue ) noexcept
	{
		SIRBitOps::set_bit( pWords, iBit, bValue );
	}

	// Boolean assignments whose values cannot be predicted reliably by the CPU.
	static SIR_FORCEINLINE void set_bit_unpredictable( uint64_t *pWords, uint32_t iBit, bool bValue ) noexcept
	{
		const uint64_t nMask = uint64_t( 1 ) << ( iBit & 63u );
		uint64_t& rWord = pWords[iBit >> 6];
		rWord = ( rWord & ~nMask ) | ( ( uint64_t( 0 ) - uint64_t( bValue ) ) & nMask );
	}

	// Caller supplies disjoint, valid masks for a single already-live word.
	static SIR_FORCEINLINE void apply_word_masks( uint64_t& rWord, uint64_t nSet, uint64_t nClear ) noexcept
	{
		rWord = ( rWord & ~nClear ) | nSet;
	}

	static SIR_FORCEINLINE void flip_bit( uint64_t *pWords, uint32_t iBit ) noexcept
	{
		SIRBitOps::flip_bit( pWords, iBit );
	}

	static uint64_t mask_tail( uint32_t nValidBits ) noexcept
	{
		if ( nValidBits == 0 || nValidBits >= BITS_PER_WORD ) {
			return UINT64_MAX;
		}
		return ( 1ull << nValidBits ) - 1;
	}

	// Toggle a contiguous bit range using one XOR per affected 64-bit word.
	// The caller validates that the requested range fits in its bitset.
	static void flip_range( uint64_t *pWords, uint32_t iFirstBit, uint32_t nCount ) noexcept
	{
		if ( nCount == 0 ) {
			return;
		}

		const uint32_t iFirstWord = iFirstBit / BITS_PER_WORD;
		const uint32_t iLastBit = iFirstBit + nCount - 1;
		const uint32_t iLastWord = iLastBit / BITS_PER_WORD;
		const uint64_t nStartMask = UINT64_MAX << ( iFirstBit % BITS_PER_WORD );
		const uint64_t nEndMask = UINT64_MAX >> ( 63 - ( iLastBit % BITS_PER_WORD ) );

		if ( iFirstWord == iLastWord ) {
			pWords[iFirstWord] ^= nStartMask & nEndMask;
			return;
		}

		pWords[iFirstWord] ^= nStartMask;
		flip_words( pWords + iFirstWord + 1, iLastWord - iFirstWord - 1 );
		pWords[iLastWord] ^= nEndMask;
	}

	// Assign [first, first + count), retaining all surrounding bits.
	static void assign_range( uint64_t *pWords, uint32_t iFirstBit, uint32_t nCount, bool bValue ) noexcept
	{
		if ( nCount == 0 ) {
			return;
		}
		const uint32_t iFirstWord = iFirstBit / BITS_PER_WORD;
		const uint32_t iLastBit = iFirstBit + nCount - 1;
		const uint32_t iLastWord = iLastBit / BITS_PER_WORD;
		const uint64_t nStartMask = UINT64_MAX << ( iFirstBit % BITS_PER_WORD );
		const uint64_t nEndMask = UINT64_MAX >> ( 63 - ( iLastBit % BITS_PER_WORD ) );
		if ( iFirstWord == iLastWord ) {
			assign_mask( pWords[iFirstWord], nStartMask & nEndMask, bValue );
			return;
		}
		assign_mask( pWords[iFirstWord], nStartMask, bValue );
		const uint32_t nInteriorWords = iLastWord - iFirstWord - 1;
		if ( nInteriorWords != 0 ) {
			memset( pWords + iFirstWord + 1, bValue ? 0xff : 0, static_cast<size_t>( nInteriorWords ) * sizeof( uint64_t ) );
		}
		assign_mask( pWords[iLastWord], nEndMask, bValue );
	}

	static SIR_FORCEINLINE void assign_mask( uint64_t& rWord, uint64_t nMask, bool bValue ) noexcept
	{
		if ( bValue ) {
			rWord |= nMask;
		} else {
			rWord &= ~nMask;
		}
	}

	static void flip_words( uint64_t *pWords, uint32_t nCount ) noexcept
	{
		if ( nCount <= 4 ) {
			for ( uint32_t i = 0; i < nCount; ++i ) {
				pWords[i] = ~pWords[i];
			}
			return;
		}
		SIRSIMD::getKernels().flipWords( pWords, nCount );
	}

	// Four adjacent 64-bit words, with optional inversion for vacancy search.
	static uint32_t nonzero_mask4( const uint64_t *pWords, uint64_t nInvert ) noexcept
	{
		return SIRSIMDInline::nonzeroMask4( pWords, nInvert );
	}

	// Vector SWAR population count; no per-word control-flow selection.
	template <bool bIntersection = false>
	static uint64_t count_words( const uint64_t *pWords, uint32_t nCount, const uint64_t *pOther = nullptr ) noexcept
	{
		if ( nCount == 0 ) {
			return 0;
		}
		if ( nCount == 1 ) {
			if constexpr ( bIntersection ) {
				return SIRBitOps::count( pWords[0] & pOther[0] );
			}
			return SIRBitOps::count( pWords[0] );
		}
		if constexpr ( bIntersection ) {
			return SIRSIMD::getIntersectionKernels( nCount ).countIntersection( pWords, pOther, nCount );
		}
		return SIRSIMD::getCountKernels( nCount ).countBits( pWords, nCount );
	}

	// Return iEnd on no match. Ranges are half-open, and tail bits are excluded.
	static uint32_t find_next( const uint64_t *pWords, uint32_t iBegin, uint32_t iEnd, bool bOccupied ) noexcept
	{
		if ( iBegin >= iEnd ) {
			return iEnd;
		}
		const uint64_t nInvert = bOccupied ? 0 : UINT64_MAX;
		const uint32_t iLast = ( iEnd - 1 ) / 64;
		uint32_t iWord = iBegin / 64;
		uint64_t nMask = ( pWords[iWord] ^ nInvert ) & ( UINT64_MAX << ( iBegin % 64 ) );
		if ( iWord == iLast ) {
			nMask &= mask_tail( iEnd % 64 );
			return nMask != 0 ? iWord * 64 + SIRBitOps::firstBit( nMask ) : iEnd;
		}
		if ( nMask != 0 ) {
			return iWord * 64 + SIRBitOps::firstBit( nMask );
		}
		++iWord;
		if ( iLast - iWord < 4 ) {
			for ( ; iWord < iLast; ++iWord ) {
				nMask = pWords[iWord] ^ nInvert;
				if ( nMask != 0 ) {
					return iWord * 64 + SIRBitOps::firstBit( nMask );
				}
			}
			nMask = ( pWords[iLast] ^ nInvert ) & mask_tail( iEnd % 64 );
			return nMask != 0 ? iLast * 64 + SIRBitOps::firstBit( nMask ) : iEnd;
		}
		for ( ; iLast - iWord >= 8; iWord += 8 ) {
			if ( SIRSIMDInline::anyWordGroup8( pWords + iWord, nInvert ) ) {
				break;
			}
		}
		for ( ; iLast - iWord >= 4; iWord += 4 ) {
			const uint32_t nMatches = nonzero_mask4( pWords + iWord, nInvert );
			if ( nMatches != 0 ) {
				iWord += SIRBitOps::firstBit( nMatches );
				return iWord * 64 + SIRBitOps::firstBit( pWords[iWord] ^ nInvert );
			}
		}
		for ( ; iWord < iLast; ++iWord ) {
			nMask = pWords[iWord] ^ nInvert;
			if ( nMask != 0 ) {
				return iWord * 64 + SIRBitOps::firstBit( nMask );
			}
		}
		nMask = ( pWords[iLast] ^ nInvert ) & mask_tail( iEnd % 64 );
		return nMask != 0 ? iLast * 64 + SIRBitOps::firstBit( nMask ) : iEnd;
	}

	// Return UINT32_MAX on no match.
	static uint32_t find_previous( const uint64_t *pWords, uint32_t iBegin, uint32_t iEnd, bool bOccupied ) noexcept
	{
		if ( iBegin >= iEnd ) {
			return UINT32_MAX;
		}
		const uint64_t nInvert = bOccupied ? 0 : UINT64_MAX;
		const uint32_t iFirst = iBegin / 64;
		uint32_t iWord = ( iEnd - 1 ) / 64;
		uint64_t nMask = ( pWords[iWord] ^ nInvert ) & mask_tail( iEnd % 64 );
		if ( iWord == iFirst ) {
			nMask &= UINT64_MAX << ( iBegin % 64 );
			return nMask != 0 ? iWord * 64 + SIRBitOps::lastBit( nMask ) : UINT32_MAX;
		}
		if ( nMask != 0 ) {
			return iWord * 64 + SIRBitOps::lastBit( nMask );
		}
		--iWord;
		if ( iWord - iFirst < 4 ) {
			for ( ; iWord > iFirst; --iWord ) {
				nMask = pWords[iWord] ^ nInvert;
				if ( nMask != 0 ) {
					return iWord * 64 + SIRBitOps::lastBit( nMask );
				}
			}
			nMask = ( pWords[iFirst] ^ nInvert ) & ( UINT64_MAX << ( iBegin % 64 ) );
			return nMask != 0 ? iFirst * 64 + SIRBitOps::lastBit( nMask ) : UINT32_MAX;
		}
		for ( ; iWord - iFirst >= 8; iWord -= 8 ) {
			if ( SIRSIMDInline::anyWordGroup8( pWords + iWord - 7, nInvert ) ) {
				break;
			}
		}
		for ( ; iWord - iFirst >= 4; iWord -= 4 ) {
			const uint32_t iBase = iWord - 3;
			const uint32_t nMatches = nonzero_mask4( pWords + iBase, nInvert );
			if ( nMatches != 0 ) {
				const uint32_t iMatch = iBase + SIRBitOps::lastBit( nMatches );
				return iMatch * 64 + SIRBitOps::lastBit( pWords[iMatch] ^ nInvert );
			}
		}
		for ( ; iWord > iFirst; --iWord ) {
			nMask = pWords[iWord] ^ nInvert;
			if ( nMask != 0 ) {
				return iWord * 64 + SIRBitOps::lastBit( nMask );
			}
		}
		nMask = ( pWords[iFirst] ^ nInvert ) & ( UINT64_MAX << ( iBegin % 64 ) );
		return nMask != 0 ? iFirst * 64 + SIRBitOps::lastBit( nMask ) : UINT32_MAX;
	}

	static constexpr uint32_t word_count( uint32_t nCapacity ) noexcept
	{
		return nCapacity / 64 + static_cast<uint32_t>( nCapacity % 64 != 0 );
	}

	// Bitset-level operations own the tail mask and runtime SIMD thresholds.
	static void mask_unused_bits( uint64_t *pWords, uint32_t nBits ) noexcept
	{
		if ( nBits % 64 != 0 ) {
			pWords[word_count( nBits ) - 1] &= mask_tail( nBits % 64 );
		}
	}

	static bool all_bits( const uint64_t *pWords, uint32_t nBits ) noexcept
	{
		const uint32_t nFullWords = nBits / 64;
		uint32_t iWord = 0;
		for ( ; nFullWords - iWord >= 8; iWord += 8 ) {
			if ( SIRSIMDInline::anyWordGroup8( pWords + iWord, UINT64_MAX ) ) {
				return false;
			}
		}
		for ( ; nFullWords - iWord >= 4; iWord += 4 ) {
			if ( ( pWords[iWord] & pWords[iWord + 1] & pWords[iWord + 2] & pWords[iWord + 3] ) != UINT64_MAX ) {
				return false;
			}
		}
		for ( ; iWord < nFullWords; ++iWord ) {
			if ( pWords[iWord] != UINT64_MAX ) {
				return false;
			}
		}
		const uint32_t nTailBits = nBits % 64;
		const uint64_t nTailMask = mask_tail( nTailBits );
		return nTailBits == 0 || ( pWords[nFullWords] & nTailMask ) == nTailMask;
	}

	static void set_all_bits( uint64_t *pWords, uint32_t nBits ) noexcept
	{
		if ( nBits != 0 ) {
			memset( pWords, 0xff, static_cast<size_t>( word_count( nBits ) ) * sizeof( uint64_t ) );
			mask_unused_bits( pWords, nBits );
		}
	}

	static void flip_all_bits( uint64_t *pWords, uint32_t nBits ) noexcept
	{
		flip_words( pWords, word_count( nBits ) );
		mask_unused_bits( pWords, nBits );
	}

	static uint64_t count_intersection( const uint64_t *pWords, const uint64_t *pOther, uint32_t nWords ) noexcept
	{
		return count_words<true>( pWords, nWords, pOther );
	}

	// Count (A & B & ~C) without allocating or materializing another bitmap.
	// All word ranges must have equal logical extents and canonical tail bits.
	static uint64_t count_intersection_and_not( const uint64_t *pWords, const uint64_t *pOther, const uint64_t *pExcluded, uint32_t nWords ) noexcept
	{
		if ( nWords == 0 ) {
			return 0;
		}
		return SIRSIMD::getIntersectionKernels( nWords ).countIntersectionAndNot( pWords, pOther, pExcluded, nWords );
	}

	// Select a zero-based set-bit ordinal in a word. 64 denotes no match.
	static SIR_FORCEINLINE uint32_t select_set_bit_in_word( uint64_t nWord, uint32_t iOrdinal ) noexcept
	{
		return SIRSIMD::getBitManipulationKernels().selectSetBit( nWord, iOrdinal );
	}

	static uint32_t count_bits( const uint64_t *pWords, uint32_t nWords ) noexcept
	{
		return static_cast<uint32_t>( count_words( pWords, nWords ) );
	}

	static uint32_t find_first_set( const uint64_t *pWords, uint32_t nBits ) noexcept
	{
		const uint32_t nFullWords = nBits / 64;
		if ( nFullWords >= 4 ) {
			const uint32_t iWord = SIRSIMD::getKernels().findNonzeroU64( pWords, nFullWords );
			if ( iWord != UINT32_MAX ) {
				return iWord * 64 + SIRBitOps::firstBit( pWords[iWord] );
			}
			if ( nBits % 64 == 0 ) {
				return UINT32_MAX;
			}
			const uint64_t nTail = pWords[nFullWords] & mask_tail( nBits % 64 );
			return nTail ? nFullWords * 64 + SIRBitOps::firstBit( nTail ) : UINT32_MAX;
		}
		const uint32_t iBit = find_next( pWords, 0, nBits, true );
		return iBit == nBits ? UINT32_MAX : iBit;
	}

	static constexpr uint64_t bit_mask( uint32_t iSlot ) noexcept
	{
		return uint64_t( 1 ) << ( iSlot % 64 );
	}

	static bool is_occupied( const uint64_t *pWords, uint32_t iSlot ) noexcept
	{
		return SIRBitWords::test_bit( pWords, iSlot );
	}

	static void mark( uint64_t *pWords, uint32_t iSlot ) noexcept
	{
		SIRBitWords::set_bit( pWords, iSlot, true );
	}

	static void clear( uint64_t *pWords, uint32_t iSlot ) noexcept
	{
		SIRBitWords::set_bit( pWords, iSlot, false );
	}

	static void update_summary( uint64_t *pSummary, uint32_t iWord, uint64_t nWord ) noexcept
	{
		const uint64_t nMask = bit_mask( iWord );
		pSummary[iWord / 64] = ( pSummary[iWord / 64] & ~nMask ) | ( ( uint64_t( 0 ) - uint64_t( nWord != 0 ) ) & nMask );
	}

	static void mark_range( uint64_t *pWords, uint64_t *pSummary, uint32_t iSlot, uint32_t nCount ) noexcept
	{
		for ( ; nCount != 0; ) {
			const uint32_t iWord = iSlot / 64;
			const uint32_t iOffset = iSlot % 64;
			const uint32_t nRun = nCount < 64 - iOffset ? nCount : 64 - iOffset;
			pWords[iWord] |= SIRBitWords::mask_tail( nRun ) << iOffset;
			mark( pSummary, iWord );
			iSlot += nRun;
			nCount -= nRun;
		}
	}

	static uint32_t first_occupied( uint64_t nOccupied ) noexcept
	{
		return SIRBitOps::firstBit( nOccupied );
	}

	static uint32_t first_vacant( uint64_t nOccupied ) noexcept
	{
		return SIRBitOps::firstBit( ~nOccupied );
	}

	// iFirst must identify a bit in the word (0..63).
	static uint32_t occupied_run( uint64_t nOccupied, uint32_t iFirst ) noexcept
	{
		return SIRBitOps::firstBit( ~( nOccupied >> iFirst ) );
	}

	static constexpr uint64_t clear_lowest( uint64_t nOccupied ) noexcept
	{
		return nOccupied & ( nOccupied - 1 );
	}
};

#endif // __SIR_BITWORDS_H__
