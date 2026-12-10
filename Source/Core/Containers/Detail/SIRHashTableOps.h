// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_HASHPROBE_H__
#define __SIR_HASHPROBE_H__

#include <Core/Algorithms/SIRBitOps.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/SIMD/SIRSIMD.h>
#include <Core/Hashing/SIRHashOps.h>
#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Hashing/SIRTypedHash.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <Core/Memory/Storage/SIRRawStorage.h>
#include <stdint.h>
#include <utility>
#include <functional>
#include <new>
#include <Core/Containers/Detail/SIRPackedEncodingOps.h>
enum class SIRHashProbePolicy : uint8_t
{
	Linear,
	QuadraticGroups,
	Adaptive
};

// Shared probing/capacity policy for flat associative tables.
class SIRHashProbe
{
public:
	// Small tables retain the low-cost linear fast path. Larger tables use
	// quadratic group probing; capacity is immutable between rebuilds.
	template <SIRHashProbePolicy PROBE>
	static constexpr bool uses_quadratic( uint32_t nCapacity ) noexcept
	{
		if constexpr ( PROBE == SIRHashProbePolicy::Adaptive ) {
			return nCapacity >= 128;
		}
		if constexpr ( PROBE == SIRHashProbePolicy::QuadraticGroups ) {
			return nCapacity >= 16;
		}
		return false;
	}

	struct LinearResult
	{
		uint32_t iSlot;
		bool bFound;
	};

	template <typename Policy>
	static SIR_FORCEINLINE LinearResult linear_probe( uint32_t iSlot, uint32_t nCapacity, const Policy& rPolicy )
	{
		for ( uint32_t nProbe = 0; nProbe < nCapacity; ++nProbe ) {
			if ( !rPolicy.occupied( iSlot ) ) {
				return { iSlot, false };
			}
			if ( rPolicy.matches( iSlot ) ) {
				return { iSlot, true };
			}
			iSlot = ( iSlot + 1 ) & ( nCapacity - 1 );
		}
		return { UINT32_MAX, false };
	}

	template <typename Key>
	struct RawLinearPolicy
	{
		const uint8_t *pControl;
		const Key *pKeys;
		const Key& rKey;

		bool occupied( uint32_t iSlot ) const noexcept
		{
			return pControl[iSlot] != 0;
		}

		bool matches( uint32_t iSlot ) const noexcept
		{
			return pKeys[iSlot] == rKey;
		}
	};

	struct EmptyLinearPolicy
	{
		const uint8_t *pControl;

		bool occupied( uint32_t iSlot ) const noexcept
		{
			return pControl[iSlot] != 0;
		}

		bool matches( uint32_t ) const noexcept
		{
			return false;
		}
	};

	static constexpr uint8_t EMPTY = 0;
	static constexpr uint8_t OCCUPIED = 1;
	static constexpr uint8_t DELETED = 2;
	static constexpr uint32_t MIN_CAPACITY = 8;

	template <bool COMPACT, bool GROUP>
	static constexpr uint8_t control_fingerprint( size_t nMixed ) noexcept
	{
		if constexpr ( COMPACT ) {
			return static_cast<uint8_t>( 8u | SIRHashOps::highFingerprint<3>( nMixed ) );
		} else if constexpr ( GROUP ) {
			return SIRHashOps::fingerprint( nMixed );
		}
		return OCCUPIED;
	}

	struct GroupCursor
	{
		const uint8_t *pControl;
		uint32_t nCapacity;
		uint32_t iBucket;
		uint32_t nProbed;
		uint8_t nFingerprint;
	};

	template <bool bCompactControl, typename Match>
#if defined( __GNUC__ ) || defined( __clang__ )
	__attribute__( ( noinline ) )
#elif defined( _MSC_VER )
	__declspec( noinline )
#endif
	static uint32_t locate_group( GroupCursor cursor, const Match& rMatch )
	{
		for ( ; cursor.nProbed < cursor.nCapacity; ) {
			const uint32_t nGroup = group_length<bCompactControl>( cursor.iBucket, cursor.nCapacity, cursor.nCapacity - cursor.nProbed );
			const uint32_t nEmpty = control_match_mask<bCompactControl>( cursor.pControl, cursor.iBucket, nGroup, EMPTY );
			uint32_t nMatches =
				control_match_mask<bCompactControl>( cursor.pControl, cursor.iBucket, nGroup, cursor.nFingerprint ) & before_first_empty( nEmpty );
			while ( nMatches != 0 ) {
				const uint32_t iCandidate = cursor.iBucket + SIRBitOps::firstBit( nMatches );
				if ( rMatch( iCandidate ) ) {
					return iCandidate;
				}
				nMatches &= nMatches - 1;
			}
			if ( nEmpty != 0 ) {
				return UINT32_MAX;
			}
			cursor.nProbed += nGroup;
			cursor.iBucket = ( cursor.iBucket + nGroup ) & ( cursor.nCapacity - 1 );
		}
		return UINT32_MAX;
	}

	template <bool bCompactControl, typename Match>
	static SIR_FORCEINLINE bool probe_insert_group( GroupCursor& rCursor, uint32_t& iDeleted, const Match& rMatch )
	{
		for ( ; rCursor.nProbed < rCursor.nCapacity; ) {
			const uint32_t nGroup = group_length<bCompactControl>( rCursor.iBucket, rCursor.nCapacity, rCursor.nCapacity - rCursor.nProbed );
			const uint32_t nEmpty = control_match_mask<bCompactControl>( rCursor.pControl, rCursor.iBucket, nGroup, EMPTY );
			const uint32_t nBefore = before_first_empty( nEmpty );
			uint32_t nMatches = control_match_mask<bCompactControl>( rCursor.pControl, rCursor.iBucket, nGroup, rCursor.nFingerprint ) & nBefore;
			while ( nMatches != 0 ) {
				const uint32_t iCandidate = rCursor.iBucket + SIRBitOps::firstBit( nMatches );
				if ( rMatch( iCandidate ) ) {
					rCursor.iBucket = iCandidate;
					return true;
				}
				nMatches &= nMatches - 1;
			}
			if ( iDeleted == UINT32_MAX ) {
				const uint32_t nDeleted = control_match_mask<bCompactControl>( rCursor.pControl, rCursor.iBucket, nGroup, DELETED ) & nBefore;
				if ( nDeleted != 0 ) {
					iDeleted = rCursor.iBucket + SIRBitOps::firstBit( nDeleted );
				}
			}
			if ( nEmpty != 0 ) {
				rCursor.iBucket += SIRBitOps::firstBit( nEmpty );
				return false;
			}
			rCursor.nProbed += nGroup;
			rCursor.iBucket = ( rCursor.iBucket + nGroup ) & ( rCursor.nCapacity - 1 );
		}
		return false;
	}

	// Returns a complete lookup result; only the group scan is a cold call.
	template <bool bCompactControl, bool bGroupProbe, typename Match>
	static SIR_FORCEINLINE uint32_t locate( GroupCursor cursor, const Match& rMatch )
	{
		const uint8_t nControl = control<bCompactControl>( cursor.pControl, cursor.iBucket );
		if ( nControl == EMPTY ) {
			return UINT32_MAX;
		}
		if ( nControl == cursor.nFingerprint && rMatch( cursor.iBucket ) ) {
			return cursor.iBucket;
		}
		cursor.iBucket = ( cursor.iBucket + 1 ) & ( cursor.nCapacity - 1 );
		cursor.nProbed = 1;
		if constexpr ( bGroupProbe ) {
			const uint32_t nGroupWidth = fast_group_width();
			if ( cursor.nCapacity - cursor.iBucket >= nGroupWidth ) {
				const ProbeMasks masks = SIRSIMD::getKernels().compareControl( cursor.pControl + cursor.iBucket, nGroupWidth, cursor.nFingerprint );
				uint32_t nMatches = masks.nCandidates & before_first_empty( masks.nEmpty );
				while ( nMatches != 0 ) {
					const uint32_t iCandidate = cursor.iBucket + SIRBitOps::firstBit( nMatches );
					if ( rMatch( iCandidate ) ) {
						return iCandidate;
					}
					nMatches &= nMatches - 1;
				}
				if ( masks.nEmpty != 0 ) {
					return UINT32_MAX;
				}
				cursor.iBucket = ( cursor.iBucket + nGroupWidth ) & ( cursor.nCapacity - 1 );
				cursor.nProbed += nGroupWidth;
			}
		}
		return locate_group<bCompactControl>( cursor, rMatch );
	}

