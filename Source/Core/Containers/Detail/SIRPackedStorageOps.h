// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_SEGMENTEDOPS_H__
#define __SIR_SEGMENTEDOPS_H__

#include <Core/Algorithms/SIRBitOps.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <stdint.h>

class SIRSegmentedOps final
{
public:
	template <uint32_t EXTENT>
	static constexpr uint32_t block_index( uint32_t iIndex ) noexcept
	{
		static_assert( EXTENT != 0, "Empty block extent" );
		return iIndex / EXTENT;
	}

	template <uint32_t EXTENT>
	static constexpr uint32_t block_offset( uint32_t iIndex ) noexcept
	{
		static_assert( EXTENT != 0, "Empty block extent" );
		return iIndex % EXTENT;
	}

	static constexpr uint32_t run_length( uint32_t nRemaining, uint32_t nAvailable ) noexcept
	{
		return nRemaining < nAvailable ? nRemaining : nAvailable;
	}

	struct SplitRun
	{
		uint32_t nFirst;
		uint32_t nSecond;
	};

	// Preconditions: iStart <= capacity, count <= capacity. For zero count,
	// neither span needs to denote allocated storage.
	static constexpr SplitRun split_run( uint32_t nCapacity, uint32_t iStart, uint32_t nCount ) noexcept
	{
		const uint32_t nFirst = run_length( nCount, nCapacity - iStart );
		return { nFirst, nCount - nFirst };
	}

	template <typename T, typename Visitor>
	static void visit_run( T *pData, uint32_t nCount, Visitor& rVisitor )
	{
		for ( uint32_t i = 0; i < nCount; ++i ) {
			rVisitor( pData[i] );
		}
	}
};
#endif // __SIR_SEGMENTEDOPS_H__

#ifndef __SIRPACKEDMEMORYOPS_H__
#define __SIRPACKEDMEMORYOPS_H__

#include <Core/Containers/Detail/SIRBitWords.h>

class SIRPackedMemoryOps final
{
public:
	template <typename Before>
	static uint32_t lower_bound_word( uint64_t nOccupied, uint32_t iWordBase, uint32_t iEnd, const Before& rBefore )
	{
		if ( nOccupied == UINT64_MAX ) {
			uint32_t iFirst = iWordBase;
			uint32_t nCount = 64;
			while ( nCount != 0 ) {
				const uint32_t nHalf = nCount / 2;
				const uint32_t iMid = iFirst + nHalf;
				if ( rBefore( iMid ) ) {
					iFirst = iMid + 1;
					nCount -= nHalf + 1;
				} else {
					nCount = nHalf;
				}
			}
			return iFirst;
		}
		SIRSIMDKernelTable& rKernels = SIRSIMD::getBitManipulationKernels();
		if ( rKernels.getBackend() != SIRSIMDBackend::BMI2 ) {
			while ( nOccupied != 0 ) {
				const uint32_t iSlot = iWordBase + SIRBitOps::firstBit( nOccupied );
				if ( !rBefore( iSlot ) ) {
					return iSlot;
				}
				nOccupied &= nOccupied - 1;
			}
			return iEnd;
		}
		uint32_t iRank = 0;
		uint32_t nCount = SIRBitOps::nativeCount( nOccupied );
		const uint32_t nTotal = nCount;
		while ( nCount != 0 ) {
			const uint32_t nHalf = nCount / 2;
			const uint32_t iMid = iRank + nHalf;
			const uint32_t iSlot = iWordBase + rKernels.selectSetBit( nOccupied, iMid );
			if ( rBefore( iSlot ) ) {
				iRank = iMid + 1;
				nCount -= nHalf + 1;
			} else {
				nCount = nHalf;
			}
		}
		return iRank == nTotal ? iEnd : iWordBase + rKernels.selectSetBit( nOccupied, iRank );
	}