	template <bool bCompactControl>
	static void prefetch_bucket( const uint8_t *pControl, size_t nHash, uint32_t nCapacity ) noexcept
	{
#if defined( __GNUC__ ) || defined( __clang__ )
		const uint32_t iBucket = static_cast<uint32_t>( nHash ) & ( nCapacity - 1 );
		__builtin_prefetch( pControl + ( bCompactControl ? iBucket / 2 : iBucket ), 0, 1 );
#else
		( void )pControl;
		( void )nHash;
		( void )nCapacity;
#endif
	}

	// Allocated byte-control tables mirror their first 15 bytes. Raw callers of
	// locate() retain the bounded, unpadded contract.
	static constexpr uint32_t MIRROR_BYTES = 15;

	template <bool bCompactControl>
	static size_t allocated_control_bytes( uint32_t nCapacity ) noexcept
	{
		return size_t( control_bytes<bCompactControl>( nCapacity ) ) + ( !bCompactControl && nCapacity >= 16 ? MIRROR_BYTES : 0 );
	}

	template <bool bCompactControl>
	static void publish_control( uint8_t *pControl, uint32_t iBucket, uint32_t nCapacity, uint8_t nState ) noexcept
	{
		set_control<bCompactControl>( pControl, iBucket, nState );
		if constexpr ( !bCompactControl ) {
			if ( nCapacity >= 16 && iBucket < MIRROR_BYTES ) {
				pControl[size_t( nCapacity ) + iBucket] = nState;
			}
		}
	}

	template <bool LIVE>
	static uint32_t compact_masks( const uint8_t *pControl, uint32_t iBucket, uint32_t nValid, uint8_t nState ) noexcept
	{
		SIRSIMDKernelTable& rKernels = SIRSIMD::getKernels();
		if constexpr ( LIVE ) {
			return rKernels.compactLiveMask( pControl, iBucket, nValid );
		}
		return rKernels.compactControlMask( pControl, iBucket, nValid, nState );
	}

	template <bool INSERT, typename Match>
	static SIR_FORCEINLINE bool scan_compact( GroupCursor& rCursor, uint32_t& iDeleted, const Match& rMatch )
	{
		const uint32_t nMask = rCursor.nCapacity - 1;
		SIRSIMDKernelTable& rKernels = SIRSIMD::getKernels();
		const uint32_t nWidth = rKernels.getBackend() == SIRSIMDBackend::AVX2 && rCursor.nCapacity >= 32 ? 32 : 16;
		if ( rCursor.nCapacity >= nWidth ) {
			uint32_t iBase = rCursor.iBucket & ~( nWidth - 1 );
			uint32_t nValid = ( UINT32_MAX >> ( 32 - nWidth ) ) & ( UINT32_MAX << ( rCursor.iBucket & ( nWidth - 1 ) ) );
			for ( uint32_t nGroup = 0; nGroup <= rCursor.nCapacity / nWidth; ++nGroup ) {
				const SIRSIMDControlMasks masks = rKernels.compareCompactControl( rCursor.pControl + iBase / 2, nWidth, rCursor.nFingerprint );
				const uint32_t nEmpty = masks.nEmpty & nValid;
				const uint32_t nBefore = ( nEmpty - 1 ) & nValid;
				uint32_t nMatches = masks.nCandidates & nBefore;
				while ( nMatches != 0 ) {
					const uint32_t iSlot = iBase + SIRBitOps::firstBit( nMatches );
					if ( rMatch( iSlot ) ) {
						rCursor.iBucket = iSlot;
						return true;
					}
					nMatches &= nMatches - 1;
				}
				if constexpr ( INSERT ) {
					if ( iDeleted == UINT32_MAX ) {
						const uint32_t nDeleted = masks.nDeleted & nBefore;
						if ( nDeleted != 0 ) {
							iDeleted = iBase + SIRBitOps::firstBit( nDeleted );
						}
					}
				}
				if ( nEmpty != 0 ) {
					rCursor.iBucket = iBase + SIRBitOps::firstBit( nEmpty );
					return false;
				}
				iBase = ( iBase + nWidth ) & nMask;
				nValid = UINT32_MAX >> ( 32 - nWidth );
			}
			return false;
		}
		for ( ; rCursor.nProbed < rCursor.nCapacity; ++rCursor.nProbed ) {
			const uint8_t nState = control<true>( rCursor.pControl, rCursor.iBucket );
			if ( nState == EMPTY ) {
				return false;
			}
			if ( nState == rCursor.nFingerprint && rMatch( rCursor.iBucket ) ) {
				return true;
			}
			if constexpr ( INSERT ) {
				if ( nState == DELETED && iDeleted == UINT32_MAX ) {
					iDeleted = rCursor.iBucket;
				}
			}
			rCursor.iBucket = ( rCursor.iBucket + 1 ) & nMask;
		}
		return false;
	}

	template <bool bCompactControl, bool bGroupProbe, bool MUTATION = false, typename Match>
	static SIR_FORCEINLINE uint32_t locate_table( GroupCursor cursor, const Match& rMatch )
	{
		if constexpr ( bCompactControl ) {
			if ( MUTATION || cursor.nCapacity < 16 ) {
				const uint8_t nControl = control<true>( cursor.pControl, cursor.iBucket );
				if ( nControl == EMPTY ) {
					return UINT32_MAX;
				}
				if ( nControl == cursor.nFingerprint && rMatch( cursor.iBucket ) ) {
					return cursor.iBucket;
				}
				cursor.iBucket = ( cursor.iBucket + 1 ) & ( cursor.nCapacity - 1 );
				cursor.nProbed = 1;
			}
			uint32_t iDeleted = UINT32_MAX;
			return scan_compact<false>( cursor, iDeleted, rMatch ) ? cursor.iBucket : UINT32_MAX;
		} else if constexpr ( !bGroupProbe ) {
			return locate<bCompactControl, bGroupProbe>( cursor, rMatch );
		} else {
			if constexpr ( !MUTATION ) {
				if ( cursor.nCapacity >= 16 ) {
					uint32_t iDeleted = UINT32_MAX;
					return scan_byte_groups<false, false>( cursor, iDeleted, rMatch ) ? cursor.iBucket : UINT32_MAX;
				}
			}
			const uint32_t nMask = cursor.nCapacity - 1;
			const uint8_t nControl = cursor.pControl[cursor.iBucket];
			if ( nControl == EMPTY ) {
				return UINT32_MAX;
			}
			if ( nControl == cursor.nFingerprint && rMatch( cursor.iBucket ) ) {
				return cursor.iBucket;
			}
			cursor.iBucket = ( cursor.iBucket + 1 ) & nMask;
			if ( cursor.nCapacity < 16 ) {
				for ( uint32_t iProbe = 1; iProbe < cursor.nCapacity; ++iProbe ) {
					const uint8_t nState = cursor.pControl[cursor.iBucket];
					if ( nState == EMPTY ) {
						return UINT32_MAX;
					}
					if ( nState == cursor.nFingerprint && rMatch( cursor.iBucket ) ) {
						return cursor.iBucket;
					}
					cursor.iBucket = ( cursor.iBucket + 1 ) & nMask;
				}
				return UINT32_MAX;
			}
			uint32_t iDeleted = UINT32_MAX;
			return scan_byte_groups<false, false>( cursor, iDeleted, rMatch ) ? cursor.iBucket : UINT32_MAX;
		}
	}

	template <bool bCompactControl, bool bGroupProbe, typename Match>
	static SIR_FORCEINLINE bool probe_insert_table( GroupCursor& rCursor, uint32_t& iDeleted, const Match& rMatch )
	{
		if constexpr ( bCompactControl ) {
			return scan_compact<true>( rCursor, iDeleted, rMatch );
		} else if constexpr ( !bGroupProbe ) {
			return probe_insert_group<bCompactControl>( rCursor, iDeleted, rMatch );
		} else {
			if ( rCursor.nCapacity < 16 || rCursor.nCapacity >= 128 ) {
				return probe_insert_group<false>( rCursor, iDeleted, rMatch );
			}
			return scan_byte_groups<false, true>( rCursor, iDeleted, rMatch );
		}
	}

	template <bool COMPACT, bool GROUP, typename Match>
	static SIR_FORCEINLINE bool probe_insert_cold( GroupCursor& rCursor, uint32_t& iDeleted, const Match& rMatch )
	{
		return probe_insert_table<COMPACT, GROUP>( rCursor, iDeleted, rMatch );
	}

	template <bool COMPACT, bool GROUP, SIRHashProbePolicy PROBE, typename Match>
	static SIR_FORCEINLINE bool probe_insert( GroupCursor& rCursor, uint32_t& iDeleted, const Match& rMatch )
	{
		if constexpr ( COMPACT ) {
			if ( rCursor.nCapacity >= 16384 ) {
				return scan_compact<true>( rCursor, iDeleted, rMatch );
			}
		} else if constexpr ( GROUP ) {
			if ( rCursor.nCapacity >= 16384 ) {
				if constexpr ( PROBE != SIRHashProbePolicy::Linear ) {
					if ( uses_quadratic<PROBE>( rCursor.nCapacity ) ) {
						return scan_byte_groups<true, true>( rCursor, iDeleted, rMatch );
					}
				}
				return scan_byte_groups<false, true>( rCursor, iDeleted, rMatch );
			}
		}
		const uint8_t nControl = control<COMPACT>( rCursor.pControl, rCursor.iBucket );
		if ( nControl == EMPTY ) {
			return false;
		}
		if ( nControl == rCursor.nFingerprint && rMatch( rCursor.iBucket ) ) {
			return true;
		}
		iDeleted = nControl == DELETED ? rCursor.iBucket : UINT32_MAX;
		if constexpr ( PROBE != SIRHashProbePolicy::Linear ) {
			if ( uses_quadratic<PROBE>( rCursor.nCapacity ) ) {
				return probe_byte_groups_cold( rCursor, iDeleted, rMatch );
			}
		}
		rCursor.iBucket = ( rCursor.iBucket + 1 ) & ( rCursor.nCapacity - 1 );
		rCursor.nProbed = 1;
		return probe_insert_cold<COMPACT, GROUP>( rCursor, iDeleted, rMatch );
	}

	// Limit compact-table probe-chain occupancy.
	template <bool COMPACT>
	static constexpr uint32_t load_numerator( void ) noexcept
	{
		return COMPACT ? 5u : 7u;
	}

	template <bool COMPACT = false>
	static constexpr bool needs_rebuild( uint32_t nSize, uint32_t nDeleted, uint32_t nCapacity, uint32_t iDeleted ) noexcept
	{
		if ( nCapacity == 0 ) {
			return true;
		}
		const uint32_t nLiveLimit = nCapacity - nCapacity / 8 * ( 8u - load_numerator<COMPACT>() );
		if ( nSize >= nLiveLimit ) {
			return true;
		}
		if ( iDeleted != UINT32_MAX ) {
			return false;
		}
		// Leave room for deleted controls independently of the live load cap.
		// At least one empty slot remains even at the smallest capacity.
		const uint32_t nEmpty = COMPACT ? nCapacity / 8 : nCapacity / 16;
		const uint32_t nUsedLimit = nCapacity - ( nEmpty != 0 ? nEmpty : 1u );
		return nSize + nDeleted >= nUsedLimit;
	}

	template <bool COMPACT, SIRHashProbePolicy PROBE>
	static uint32_t erase_control( uint8_t *pControl, uint32_t iBucket, uint32_t nCapacity ) noexcept
	{
		if constexpr ( !COMPACT && PROBE != SIRHashProbePolicy::Linear ) {
			if ( uses_quadratic<PROBE>( nCapacity ) ) {
				// Reclaim grouped-probe tombstones during rebuilding.
				publish_control<false>( pControl, iBucket, nCapacity, DELETED );
				return 1;
			}
		}
		const uint32_t nMask = nCapacity - 1;
		bool bEmpty = control<COMPACT>( pControl, ( iBucket + 1 ) & nMask ) == EMPTY;

		publish_control<COMPACT>( pControl, iBucket, nCapacity, bEmpty ? EMPTY : DELETED );
		return !bEmpty;
	}

	template <bool QUADRATIC, bool INSERT, typename Match>
	static SIR_FORCEINLINE bool scan_byte_groups( GroupCursor& rCursor, uint32_t& iDeleted, const Match& rMatch )
	{
		SIR_ASSERT( rCursor.nCapacity >= 16 );
		const uint32_t nMask = rCursor.nCapacity - 1;
		uint32_t nStep = 0;
		for ( uint32_t nProbed = 0; nProbed < rCursor.nCapacity; nProbed += 16 ) {
			const uint8_t *pGroup = rCursor.pControl + rCursor.iBucket;
			const ProbeMasks masks = compare16( pGroup, rCursor.nFingerprint );
			const uint32_t nBefore = masks.nEmpty - 1u;
			uint32_t nCandidates = masks.nCandidates & nBefore;
			while ( nCandidates != 0 ) {
				const uint32_t iCandidate = ( rCursor.iBucket + SIRBitOps::firstBit( nCandidates ) ) & nMask;
				if ( rMatch( iCandidate ) ) {
					rCursor.iBucket = iCandidate;
					return true;
				}
				nCandidates &= nCandidates - 1;
			}
			if constexpr ( INSERT ) {
				if ( iDeleted == UINT32_MAX ) {
					const uint32_t nDeleted = masks.nDeleted & nBefore;
					if ( nDeleted != 0 ) {
						iDeleted = ( rCursor.iBucket + SIRBitOps::firstBit( nDeleted ) ) & nMask;
					}
				}
			}
			if ( masks.nEmpty != 0 ) {
				if constexpr ( INSERT ) {
					rCursor.iBucket = ( rCursor.iBucket + SIRBitOps::firstBit( masks.nEmpty ) ) & nMask;
				}
				return false;
			}
			if constexpr ( QUADRATIC ) {
				nStep += 16;
			} else {
				nStep = 16;
			}
			rCursor.iBucket = ( rCursor.iBucket + nStep ) & nMask;
		}
		return false;
	}

	template <typename Match>
	static SIR_FORCEINLINE bool probe_byte_groups_cold( GroupCursor& rCursor, uint32_t& iDeleted, const Match& rMatch )
	{
		return scan_byte_groups<true, true>( rCursor, iDeleted, rMatch );
	}

	template <typename Match>
	static SIR_FORCEINLINE uint32_t locate_quadratic( GroupCursor cursor, const Match& rMatch )
	{
		uint32_t iDeleted = UINT32_MAX;
		return scan_byte_groups<true, false>( cursor, iDeleted, rMatch ) ? cursor.iBucket : UINT32_MAX;
	}

	template <bool COMPACT, bool GROUP, SIRHashProbePolicy PROBE>
	static uint32_t first_vacancy_for( const uint8_t *pControl, uint32_t iBucket, uint32_t nCapacity ) noexcept
	{
		if constexpr ( PROBE != SIRHashProbePolicy::Linear ) {
			if ( uses_quadratic<PROBE>( nCapacity ) ) {
				const uint8_t nState = control<COMPACT>( pControl, iBucket );
				if ( nState == EMPTY || nState == DELETED ) {
					return iBucket;
				}
				const uint32_t nMask = nCapacity - 1;
				uint32_t nStep = 0;
				for ( uint32_t nProbed = 0; nProbed < nCapacity; nProbed += 16 ) {
					const uint32_t nVacant = ~SIRSIMD::getKernels().highMask( pControl + iBucket, 16 ) & 0xffffu;
					if ( nVacant != 0 ) {
						return ( iBucket + SIRBitOps::firstBit( nVacant ) ) & nMask;
					}
					nStep += 16;
					iBucket = ( iBucket + nStep ) & nMask;
				}
				return UINT32_MAX;
			}
		}
		return first_vacancy_table<COMPACT, GROUP>( pControl, iBucket, nCapacity );
	}

	static constexpr uint32_t INTERLEAVED_WIDTH = 8;

	struct BatchLane
	{
		GroupCursor cursor;
		uint32_t nCandidates = 0;
		uint32_t nWidth = 0;
		uint32_t nStep = 0;
		bool bTerminate = false;
	};