	// Resolve an arbitrary subrange within a single occupancy word. Unlike
	// a physical binary search, this never visits unconstructed gap slots.
	template <typename Slots, typename Before>
	static uint32_t lower_bound_single_word( const Slots& rSlots, uint32_t iFirst, uint32_t iEnd, const Before& rBefore )
	{
		if ( iFirst == iEnd ) {
			return iEnd;
		}
		const uint32_t iWord = iFirst >> 6;
		const uint32_t iBase = iWord << 6;
		const uint64_t nMask = ( UINT64_MAX << ( iFirst & 63u ) ) & ( UINT64_MAX >> ( 63u - ( ( iEnd - 1 ) & 63u ) ) );
		return lower_bound_word( rSlots.occupied()[iWord] & nMask, iBase, iEnd, rBefore );
	}

	template <bool PREVIOUS_FIRST, typename Slots, typename Before>
	static uint32_t lower_bound_range( const Slots& rSlots, uint32_t iLo, uint32_t iHi, const Before& rBefore )
	{
		while ( iLo < iHi ) {
			const uint32_t iMid = iLo + ( iHi - iLo ) / 2;
			uint32_t iProbe = iMid;
			if constexpr ( PREVIOUS_FIRST ) {
				if ( !rSlots.has_value( iMid ) ) {
					iProbe = SIRBitWords::find_previous( rSlots.occupied(), iLo, iMid, true );
					if ( iProbe == UINT32_MAX ) {
						iProbe = SIRBitWords::find_next( rSlots.occupied(), iMid + 1, iHi, true );
						if ( iProbe == iHi ) {
							return iLo;
						}
					}
				}
			} else {
				iProbe = rSlots.next_occupied( iMid );
				if ( iProbe >= iHi ) {
					iHi = iMid;
					continue;
				}
			}
			const bool bBefore = rBefore( iProbe );
			iLo = bBefore ? iProbe + 1 : iLo;
			iHi = bBefore ? iHi : iProbe;
		}
		return iLo;
	}

	template <typename Before>
	static uint32_t lower_bound_gap_word( uint64_t nOccupied, uint32_t iWordBase, uint32_t iEnd, const Before& rBefore )
	{
		const uint32_t iGreater = lower_bound_word( nOccupied, iWordBase, iEnd, rBefore );
		const uint32_t nBelow = iGreater - iWordBase;
		if ( nBelow == 0 ) {
			return iWordBase;
		}
		const uint64_t nBelowMask = nBelow == 64 ? UINT64_MAX : ( uint64_t( 1 ) << nBelow ) - 1;
		const uint64_t nPrevious = nOccupied & nBelowMask;
		return nPrevious == 0 ? iWordBase : iWordBase + SIRBitOps::lastBit( nPrevious ) + 1;
	}

	struct Gap
	{
		uint32_t iLeft;
		uint32_t iRight;
		bool bUseLeft;
	};

	struct ChangedRange
	{
		uint32_t iFirst;
		uint32_t iLast;
	};

	// Bounded local density repair before opening a distant gap. The smallest
	// ancestor window with 25% slack is redistributed with the incoming entry
	// included. Outside slots and their logical order remain untouched.
	struct LocalInsert
	{
		uint32_t iTarget;
		uint32_t iVacant;
		ChangedRange range;
	};

	static constexpr bool needs_local_repair( const LocalInsert& rInsert ) noexcept
	{
		const uint32_t nDistance = rInsert.iTarget > rInsert.iVacant ? rInsert.iTarget - rInsert.iVacant : rInsert.iVacant - rInsert.iTarget;
		return nDistance >= 64;
	}

	template <bool CACHE_KEYS, typename KeyOf, typename Slots, typename Keys, typename Entry>
#if defined( __GNUC__ ) || defined( __clang__ )
	__attribute__( ( noinline, cold ) )
#endif
	static bool try_insert_local( Slots& rSlots, Keys& rKeys, Entry& rEntry, LocalInsert& rInsert ) noexcept
	{
		constexpr uint32_t MIN_WINDOW = 128;
		constexpr uint32_t MAX_WINDOW = 1024;
		if ( !needs_local_repair( rInsert ) ) {
			return false;
		}
		const uint32_t nCapacity = rSlots.size();
		const uint32_t iAnchor = rInsert.iTarget == nCapacity ? nCapacity - 1 : rInsert.iTarget;
		for ( uint32_t nWindow = MIN_WINDOW; nWindow <= MAX_WINDOW; nWindow *= 2 ) {
			const uint32_t iBegin = iAnchor & ~( nWindow - 1 );
			const uint32_t nExtent = SIRSegmentedOps::run_length( nWindow, nCapacity - iBegin );
			if ( nExtent < MIN_WINDOW ) {
				continue;
			}
			const uint32_t iEnd = iBegin + nExtent;
			const uint32_t nCount = count_occupied( rSlots.occupied(), iBegin, iEnd );
			if ( nCount + 1 > nExtent - nExtent / 4 ) {
				continue;
			}
			const uint32_t nBefore = count_occupied( rSlots.occupied(), iBegin, rInsert.iTarget );
			uint32_t iWrite = iBegin;
			for ( uint32_t iSlot = rSlots.next_occupied( iBegin ); iSlot < iEnd; ) {
				const uint32_t iNext = rSlots.next_occupied( iSlot + 1 );
				move_occupied<CACHE_KEYS>( rSlots, rKeys, iSlot, iWrite );
				++iWrite;
				iSlot = iNext;
			}
			for ( uint32_t nRemaining = nCount + 1; nRemaining != 0; --nRemaining ) {
				const uint32_t iRank = nRemaining - 1;
				const uint32_t iDestination = iBegin + iRank * nExtent / ( nCount + 1 );
				if ( iRank == nBefore ) {
					rSlots.construct_at( iDestination, std::move( rEntry ) );
					if constexpr ( CACHE_KEYS ) {
						rKeys.set( iDestination, KeyOf{}( rSlots[iDestination] ) );
					}
					rSlots.mark_occupied( iDestination );
				} else {
					const uint32_t iSource = iBegin + iRank - ( iRank > nBefore ? 1 : 0 );
					move_occupied<CACHE_KEYS>( rSlots, rKeys, iSource, iDestination );
				}
			}
			rInsert.range = { iBegin, iEnd - 1 };
			return true;
		}
		return false;
	}

	template <bool CACHE_KEYS, typename Slots, typename Keys>
	static uint32_t open_gap( Slots& rSlots, Keys& rKeys, uint32_t iTarget, const Gap& rGap )
	{
		if ( rGap.bUseLeft ) {
			rSlots.shift_left( rGap.iLeft, iTarget - 1 );
			if constexpr ( CACHE_KEYS ) {
				rKeys.shift_left( rGap.iLeft, iTarget - 1 );
			}
			return iTarget - 1;
		}
		rSlots.shift_right( iTarget, rGap.iRight );
		if constexpr ( CACHE_KEYS ) {
			rKeys.shift_right( iTarget, rGap.iRight );
		}
		return iTarget;
	}

	template <uint32_t RUN_SIZE, bool CACHE_KEYS, typename T, typename Slots, typename Keys, typename KeyOf>
	static void distribute( Slots& rSlots, Keys& rKeys, const T *pData, uint32_t nCount, const KeyOf& rKeyOf )
	{
		for ( uint32_t iIndex = 0; iIndex < nCount; ) {
			const uint32_t nRun = SIRSegmentedOps::run_length( nCount - iIndex, RUN_SIZE );
			rSlots.construct_range( iIndex * 2, pData + iIndex, nRun );
			if constexpr ( CACHE_KEYS ) {
				for ( uint32_t iKey = 0; iKey < nRun; ++iKey ) {
					rKeys.set( iIndex * 2 + iKey, rKeyOf( pData[iIndex + iKey] ) );
				}
			}
			iIndex += nRun;
		}
	}