	// Each active lane alternates between a metadata group and one candidate.
	// Prefetch before suspending the lane so independent queries can make progress.
	template <bool COMPACT, SIRHashProbePolicy PROBE, typename Match>
	static bool step_batch_lane( BatchLane& rLane, uint32_t iQuery, uint32_t& iResult, const Match& rMatch )
	{
		GroupCursor& rCursor = rLane.cursor;
		const uint32_t nMask = rCursor.nCapacity - 1;
		if ( rLane.nCandidates != 0 ) {
			const uint32_t iSlot = ( rCursor.iBucket + SIRBitOps::firstBit( rLane.nCandidates ) ) & nMask;
			if ( rMatch.matches( iQuery, iSlot ) ) {
				iResult = iSlot;
				return true;
			}
			rLane.nCandidates &= rLane.nCandidates - 1;
		} else if ( rLane.nWidth == 0 ) {
			const uint32_t nRemaining = rCursor.nCapacity - rCursor.nProbed;
			uint32_t nWidth = group_length<COMPACT>( rCursor.iBucket, rCursor.nCapacity, nRemaining );
			if ( nWidth > 16 ) {
				nWidth = 16;
			}
			if constexpr ( !COMPACT ) {
				if ( rCursor.nCapacity >= 16 && nRemaining >= 16 ) {
					nWidth = 16;
				}
			}
			ProbeMasks masks;
			if constexpr ( !COMPACT ) {
				if ( nWidth == 16 ) {
					masks = compare16( rCursor.pControl + rCursor.iBucket, rCursor.nFingerprint );
				} else {
					masks = { control_match_mask<false>( rCursor.pControl, rCursor.iBucket, nWidth, rCursor.nFingerprint ),
						control_match_mask<false>( rCursor.pControl, rCursor.iBucket, nWidth, EMPTY ) };
				}
			} else {
				masks = { control_match_mask<true>( rCursor.pControl, rCursor.iBucket, nWidth, rCursor.nFingerprint ),
					control_match_mask<true>( rCursor.pControl, rCursor.iBucket, nWidth, EMPTY ) };
			}
			rLane.nWidth = nWidth;
			rLane.nCandidates = masks.nCandidates & before_first_empty( masks.nEmpty );
			rLane.bTerminate = masks.nEmpty != 0;
		}

		if ( rLane.nCandidates != 0 ) {
			const uint32_t iSlot = ( rCursor.iBucket + SIRBitOps::firstBit( rLane.nCandidates ) ) & nMask;
			rMatch.prefetch( iSlot );
			return false;
		}
		rCursor.nProbed += rLane.nWidth;
		if ( rLane.bTerminate || rCursor.nProbed >= rCursor.nCapacity ) {
			iResult = UINT32_MAX;
			return true;
		}
		uint32_t nAdvance = rLane.nWidth;
		if constexpr ( PROBE != SIRHashProbePolicy::Linear ) {
			if ( uses_quadratic<PROBE>( rCursor.nCapacity ) ) {
				rLane.nStep += 16;
				nAdvance = rLane.nStep;
			}
		}
		rCursor.iBucket = ( rCursor.iBucket + nAdvance ) & nMask;
		rLane.nWidth = 0;
		prefetch_bucket<COMPACT>( rCursor.pControl, rCursor.iBucket, rCursor.nCapacity );
		return false;
	}

	template <bool COMPACT, SIRHashProbePolicy PROBE, typename Match>
	static void locate_interleaved( BatchLane *pLanes, uint32_t *pResults, uint32_t nCount, const Match& rMatch )
	{
		SIR_ASSERT( nCount <= INTERLEAVED_WIDTH );
		uint32_t nActive = ( 1u << nCount ) - 1;
		while ( nActive != 0 ) {
			uint32_t nPending = nActive;
			while ( nPending != 0 ) {
				const uint32_t iLane = SIRBitOps::firstBit( nPending );
				if ( step_batch_lane<COMPACT, PROBE>( pLanes[iLane], iLane, pResults[iLane], rMatch ) ) {
					nActive &= ~( 1u << iLane );
				}
				nPending &= nPending - 1;
			}
		}
	}

	// A query projects the stored entry to its key and public result. Both
	// batch schedules share the same prefetch, traversal and output contract.
	template <typename Entry, typename Key, typename Equal, typename KeyOf>
	struct GroupMatch
	{
		const Entry *pEntries;
		const Equal& rEqual;
		const Key& rKey;

		bool operator()( uint32_t iSlot ) const
		{
			return rEqual( KeyOf{}( pEntries[iSlot] ), rKey );
		}
	};

	template <typename Entry, typename Key, typename Equal, typename KeyOf>
	struct BatchMatch
	{
		const Entry *pEntries;
		const Equal& rEqual;
		const Key *pKeys;

		bool matches( uint32_t iQuery, uint32_t iSlot ) const
		{
			return rEqual( KeyOf{}( pEntries[iSlot] ), pKeys[iQuery] );
		}

		void prefetch( uint32_t iSlot ) const noexcept
		{
			prefetch_entry( pEntries, iSlot );
		}

		GroupMatch<Entry, Key, Equal, KeyOf> query( uint32_t iQuery ) const noexcept
		{
			return { pEntries, rEqual, pKeys[iQuery] };
		}
	};

	template <typename Match, typename Hash, typename Result, typename ResultOf>
	struct BatchQuery
	{
		using MatchType = Match;
		using ResultType = Result;
		Match match;
		const Hash& rHash;
		Result *pResults;
		uint32_t nCount;

		Result resolve( uint32_t iSlot ) const
		{
			return iSlot == UINT32_MAX ? Result{} : ResultOf{}( match.pEntries[iSlot] );
		}

		void store( uint32_t iQuery, uint32_t iSlot ) const
		{
			pResults[iQuery] = resolve( iSlot );
		}
	};

	template <bool COMPACT, bool GROUP, SIRHashMixPolicy MIX, SIRHashProbePolicy PROBE, bool INTERLEAVED, typename Query>
	static void locate_batch( const uint8_t *pControl, uint32_t nCapacity, const Query& rQuery )
	{
		constexpr uint32_t HOT_BYTES = sizeof( void * ) == 4 ? 4096u : 8192u;
		constexpr uint32_t MAX_RESIDENT_SLOTS = HOT_BYTES / ( sizeof( *rQuery.match.pEntries ) + 1u );
		if ( nCapacity != 0 && nCapacity <= MAX_RESIDENT_SLOTS ) {
			for ( uint32_t i = 0; i < rQuery.nCount; ++i ) {
				const size_t nMixed = SIRHashMix::mixKey<MIX>( rQuery.rHash, rQuery.match.pKeys[i] );
				const uint32_t iSlot = locate_mixed<COMPACT, GROUP, PROBE>( pControl, nCapacity, nMixed, rQuery.match.query( i ) );
				rQuery.store( i, iSlot );
			}
			return;
		}
		for ( uint32_t iBase = 0; iBase < rQuery.nCount; ) {
			const uint32_t nBatch = rQuery.nCount - iBase < INTERLEAVED_WIDTH ? rQuery.nCount - iBase : INTERLEAVED_WIDTH;
			if ( nCapacity == 0 ) {
				for ( uint32_t i = 0; i < nBatch; ++i ) {
					rQuery.store( iBase + i, UINT32_MAX );
				}
			} else {
				typename Query::MatchType match = rQuery.match;
				match.pKeys += iBase;
				if constexpr ( INTERLEAVED && !COMPACT ) {
					if ( nCapacity > 262144u / ( sizeof( *rQuery.match.pEntries ) + 1u ) ) {
						BatchLane szLanes[INTERLEAVED_WIDTH];
						uint32_t szSlots[INTERLEAVED_WIDTH];
						for ( uint32_t i = 0; i < nBatch; ++i ) {
							const size_t nMixed = SIRHashMix::mixKey<MIX>( rQuery.rHash, match.pKeys[i] );
							szLanes[i].cursor = {
								pControl, nCapacity, static_cast<uint32_t>( nMixed ) & ( nCapacity - 1 ), 0, control_fingerprint<COMPACT, GROUP>( nMixed ) };
							prefetch_bucket<COMPACT>( pControl, nMixed, nCapacity );
						}
						locate_interleaved<COMPACT, PROBE>( szLanes, szSlots, nBatch, match );
						for ( uint32_t i = 0; i < nBatch; ++i ) {
							const uint32_t iSlot = szSlots[i];
							rQuery.store( iBase + i, iSlot );
						}
						iBase += nBatch;
						continue;
					}
				}
				{
					size_t szHashes[INTERLEAVED_WIDTH];
					for ( uint32_t i = 0; i < nBatch; ++i ) {
						szHashes[i] = SIRHashMix::mixKey<MIX>( rQuery.rHash, match.pKeys[i] );
						prefetch_bucket<COMPACT>( pControl, szHashes[i], nCapacity );
					}
					for ( uint32_t i = 0; i < nBatch; ++i ) {
						const uint32_t iSlot = locate_mixed<COMPACT, GROUP, PROBE>( pControl, nCapacity, szHashes[i], match.query( i ) );
						rQuery.store( iBase + i, iSlot );
					}
				}
			}
			iBase += nBatch;
		}
	}