	template <bool bPreferLeftOnTie>
	static Gap nearest_gap( const uint64_t *pOccupied, uint32_t iTarget, uint32_t nCapacity ) noexcept
	{
		const uint32_t iLeft = SIRBitWords::find_previous( pOccupied, 0, iTarget, false );
		const uint32_t iRight = SIRBitWords::find_next( pOccupied, iTarget, nCapacity, false );
		const bool bUseLeft =
			iLeft != UINT32_MAX &&
			( iRight == nCapacity || ( bPreferLeftOnTie ? iTarget - iLeft - 1 <= iRight - iTarget : iTarget - iLeft - 1 < iRight - iTarget ) );
		return { iLeft, iRight, bUseLeft };
	}

private:
	// iBegin is word-aligned. The final partial word is masked exactly.
	static uint32_t count_occupied( const uint64_t *pWords, uint32_t iBegin, uint32_t iEnd ) noexcept
	{
		if ( iBegin >= iEnd ) {
			return 0;
		}
		uint32_t nCount = 0;
		const uint32_t iLastWord = iEnd / 64;
		const uint32_t nWords = iLastWord - iBegin / 64;
		if ( nWords != 0 ) {
			nCount = static_cast<uint32_t>( SIRSIMD::getCountKernels( nWords ).countBits( pWords + iBegin / 64, nWords ) );
		}
		if ( iEnd % 64 != 0 ) {
			nCount += SIRBitOps::nativeCount( pWords[iLastWord] & SIRBitWords::mask_tail( iEnd % 64 ) );
		}
		return nCount;
	}

	template <bool CACHE_KEYS, typename Slots, typename Keys>
	static void move_occupied( Slots& rSlots, Keys& rKeys, uint32_t iSource, uint32_t iDestination ) noexcept
	{
		if ( iSource == iDestination ) {
			return;
		}
		SIR_ASSERT( rSlots.has_value( iSource ) && !rSlots.has_value( iDestination ) );
		rSlots.construct_at( iDestination, std::move( rSlots[iSource] ) );
		if constexpr ( CACHE_KEYS ) {
			rKeys.set( iDestination, rKeys[iSource] );
		}
		rSlots.destroy_at( iSource );
		rSlots.clear_occupied( iSource );
		rSlots.mark_occupied( iDestination );
	}
};
#endif // __SIRPACKEDMEMORYOPS_H__

#ifndef __SIR_SPARSESLOTSTORAGE_H__
#define __SIR_SPARSESLOTSTORAGE_H__

#include <Core/Containers/Detail/SIRSequenceOps.h>
#include <Core/Containers/Detail/SIRBitWords.h>
#include <Core/Containers/Sequences/SIRVector.h>

// Raw sparse object storage. Occupancy is the single lifetime authority.
template <typename Entry>
class SIRSparseSlotStorage
{
public:
	explicit SIRSparseSlotStorage( const SIRContainerAllocator *pAllocator ) noexcept
		: m_pAllocator( pAllocator ),
		  m_occupied( pAllocator ),
		  m_summary( pAllocator )
	{
	}

	~SIRSparseSlotStorage( void ) noexcept
	{
		clear();
	}

	SIRSparseSlotStorage( SIRSparseSlotStorage&& rOther ) noexcept
		: m_pAllocator( rOther.m_pAllocator ),
		  m_pData( rOther.m_pData ),
		  m_nCapacity( rOther.m_nCapacity ),
		  m_occupied( std::move( rOther.m_occupied ) ),
		  m_summary( std::move( rOther.m_summary ) )
	{
		rOther.m_pData = nullptr;
		rOther.m_nCapacity = 0;
	}

	SIRSparseSlotStorage( const SIRSparseSlotStorage& ) = delete;
	SIRSparseSlotStorage& operator=( const SIRSparseSlotStorage& ) = delete;

	SIRSparseSlotStorage& operator=( SIRSparseSlotStorage&& rOther ) noexcept
	{
		if ( this == &rOther ) {
			return *this;
		}
		clear();
		m_pAllocator = rOther.m_pAllocator;
		m_pData = rOther.m_pData;
		m_nCapacity = rOther.m_nCapacity;
		m_occupied = std::move( rOther.m_occupied );
		m_summary = std::move( rOther.m_summary );
		rOther.m_pData = nullptr;
		rOther.m_nCapacity = 0;
		return *this;
	}

	bool resize( uint32_t nCapacity )
	{
		SIR_ASSERT( m_pData == nullptr );
		size_t nBytes = 0;
		if ( !SIRArithmeticOps::checkedMultiply( nCapacity, sizeof( Entry ), &nBytes ) ) {
			return false;
		}
		bool eResult = m_occupied.resize( word_count( nCapacity ) );
		if ( !eResult ) {
			return eResult;
		}
		void *pMemory = nullptr;
		eResult = m_summary.resize( word_count( word_count( nCapacity ) ) );
		if ( !eResult ) {
			return eResult;
		}
		eResult = SIRRawStorage::tryAllocate( m_pAllocator, nBytes, alignof( Entry ), &pMemory );
		if ( !eResult ) {
			return eResult;
		}
		m_pData = static_cast<Entry *>( pMemory );
		m_nCapacity = nCapacity;
		return true;
	}

	uint32_t size( void ) const noexcept
	{
		return m_nCapacity;
	}

	Entry *data( void ) noexcept
	{
		return m_pData;
	}

	const Entry *data( void ) const noexcept
	{
		return m_pData;
	}

	uint64_t *occupied( void ) noexcept
	{
		return m_occupied.data();
	}

	const uint64_t *occupied( void ) const noexcept
	{
		return m_occupied.data();
	}

	const uint64_t *summary( void ) const noexcept
	{
		return m_summary.data();
	}

	void mark_occupied( uint32_t iSlot ) noexcept
	{
		const uint32_t iWord = iSlot / 64;
		SIRBitWords::mark( m_occupied.data(), iSlot );
		SIRBitWords::mark( m_summary.data(), iWord );
	}

	void construct_range( uint32_t iSlot, const Entry *pEntries, uint32_t nCount )
	{
		SIR_ASSERT( iSlot <= m_nCapacity && nCount <= m_nCapacity - iSlot );
		if ( nCount == 0 ) {
			return;
		}
		if constexpr ( std::is_nothrow_copy_constructible<Entry>::value ) {
			SIRLifetimeOps<Entry>::copy_construct_range( m_pData + iSlot, pEntries, nCount );
			mark_range( iSlot, nCount );
		} else {
			for ( uint32_t i = 0; i < nCount; ++i ) {
				construct_at( iSlot + i, pEntries[i] );
				mark_occupied( iSlot + i );
			}
		}
	}

	void mark_range( uint32_t iSlot, uint32_t nCount ) noexcept
	{
		SIRBitWords::mark_range( m_occupied.data(), m_summary.data(), iSlot, nCount );
	}

	uint32_t next_occupied( uint32_t iStart ) const noexcept
	{
		if ( iStart >= m_nCapacity ) {
			return m_nCapacity;
		}
		const uint32_t iWord = iStart / 64;
		const uint64_t nMask = m_occupied[iWord] & ( UINT64_MAX << ( iStart % 64 ) );
		if ( nMask != 0 ) {
			return iWord * 64 + SIRBitWords::first_occupied( nMask );
		}
		const uint32_t iNext = SIRBitWords::find_next( summary(), iWord + 1, m_occupied.size(), true );
		return iNext == m_occupied.size() ? m_nCapacity : iNext * 64 + SIRBitWords::first_occupied( m_occupied[iNext] );
	}

	uint32_t last_occupied( void ) const noexcept
	{
		const uint32_t iWord = SIRBitWords::find_previous( summary(), 0, m_occupied.size(), true );
		return iWord == UINT32_MAX ? UINT32_MAX : iWord * 64 + SIRBitOps::lastBit( m_occupied[iWord] );
	}