	// Adjacent equivalent keys share a lookup. The caller chooses this path
	// for clustered query streams; the ordinary batch path remains unchanged.
	template <bool COMPACT, bool GROUP, SIRHashMixPolicy MIX, SIRHashProbePolicy PROBE, typename Query>
	static void locate_coalesced_batch( const uint8_t *pControl, uint32_t nCapacity, const Query& rQuery )
	{
		if ( rQuery.nCount == 0 ) {
			return;
		}
		if ( nCapacity == 0 ) {
			for ( uint32_t i = 0; i < rQuery.nCount; ++i ) {
				rQuery.store( i, UINT32_MAX );
			}
			return;
		}
		uint32_t iFirst = 0;
		typename Query::ResultType value = rQuery.resolve(
			locate_mixed<COMPACT, GROUP, PROBE>( pControl, nCapacity, SIRHashMix::mixKey<MIX>( rQuery.rHash, rQuery.match.pKeys[0] ), rQuery.match.query( 0 ) )
		);
		rQuery.pResults[0] = value;
		for ( uint32_t i = 1; i < rQuery.nCount; ++i ) {
			if ( !rQuery.match.rEqual( rQuery.match.pKeys[iFirst], rQuery.match.pKeys[i] ) ) {
				iFirst = i;
				value = rQuery.resolve(
					locate_mixed<COMPACT, GROUP, PROBE>(
						pControl, nCapacity, SIRHashMix::mixKey<MIX>( rQuery.rHash, rQuery.match.pKeys[i] ), rQuery.match.query( i )
					)
				);
			}
			rQuery.pResults[i] = value;
		}
	}

	// Prepared hashes avoid hashing and prefetch bookkeeping for resident queries.
	template <bool COMPACT, bool GROUP, SIRHashProbePolicy PROBE, typename Query>
	static void locate_prepared_batch( const uint8_t *pControl, uint32_t nCapacity, const Query& rQuery, const size_t *pMixed )
	{
		if ( nCapacity == 0 ) {
			for ( uint32_t i = 0; i < rQuery.nCount; ++i ) {
				rQuery.store( i, UINT32_MAX );
			}
			return;
		}
		for ( uint32_t i = 0; i < rQuery.nCount; ++i ) {
			const uint32_t iSlot = locate_mixed<COMPACT, GROUP, PROBE>( pControl, nCapacity, pMixed[i], rQuery.match.query( i ) );
			rQuery.store( i, iSlot );
		}
	}

	template <typename Entry>
	static void prefetch_entry( const Entry *pEntries, uint32_t iSlot ) noexcept
	{
#if defined( __GNUC__ ) || defined( __clang__ )
		__builtin_prefetch( pEntries + iSlot, 0, 1 );
#else
		( void )pEntries;
		( void )iSlot;
#endif
	}

	// Compact controls use four bits: empty=0, tombstone=2, live=8..15.
	// The high bit denotes a live entry; the low three bits filter key comparisons.
	template <bool bCompactControl>
	static uint32_t control_bytes( uint32_t nCapacity ) noexcept
	{
		if constexpr ( bCompactControl ) {
			return nCapacity / 2;
		}
		return nCapacity;
	}

	template <bool bCompactControl>
	static uint8_t control( const uint8_t *pControl, uint32_t iBucket ) noexcept
	{
		if constexpr ( bCompactControl ) {
			return static_cast<uint8_t>( ( pControl[iBucket >> 1] >> ( ( iBucket & 1 ) * 4 ) ) & 15u );
		}
		return pControl[iBucket];
	}

	template <bool bCompactControl>
	static void set_control( uint8_t *pControl, uint32_t iBucket, uint8_t nState ) noexcept
	{
		if constexpr ( bCompactControl ) {
			uint8_t& nByte = pControl[iBucket >> 1];
			uint32_t nShift = ( iBucket & 1 ) * 4;
			nByte = ( uint8_t )( ( nByte & ~( 15u << nShift ) ) | ( static_cast<uint32_t>( nState ) << nShift ) );
		} else {
			pControl[iBucket] = nState;
		}
	}

	// Control-byte group comparisons use SIMD for the one-byte representation.
	// Compact controls are decoded from nibbles.
	template <bool bCompactControl>
	static uint32_t control_match_mask( const uint8_t *pControl, uint32_t iBucket, uint32_t nValid, uint8_t nState ) noexcept
	{
		if ( pControl == nullptr || nValid == 0 || nValid > 32 ) {
			return 0;
		}
		if constexpr ( bCompactControl ) {
			return compact_masks<false>( pControl, iBucket, nValid, nState );
		}
		return SIRSIMD::getKernels().matchMask( pControl + iBucket, nValid, nState );
	}

	// The first speculative group is one native vector register: SSE2 uses
	// sixteen slots and AVX2 processes thirty-two in one metadata load.
	static uint32_t fast_group_width( void ) noexcept
	{
		return SIRSIMD::getKernels().getBackend() == SIRSIMDBackend::AVX2 ? 32 : 16;
	}

	using ProbeMasks = SIRSIMDControlMasks;

	static ProbeMasks compare16( const uint8_t *pControl, uint8_t nFingerprint ) noexcept
	{
		return SIRSIMD::getKernels().compareControl( pControl, 16, nFingerprint );
	}

	// Scan only contiguous in-bounds groups, including unaligned compact controls.
	template <bool bCompactControl>
	static uint32_t group_length( uint32_t iBucket, uint32_t nCapacity, uint32_t nRemaining ) noexcept
	{
		uint32_t nLength = nCapacity - iBucket;
		nLength = nLength < nRemaining ? nLength : nRemaining;
		nLength = nLength < 32 ? nLength : 32;

		return nLength;
	}

	template <bool bCompactControl, bool bFingerprint = false>
	static uint32_t occupied_mask( const uint8_t *pControl, uint32_t iBucket, uint32_t nValid ) noexcept
	{
		if constexpr ( bCompactControl ) {
			return compact_masks<true>( pControl, iBucket, nValid, 0 );
		} else if constexpr ( bFingerprint ) {
			return SIRSIMD::getKernels().highMask( pControl + iBucket, nValid );
		}
		return control_match_mask<bCompactControl>( pControl, iBucket, nValid, OCCUPIED );
	}

	// Fingerprints, tombstones and EMPTY are disjoint. Inclusive termination
	// masks retain all candidates when no empty slot is present.

	static SIR_FORCEINLINE uint32_t candidates_before_empty( const ProbeMasks& rMasks ) noexcept
	{
		SIR_ASSERT( ( rMasks.nCandidates & rMasks.nEmpty ) == 0 );
		return rMasks.nCandidates & SIRBitOps::maskThroughFirstSet( rMasks.nEmpty );
	}

	static uint32_t before_first_empty( uint32_t nEmpty ) noexcept
	{
		return ( nEmpty & ( 0u - nEmpty ) ) - 1u;
	}

	// Rehash destinations contain no live tombstones; handle either state for
	// callers that reuse this operation after an ordinary insertion probe.
	template <bool bCompactControl, bool bGroupProbe>
	static SIR_FORCEINLINE uint32_t first_vacancy_table( const uint8_t *pControl, uint32_t iBucket, uint32_t nCapacity ) noexcept
	{
		const uint32_t nMask = nCapacity - 1;
		const uint8_t nState = control<bCompactControl>( pControl, iBucket );
		if ( nState == EMPTY || nState == DELETED ) {
			return iBucket;
		}
		iBucket = ( iBucket + 1 ) & nMask;
#if defined( __x86_64__ ) || defined( _M_X64 )
		if constexpr ( bCompactControl ) {
			if ( nCapacity >= 16 ) {
				uint32_t iBase = iBucket & ~15u;
				uint64_t nValid = UINT64_MAX << ( ( iBucket & 15u ) * 4u );
				for ( uint32_t iGroup = 0; iGroup <= nCapacity / 16; ++iGroup ) {
					uint64_t nPacked;
					memcpy( &nPacked, pControl + iBase / 2, sizeof( nPacked ) );
					const uint64_t nVacant = ~nPacked & UINT64_C( 0x8888888888888888 ) & nValid;
					if ( nVacant != 0 ) {
						return iBase + SIRBitOps::firstBit( nVacant ) / 4;
					}
					iBase = ( iBase + 16 ) & nMask;
					nValid = UINT64_MAX;
				}
				return UINT32_MAX;
			}
		}
#endif
		if constexpr ( !bCompactControl && bGroupProbe ) {
			if ( nCapacity >= 16 ) {
				for ( uint32_t iProbe = 0; iProbe < nCapacity; iProbe += 16 ) {
					const uint8_t *pGroup = pControl + iBucket;
					const uint32_t nVacant = ~SIRSIMD::getKernels().highMask( pGroup, 16 ) & 0xffffu;
					if ( nVacant != 0 ) {
						return ( iBucket + SIRBitOps::firstBit( nVacant ) ) & nMask;
					}
					iBucket = ( iBucket + 16 ) & nMask;
				}
				return UINT32_MAX;
			}
		}
		for ( uint32_t iProbe = 1; iProbe < nCapacity; ++iProbe ) {
			const uint8_t nNext = control<bCompactControl>( pControl, iBucket );
			if ( nNext == EMPTY || nNext == DELETED ) {
				return iBucket;
			}
			iBucket = ( iBucket + 1 ) & nMask;
		}
		return UINT32_MAX;
	}