	bool has_value( uint32_t iSlot ) const noexcept
	{
		return SIRBitWords::is_occupied( m_occupied.data(), iSlot );
	}

	Entry& operator[]( uint32_t iSlot ) noexcept
	{
		return *std::launder( m_pData + iSlot );
	}

	const Entry& operator[]( uint32_t iSlot ) const noexcept
	{
		return *std::launder( m_pData + iSlot );
	}

	template <typename Arg>
	void construct_at( uint32_t iSlot, Arg&& rEntry )
	{
		SIRLifetimeOps<Entry>::construct( m_pData + iSlot, std::forward<Arg>( rEntry ) );
	}

	void destroy_at( uint32_t iSlot ) noexcept
	{
		SIRLifetimeOps<Entry>::destroy_one( &( *this )[iSlot] );
	}

	void clear_occupied( uint32_t iSlot ) noexcept
	{
		const uint32_t iWord = iSlot / 64;
		SIRBitWords::clear( m_occupied.data(), iSlot );
		const uint64_t nKeep = uint64_t( 0 ) - uint64_t( m_occupied[iWord] != 0 );
		m_summary[iWord / 64] &= nKeep | ~( uint64_t( 1 ) << ( iWord % 64 ) );
	}

	void clear( void ) noexcept
	{
		if constexpr ( !std::is_trivially_destructible<Entry>::value ) {
			for ( uint32_t i = next_occupied( 0 ); i < m_nCapacity; ) {
				const uint32_t iEnd = SIRBitWords::find_next( occupied(), i, m_nCapacity, false );
				SIRLifetimeOps<Entry>::destroy( m_pData + i, iEnd - i );
				i = next_occupied( iEnd );
			}
		}
		SIRRawStorage::deallocate( m_pAllocator, m_pData, static_cast<size_t>( m_nCapacity ) * sizeof( Entry ), alignof( Entry ) );
		m_pData = nullptr;
		m_nCapacity = 0;
		m_occupied.clear();
		m_summary.clear();
	}

	void shift_left( uint32_t iVacant, uint32_t iLast ) noexcept
	{
		if ( iVacant == iLast ) {
			return;
		}
		if constexpr ( std::is_trivially_copyable<Entry>::value ) {
			construct_at( iVacant, std::move( ( *this )[iVacant + 1] ) );
			SIRMemoryOps::moveBytes( data() + iVacant + 1, data() + iVacant + 2, static_cast<size_t>( iLast - iVacant - 1 ) * sizeof( Entry ) );
			destroy_at( iLast );
		} else {
			for ( uint32_t i = iVacant; i < iLast; ++i ) {
				construct_at( i, std::move( ( *this )[i + 1] ) );
				destroy_at( i + 1 );
			}
		}
	}

	void shift_right( uint32_t iFirst, uint32_t iVacant ) noexcept
	{
		if ( iFirst == iVacant ) {
			return;
		}
		if constexpr ( std::is_trivially_copyable<Entry>::value ) {
			construct_at( iVacant, std::move( ( *this )[iVacant - 1] ) );
			SIRMemoryOps::moveBytes( data() + iFirst + 1, data() + iFirst, static_cast<size_t>( iVacant - iFirst - 1 ) * sizeof( Entry ) );
			destroy_at( iFirst );
		} else {
			for ( uint32_t i = iVacant; i > iFirst; --i ) {
				construct_at( i, std::move( ( *this )[i - 1] ) );
				destroy_at( i - 1 );
			}
		}
	}

private:
	static uint32_t word_count( uint32_t nCapacity ) noexcept
	{
		return SIRBitWords::word_count( nCapacity );
	}

	const SIRContainerAllocator *m_pAllocator;
	Entry *m_pData = nullptr;
	uint32_t m_nCapacity = 0;
	SIRVector<uint64_t> m_occupied;
	SIRVector<uint64_t> m_summary;
};
#endif