	struct IterationMask
	{
		uint32_t iGroupBase = UINT32_MAX;
		uint32_t nGroupMask = 0;
	};

	template <bool COMPACT, bool GROUP>
	static void skip_vacant( const uint8_t *pControl, uint32_t nCapacity, uint32_t& iSlot, IterationMask& rMask ) noexcept
	{
		while ( iSlot < nCapacity ) {
			const uint32_t iGroupBase = iSlot & ~uint32_t( 31 );
			const uint32_t nRemaining = nCapacity - iGroupBase;
			const uint32_t nValid = nRemaining < 32 ? nRemaining : 32;
			if ( rMask.iGroupBase != iGroupBase ) {
				rMask.nGroupMask = occupied_mask<COMPACT, GROUP>( pControl, iGroupBase, nValid );
				rMask.iGroupBase = iGroupBase;
			}
			const uint32_t nMatches = rMask.nGroupMask & ( UINT32_MAX << ( iSlot - iGroupBase ) );
			if ( nMatches != 0 ) {
				iSlot = iGroupBase + SIRBitOps::firstBit( nMatches );
				return;
			}
			iSlot = iGroupBase + nValid;
		}
	}

	template <bool COMPACT, bool GROUP, typename T>
	static void clear_table( uint8_t *pControl, T *pEntries, uint32_t nCapacity ) noexcept
	{
		if constexpr ( !std::is_trivially_destructible<T>::value ) {
			for ( uint32_t iBase = 0; iBase < nCapacity; iBase += 32 ) {
				const uint32_t nValid = nCapacity - iBase < 32 ? nCapacity - iBase : 32;
				uint32_t nLive = occupied_mask<COMPACT, GROUP>( pControl, iBase, nValid );
				while ( nLive != 0 ) {
					pEntries[iBase + SIRBitOps::firstBit( nLive )].~T();
					nLive &= nLive - 1;
				}
			}
		}
		if ( pControl != nullptr ) {
			memset( pControl, EMPTY, allocated_control_bytes<COMPACT>( nCapacity ) );
		}
	}

	template <bool COMPACT, bool GROUP, SIRHashProbePolicy PROBE, bool MUTATION = false, typename Match>
	static SIR_FORCEINLINE uint32_t locate_mixed( const uint8_t *pControl, uint32_t nCapacity, size_t nMixed, const Match& rMatch )
	{
		const uint8_t nFingerprint = control_fingerprint<COMPACT, GROUP>( nMixed );
		const GroupCursor cursor{ pControl, nCapacity, static_cast<uint32_t>( nMixed ) & ( nCapacity - 1 ), 0, nFingerprint };
		if constexpr ( PROBE != SIRHashProbePolicy::Linear ) {
			if ( uses_quadratic<PROBE>( nCapacity ) ) {
				return locate_quadratic( cursor, rMatch );
			}
		}
		return locate_table<COMPACT, GROUP, MUTATION>( cursor, rMatch );
	}

	template <typename T>
	struct TablePlane
	{
		uint8_t *pControl;
		T *pEntries;
		uint32_t nCapacity;
	};

	template <bool COMPACT, typename T>
	static bool table_layout( uint32_t nCapacity, size_t *pOffset, size_t *pBytes ) noexcept
	{
		SIRRawStorage::Layout layout;
		if ( !SIRRawStorage::appendPlane<T>( allocated_control_bytes<COMPACT>( nCapacity ), nCapacity, layout ) ) {
			return false;
		}
		*pOffset = layout.nOffset;
		*pBytes = layout.nBytes;
		return true;
	}

	template <bool COMPACT, typename T>
	static bool owns_address( const uint8_t *pControl, uint32_t nCapacity, const void *pAddress ) noexcept
	{
		if ( pControl == nullptr || pAddress == nullptr ) {
			return false;
		}
		size_t nOffset = 0;
		size_t nBytes = 0;
		table_layout<COMPACT, T>( nCapacity, &nOffset, &nBytes );
		const uintptr_t nAddress = reinterpret_cast<uintptr_t>( pAddress );
		const uintptr_t nStart = reinterpret_cast<uintptr_t>( pControl );
		return nAddress >= nStart && nAddress - nStart < nBytes;
	}

	template <bool COMPACT, typename T>
	static bool try_allocate_table( const SIRContainerAllocator *pAllocator, TablePlane<T>& rTable ) noexcept
	{
		size_t nOffset = 0;
		size_t nBytes = 0;
		if ( !table_layout<COMPACT, T>( rTable.nCapacity, &nOffset, &nBytes ) ) {
			return false;
		}
		void *pMemory = nullptr;
		const bool eResult = SIRRawStorage::tryAllocate( pAllocator, nBytes, alignof( T ), &pMemory );
		if ( !eResult ) {
			return eResult;
		}
		rTable.pControl = static_cast<uint8_t *>( pMemory );
		rTable.pEntries = reinterpret_cast<T *>( rTable.pControl + nOffset );
		memset( rTable.pControl, EMPTY, allocated_control_bytes<COMPACT>( rTable.nCapacity ) );
		return true;
	}

	template <bool COMPACT, typename T>
	static void release_table( const SIRContainerAllocator *pAllocator, void *pBlock, uint32_t nCapacity ) noexcept
	{
		if ( pBlock == nullptr ) {
			return;
		}
		size_t nOffset = 0;
		size_t nBytes = 0;
		const bool bValid = table_layout<COMPACT, T>( nCapacity, &nOffset, &nBytes );
		static_cast<void>( bValid );
		SIRRawStorage::deallocate( pAllocator, pBlock, nBytes, alignof( T ) );
	}

	template <
		bool COMPACT,
		bool GROUP,
		SIRHashMixPolicy MIX = SIRHashMixPolicy::MurmurPrefix,
		SIRHashProbePolicy PROBE = SIRHashProbePolicy::Linear,
		typename T,
		typename Hash,
		typename KeyOf>
	static void rehash_entries( const TablePlane<T>& rOld, const TablePlane<T>& rNew, Hash& rHash, const KeyOf& rKeyOf )
	{
		// The first few growth stages fit in a cache line or two. Batching them
		// adds scratch writes and prefetches without hiding any useful latency.
		if ( rOld.nCapacity <= 4096 ) {
			for ( uint32_t iBase = 0; iBase < rOld.nCapacity; iBase += 32 ) {
				const uint32_t nValid = rOld.nCapacity - iBase < 32 ? rOld.nCapacity - iBase : 32;
				uint32_t nLive = occupied_mask<COMPACT, GROUP>( rOld.pControl, iBase, nValid );
				while ( nLive != 0 ) {
					const uint32_t iOld = iBase + SIRBitOps::firstBit( nLive );
					const size_t nMixed = SIRHashMix::mixKey<MIX>( rHash, rKeyOf( rOld.pEntries[iOld] ) );
					const uint32_t iBucket = static_cast<uint32_t>( nMixed ) & ( rNew.nCapacity - 1 );
					const uint32_t iNew = control<COMPACT>( rNew.pControl, iBucket ) == EMPTY
											  ? iBucket
											  : first_vacancy_for<COMPACT, GROUP, PROBE>( rNew.pControl, iBucket, rNew.nCapacity );
					new ( rNew.pEntries + iNew ) T( std::move_if_noexcept( rOld.pEntries[iOld] ) );
					publish_control<COMPACT>( rNew.pControl, iNew, rNew.nCapacity, control_fingerprint<COMPACT, GROUP>( nMixed ) );
					nLive &= nLive - 1;
				}
			}
			return;
		}
		constexpr uint32_t REHASH_WIDTH = 8;
		for ( uint32_t iBase = 0; iBase < rOld.nCapacity; iBase += 32 ) {
			const uint32_t nValid = rOld.nCapacity - iBase < 32 ? rOld.nCapacity - iBase : 32;
			uint32_t nLive = occupied_mask<COMPACT, GROUP>( rOld.pControl, iBase, nValid );
			while ( nLive != 0 ) {
				uint32_t szSlots[REHASH_WIDTH];
				size_t szHashes[REHASH_WIDTH];
				uint32_t nBatch = 0;
				while ( nLive != 0 && nBatch < REHASH_WIDTH ) {
					const uint32_t iOld = iBase + SIRBitOps::firstBit( nLive );
					szSlots[nBatch] = iOld;
					szHashes[nBatch] = SIRHashMix::mixKey<MIX>( rHash, rKeyOf( rOld.pEntries[iOld] ) );
					prefetch_bucket<COMPACT>( rNew.pControl, szHashes[nBatch], rNew.nCapacity );
					++nBatch;
					nLive &= nLive - 1;
				}
				for ( uint32_t iItem = 0; iItem < nBatch; ++iItem ) {
					const size_t nMixed = szHashes[iItem];
					const uint32_t iNew =
						first_vacancy_for<COMPACT, GROUP, PROBE>( rNew.pControl, static_cast<uint32_t>( nMixed ) & ( rNew.nCapacity - 1 ), rNew.nCapacity );
					new ( rNew.pEntries + iNew ) T( std::move_if_noexcept( rOld.pEntries[szSlots[iItem]] ) );
					publish_control<COMPACT>( rNew.pControl, iNew, rNew.nCapacity, control_fingerprint<COMPACT, GROUP>( nMixed ) );
				}
			}
		}
	}

	template <bool COMPACT, bool GROUP, SIRHashMixPolicy MIX, SIRHashProbePolicy PROBE, typename KeyOf, typename T, typename Hash>
	static bool try_rehash_table( const SIRContainerAllocator *pAllocator, const TablePlane<T>& rOld, TablePlane<T>& rNew, Hash& rHash )
	{
		if ( rNew.pControl == nullptr ) {
			const bool eResult = try_allocate_table<COMPACT>( pAllocator, rNew );
			if ( !eResult ) {
				return eResult;
			}
		}
		rehash_entries<COMPACT, GROUP, MIX, PROBE>( rOld, rNew, rHash, KeyOf{} );
		if constexpr ( !std::is_trivially_destructible<T>::value ) {
			clear_table<COMPACT, GROUP>( rOld.pControl, rOld.pEntries, rOld.nCapacity );
		}
		return true;
	}

	static bool capacity_for_required( uint64_t nRequired, uint32_t *pCapacity ) noexcept
	{
		if ( pCapacity == nullptr ) {
			return false;
		}
		constexpr uint64_t MAX_CAPACITY = UINT64_C( 1 ) << 31;
		if ( nRequired > MAX_CAPACITY ) {
			return false;
		}
		*pCapacity = nRequired <= MIN_CAPACITY ? MIN_CAPACITY : uint32_t( 1 ) << ( SIRBitOps::lastBit( nRequired - 1 ) + 1 );
		return true;
	}

	template <typename Entry>
	static constexpr uint32_t first_insert_capacity( uint32_t nNeeded ) noexcept
	{
		constexpr uint32_t INITIAL = sizeof( Entry ) <= 16 ? 64 : sizeof( Entry ) <= 64 ? 16 : MIN_CAPACITY;
		return nNeeded < INITIAL ? INITIAL : nNeeded;
	}

	template <bool COMPACT = false>
	static bool capacity_for_count( uint32_t nElements, uint32_t *pCapacity ) noexcept
	{
		return capacity_for_required( ( static_cast<uint64_t>( nElements ) * 8 + load_numerator<COMPACT>() - 1 ) / load_numerator<COMPACT>(), pCapacity );
	}

	static uint32_t first_index( size_t nHash, uint32_t nCapacity ) noexcept
	{
		return static_cast<uint32_t>( SIRHashMix::mixHash( nHash ) & ( nCapacity - 1 ) );
	}
};

// Optional small-table storage. Flat containers cannot be moved, so pointers
// into this buffer remain valid until rehash or destruction. The disabled
// specialization is empty and adds no per-object storage.
template <typename Entry, bool COMPACT, uint32_t CAPACITY>
class SIRInlineHashStorage
{
	static_assert( CAPACITY >= SIRHashProbe::MIN_CAPACITY && ( CAPACITY & ( CAPACITY - 1 ) ) == 0, "Inline hash capacity must be a power of two" );
	static_assert( CAPACITY <= 256, "Inline storage is intended for small tables" );
	static constexpr size_t CONTROL_BYTES = COMPACT ? CAPACITY / 2 : CAPACITY + ( CAPACITY >= 16 ? SIRHashProbe::MIRROR_BYTES : 0 );
	static constexpr size_t ENTRY_OFFSET = ( CONTROL_BYTES + alignof( Entry ) - 1 ) & ~( alignof( Entry ) - 1 );
	static constexpr size_t STORAGE_BYTES = ENTRY_OFFSET + size_t( CAPACITY ) * sizeof( Entry );

protected:
	bool initialize_inline( SIRHashProbe::TablePlane<Entry>& rTable, const void *pCurrent ) noexcept
	{
		if ( rTable.nCapacity > CAPACITY || owns_inline( pCurrent ) ) {
			return false;
		}
		rTable.nCapacity = CAPACITY;
		rTable.pControl = m_szStorage;
		rTable.pEntries = reinterpret_cast<Entry *>( m_szStorage + ENTRY_OFFSET );
		memset( rTable.pControl, SIRHashProbe::EMPTY, CONTROL_BYTES );
		return true;
	}

	bool owns_inline( const void *pMemory ) const noexcept
	{
		return pMemory == m_szStorage;
	}

	static constexpr size_t inline_bytes( void ) noexcept
	{
		return STORAGE_BYTES;
	}

private:
	alignas( Entry ) uint8_t m_szStorage[STORAGE_BYTES];
};

template <typename Entry, bool COMPACT>
class SIRInlineHashStorage<Entry, COMPACT, 0>
{
protected:
	bool initialize_inline( SIRHashProbe::TablePlane<Entry>&, const void * ) noexcept
	{
		return false;
	}

	bool owns_inline( const void * ) const noexcept
	{
		return false;
	}

	static constexpr size_t inline_bytes( void ) noexcept
	{
		return 0;
	}
};

// Map and set share one owner for the control and entry planes. Entry policy
// retains the key-only set layout and the map's paired value layout.
template <typename K, typename Entry>
struct SIRHashEntryKey
{
	const K& operator()( const Entry& rEntry ) const noexcept
	{
		return rEntry.first;
	}
};

template <typename K>
struct SIRHashEntryKey<K, K>
{
	const K& operator()( const K& rEntry ) const noexcept
	{
		return rEntry;
	}
};

template <
	typename Owner,
	typename K,
	typename Entry,
	typename Hash,
	typename Equal,
	bool COMPACT,
	bool GROUP,
	uint32_t INLINE,
	SIRHashMixPolicy MIX,
	SIRHashProbePolicy PROBE>
class SIRFlatHashStorage : protected SIRInlineHashStorage<Entry, COMPACT, INLINE>
{
protected:
	using RehashKey = SIRHashEntryKey<K, Entry>;
	using GroupMatch = SIRHashProbe::GroupMatch<Entry, K, Equal, RehashKey>;
	uint8_t *m_pControl = nullptr;
	Entry *m_pEntries = nullptr;
	uint32_t m_nSize = 0;
	uint32_t m_nCapacity = 0;
	uint32_t m_nDeleted = 0;
	Hash m_hash;
	Equal m_equal;
	const SIRContainerAllocator *m_pAllocator;

	SIRFlatHashStorage( const SIRContainerAllocator *pAllocator, Hash&& hash, Equal&& equal )
		: m_hash( std::move( hash ) ),
		  m_equal( std::move( equal ) ),
		  m_pAllocator( pAllocator )
	{
	}

	Owner& owner() noexcept
	{
		return static_cast<Owner&>( *this );
	}

	void free_table( void *pBlock, uint32_t nCapacity ) const noexcept
	{
		if ( !this->owns_inline( pBlock ) ) {
			SIRHashProbe::release_table<COMPACT, Entry>( m_pAllocator, pBlock, nCapacity );
		}
	}

	bool owns_address( const void *pAddress ) const noexcept
	{
		return SIRHashProbe::owns_address<COMPACT, Entry>( m_pControl, m_nCapacity, pAddress );
	}

	template <bool MUTATION = false>
	uint32_t locate( const K& rKey ) const
	{
		return m_nCapacity == 0 ? UINT32_MAX : locate_mixed<MUTATION>( rKey, mixed_hash( rKey ) );
	}

	template <bool MUTATION = false>
	uint32_t locate_mixed( const K& rKey, size_t nMixed ) const
	{
		return SIRHashProbe::locate_mixed<COMPACT, GROUP, PROBE, MUTATION>( m_pControl, m_nCapacity, nMixed, GroupMatch{ m_pEntries, m_equal, rKey } );
	}

	bool rehash( uint32_t nCapacity )
	{
		SIRHashProbe::TablePlane<Entry> table{ nullptr, nullptr, nCapacity };
		( void )this->initialize_inline( table, m_pControl );
		const bool eResult =
			SIRHashProbe::try_rehash_table<COMPACT, GROUP, MIX, PROBE, RehashKey>( m_pAllocator, { m_pControl, m_pEntries, m_nCapacity }, table, m_hash );
		if ( !eResult ) {
			return eResult;
		}
		m_nDeleted = 0;
		owner().on_table_mutation();
		free_table( m_pControl, m_nCapacity );
		m_pControl = table.pControl;
		m_pEntries = table.pEntries;
		m_nCapacity = table.nCapacity;
		return true;
	}

	bool erase_slot( uint32_t iSlot )
	{
		if ( iSlot == UINT32_MAX ) {
			return false;
		}
		m_pEntries[iSlot].~Entry();
		owner().on_table_mutation();
		m_nDeleted += SIRHashProbe::erase_control<COMPACT, PROBE>( m_pControl, iSlot, m_nCapacity );
		--m_nSize;
		return true;
	}

	struct InsertPosition
	{
		size_t nMixed;
		uint32_t iBucket = UINT32_MAX;
		uint32_t iDeleted = UINT32_MAX;
		uint8_t nFingerprint;
	};

	bool probe_position( const K& rKey, InsertPosition& rPosition ) const
	{
		if ( m_nCapacity == 0 ) {
			return false;
		}
		SIRHashProbe::GroupCursor cursor{ m_pControl, m_nCapacity, static_cast<uint32_t>( rPosition.nMixed ) & ( m_nCapacity - 1 ), 0, rPosition.nFingerprint };
		const bool bFound = SIRHashProbe::probe_insert<COMPACT, GROUP, PROBE>( cursor, rPosition.iDeleted, GroupMatch{ m_pEntries, m_equal, rKey } );
		rPosition.iBucket = cursor.iBucket;
		return bFound;
	}

	void publish_slot( const InsertPosition& rPosition ) noexcept
	{
		const uint32_t iSlot = rPosition.iDeleted == UINT32_MAX ? rPosition.iBucket : rPosition.iDeleted;
		m_nDeleted -= ( rPosition.iDeleted != UINT32_MAX );
		SIRHashProbe::publish_control<COMPACT>( m_pControl, iSlot, m_nCapacity, rPosition.nFingerprint );
		++m_nSize;
		owner().on_table_mutation();
	}

	bool insertion_capacity( uint32_t& nNeeded, uint32_t& nCapacity ) const noexcept
	{
		const bool eResult = SIRHashProbe::capacity_for_count<COMPACT>( m_nSize + 1, &nNeeded );
		if ( !eResult ) {
			return eResult;
		}
		nCapacity = nNeeded > m_nCapacity ? nNeeded : m_nCapacity;
		if ( m_nCapacity == 0 && INLINE == 0 ) {
			nCapacity = SIRHashProbe::first_insert_capacity<Entry>( nCapacity );
		}
		return eResult;
	}

	bool rebuild_for_insert( uint32_t nNeeded, uint32_t nCapacity )
	{
		bool eResult = rehash( nCapacity );
		if ( !eResult && m_nCapacity == 0 && nCapacity != nNeeded ) {
			eResult = rehash( nNeeded );
		}
		return eResult;
	}

	template <bool Reserved = false>
	bool migrate_to( Owner& rDestination, uint32_t& iCursor, uint32_t nBudget )
	{
		if ( &rDestination == &owner() || iCursor > m_nCapacity ) {
			return false;
		}
		const uint32_t iEnd = iCursor + ( nBudget < m_nCapacity - iCursor ? nBudget : m_nCapacity - iCursor );
		while ( iCursor < iEnd ) {
			const uint32_t nRemaining = iEnd - iCursor;
			const uint32_t nGroup = nRemaining < 32 ? nRemaining : 32;
			const uint32_t nLive = SIRHashProbe::occupied_mask<COMPACT, GROUP>( m_pControl, iCursor, nGroup );
			if ( nLive == 0 ) {
				iCursor += nGroup;
				continue;
			}
			iCursor += SIRBitOps::firstBit32( nLive );
			bool bInserted = false;
			const bool eResult = rDestination.template migrate_entry<Reserved>( m_pEntries[iCursor], &bInserted );
			if ( !eResult ) {
				return eResult;
			}
			if ( !bInserted ) {
				return false;
			}
			erase_slot( iCursor++ );
		}
		return true;
	}

public:
	using size_type = uint32_t;

	uint32_t size() const noexcept
	{
		return m_nSize;
	}

	uint32_t capacity() const noexcept
	{
		return m_nCapacity;
	}

	bool empty() const noexcept
	{
		return m_nSize == 0;
	}

	float load_factor() const noexcept
	{
		return m_nCapacity == 0 ? 0.0f : static_cast<float>( m_nSize ) / m_nCapacity;
	}

	size_type count( const K& rKey ) const
	{
		return contains( rKey ) ? 1 : 0;
	}

	bool contains( const K& rKey ) const
	{
		return locate( rKey ) != UINT32_MAX;
	}

	size_t mixed_hash( const K& rKey ) const
	{
		return SIRHashMix::mixKey<MIX, K>( m_hash, rKey );
	}

	SIRContainerFootprint footprint() const noexcept
	{
		size_t nOffset = 0, nBytes = 0;
		if ( m_nCapacity != 0 ) {
			SIRHashProbe::table_layout<COMPACT, Entry>( m_nCapacity, &nOffset, &nBytes );
		}
		return { this->inline_bytes(), this->owns_inline( m_pControl ) ? 0 : nBytes, 0, 0, static_cast<uint64_t>( m_nSize * sizeof( Entry ) ) };
	}

	bool reserve( uint32_t nElements )
	{
		if ( nElements <= m_nSize ) {
			return true;
		}
		uint32_t nRequired = 0;
		const bool eResult = SIRHashProbe::capacity_for_count<COMPACT>( nElements, &nRequired );
		if ( !eResult ) {
			return eResult;
		}
		return nRequired <= m_nCapacity ? true : rehash( nRequired );
	}

	bool shrink_to_fit()
	{
		if ( m_nSize == 0 ) {
			clear();
			free_table( m_pControl, m_nCapacity );
			m_pControl = nullptr;
			m_pEntries = nullptr;
			m_nCapacity = 0;
			return true;
		}
		uint32_t nRequired = 0;
		const bool eResult = SIRHashProbe::capacity_for_count<COMPACT>( m_nSize, &nRequired );
		if ( !eResult ) {
			return eResult;
		}
		if ( m_nDeleted == 0 && ( nRequired == m_nCapacity || this->owns_inline( m_pControl ) ) ) {
			return true;
		}
		return rehash( nRequired );
	}

	void clear() noexcept
	{
		SIRHashProbe::clear_table<COMPACT, GROUP>( m_pControl, m_pEntries, m_nCapacity );
		m_nSize = m_nDeleted = 0;
		owner().on_table_mutation();
	}
};

// Shared capacity policy for the narrow integer hash tables.
class SIRIntegerHashCapacity final
{
public:
	static uint32_t reserve_slots( uint32_t nCount, uint32_t nMinimum ) noexcept
	{
		if ( nCount > ( 1u << 29 ) ) {
			return 0;
		}
		while ( nMinimum / 2 < nCount ) {
			nMinimum <<= 1;
		}
		return nMinimum;
	}

	static uint32_t growth_slots( uint32_t nOld, uint32_t nSize, uint32_t nMinimum ) noexcept
	{
		if ( nOld >= ( 1u << 30 ) && nSize >= nOld / 2 ) {
			return 0;
		}
		return !nOld ? nMinimum : nSize >= nOld / 2 ? nOld * 2 : nOld;
	}
};

#endif // __SIR_HASHPROBE_H__
