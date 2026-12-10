// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIRGROUPEDINDEXOPS_H__
#define __SIRGROUPEDINDEXOPS_H__
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Containers/Sequences/SIRVectorAppendWriter.h>
#include <algorithm>

class SIRGroupedIndexOps final
{
public:
	template <typename Entry, typename Key, Key Entry::*Member, typename Less>
	struct EntryLess
	{
		const Less& rLess;

		bool operator()( const Entry& rLeft, const Entry& rRight ) const
		{
			return rLess( rLeft.*Member, rRight.*Member );
		}
	};

	template <typename Entry, typename Key, Key Entry::*Member, typename Less>
	static bool copy_sort( SIRVector<Entry>& rSorted, const Entry *pEntries, uint32_t nCount, const Less& rLess )
	{
		SIRVectorAppendWriter<Entry> writer( rSorted );
		bool eResult = writer.try_begin_append( nCount );
		if ( !eResult ) {
			return eResult;
		}
		writer.append_range_reserved( pEntries, nCount );
		eResult = writer.commit();
		if ( !eResult ) {
			return eResult;
		}
		SIRAlgorithms::sort( rSorted.data(), rSorted.size(), EntryLess<Entry, Key, Member, Less>{ rLess } );
		return true;
	}

	template <typename Entry, typename Key, typename Value, Key Entry::*KeyMember, Value Entry::*ValueMember, typename Less>
	static bool append_sorted(
		const Entry *pEntries,
		uint32_t nCount,
		SIRVector<Key>& rKeys,
		SIRVector<uint32_t>& rOffsets,
		SIRVector<Value>& rValues,
		const Less& rLess
	)
	{
		// Outputs are fresh staged planes. Count distinct groups before allocation
		// so the key directory is proportional to keys, not the value population.
		uint32_t nDistinct = 0;
		for ( uint32_t iEntry = 0; iEntry < nCount; ++iEntry ) {
			if ( iEntry == 0 || rLess( pEntries[iEntry - 1].*KeyMember, pEntries[iEntry].*KeyMember ) ) {
				++nDistinct;
			}
		}
		if ( nDistinct == UINT32_MAX ) {
			return false;
		}
		bool eResult = rKeys.reserve( nDistinct );
		if ( !eResult ) {
			return eResult;
		}
		eResult = rOffsets.reserve( nDistinct + 1 );
		if ( !eResult ) {
			return eResult;
		}
		eResult = rValues.reserve( nCount );
		if ( !eResult ) {
			return eResult;
		}
		SIRVectorAppendWriter<Key> keyWriter( rKeys );
		SIRVectorAppendWriter<uint32_t> offsetWriter( rOffsets );
		SIRVectorAppendWriter<Value> valueWriter( rValues );
		eResult = keyWriter.try_begin_append( nDistinct );
		if ( !eResult ) {
			return eResult;
		}
		eResult = offsetWriter.try_begin_append( nDistinct + 1 );
		if ( !eResult ) {
			return eResult;
		}
		eResult = valueWriter.try_begin_append( nCount );
		if ( !eResult ) {
			return eResult;
		}
		for ( uint32_t iEntry = 0; iEntry < nCount; ++iEntry ) {
			const Entry& rEntry = pEntries[iEntry];
			if ( iEntry == 0 || rLess( pEntries[iEntry - 1].*KeyMember, rEntry.*KeyMember ) ) {
				keyWriter.emplace_next_reserved( rEntry.*KeyMember );
				offsetWriter.emplace_next_reserved( iEntry );
			}
			valueWriter.emplace_next_reserved( rEntry.*ValueMember );
		}
		offsetWriter.emplace_next_reserved( nCount );
		eResult = keyWriter.commit();
		if ( !eResult ) {
			return eResult;
		}
		eResult = offsetWriter.commit();
		if ( !eResult ) {
			return eResult;
		}
		return valueWriter.commit();
	}

	template <typename Key, typename Value, typename Less>
	static bool find(
		const SIRVector<Key>& rKeys,
		const SIRVector<uint32_t>& rOffsets,
		const SIRVector<Value>& rValues,
		const Key& rKey,
		const Value **ppValues,
		uint32_t *pCount,
		const Less& rLess
	)
	{
		if ( ppValues == nullptr || pCount == nullptr ) {
			return false;
		}
		const uint32_t iGroup = SIRAlgorithms::boundRange( rKeys.data(), 0, rKeys.size(), rKey, rLess );
		if ( iGroup == rKeys.size() || rLess( rKey, rKeys[iGroup] ) ) {
			return false;
		}
		*ppValues = rValues.data() + rOffsets[iGroup];
		*pCount = rOffsets[iGroup + 1] - rOffsets[iGroup];
		return true;
	}
};
#endif

#ifndef __SIRORDEREDMERGEOPS_H__
#define __SIRORDEREDMERGEOPS_H__
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/Containers/Detail/SIRBitWords.h>

class SIROrderedMergeOps final
{
public:
	// In-place stable difference. The policy owns comparison and any auxiliary
	// plane updates; the caller destroys the unneeded suffix after compaction.
	template <typename Key, typename Policy>
	static uint32_t compact_difference( const Key *pKeys, uint32_t nKeys, uint32_t nEntries, Policy& rPolicy ) noexcept
	{
		uint32_t iWrite = 0;
		uint32_t iKey = 0;
		for ( uint32_t iRead = 0; iRead < nEntries; ++iRead ) {
			const Key& rKey = rPolicy.key( iRead );
			while ( iKey < nKeys && rPolicy.less( pKeys[iKey], rKey ) ) {
				++iKey;
			}
			if ( iKey < nKeys && !rPolicy.less( rKey, pKeys[iKey] ) ) {
				continue;
			}
			if ( iWrite != iRead ) {
				rPolicy.relocate( iWrite, iRead );
			}
			++iWrite;
		}
		return iWrite;
	}

	template <bool INTERSECTION, typename T>
	static bool merge_unique( SIRVector<T>& rOutput, const SIRVector<T>& rLeft, const SIRVector<T>& rRight )
	{
		uint32_t iLeft = 0;
		uint32_t iRight = 0;
		while ( iLeft < rLeft.size() && iRight < rRight.size() ) {
			const T& rL = rLeft[iLeft];
			const T& rR = rRight[iRight];
			const bool bLeft = rL <= rR;
			const bool bRight = rR <= rL;
			if ( !INTERSECTION || ( bLeft && bRight ) ) {
				const bool eResult = rOutput.emplace_back( bLeft ? rL : rR );
				if ( !eResult ) {
					return eResult;
				}
			}
			iLeft += bLeft;
			iRight += bRight;
		}
		if constexpr ( !INTERSECTION ) {
			if ( iLeft < rLeft.size() ) {
				const bool eResult = append_range( rOutput, rLeft.data() + iLeft, rLeft.size() - iLeft );
				if ( !eResult ) {
					return eResult;
				}
			}
			if ( iRight < rRight.size() ) {
				return append_range( rOutput, rRight.data() + iRight, rRight.size() - iRight );
			}
		}
		return true;
	}

	template <typename T>
	static bool append_range( SIRVector<T>& rOutput, const T *pData, uint32_t nCount )
	{
		if constexpr ( std::is_nothrow_copy_constructible<T>::value ) {
			return rOutput.append_range( pData, nCount );
		}
		for ( uint32_t i = 0; i < nCount; ++i ) {
			const bool eResult = rOutput.emplace_back( pData[i] );
			if ( !eResult ) {
				return eResult;
			}
		}
		return true;
	}

	template <typename T>
	struct RunCursor
	{
		const T *pData;
		uint32_t nCount;
		uint32_t iNext;
	};

	template <bool REJECT_EQUAL, typename T, typename Less>
	static bool merge_run( SIRVector<T>& rOutput, RunCursor<T> old, RunCursor<T>& rIncoming, const Less& rLess )
	{
		while ( old.iNext < old.nCount && rIncoming.iNext < rIncoming.nCount ) {
			const T& rOld = old.pData[old.iNext];
			const T& rNew = rIncoming.pData[rIncoming.iNext];
			const bool bNewBefore = rLess( rNew, rOld );
			if constexpr ( REJECT_EQUAL ) {
				if ( !bNewBefore && !rLess( rOld, rNew ) ) {
					return false;
				}
			}
			bool eResult;
			if ( bNewBefore ) {
				const uint32_t iEnd = SIRAlgorithms::boundRange( rIncoming.pData, rIncoming.iNext + 1, rIncoming.nCount, rOld, rLess );
				eResult = append_range( rOutput, rIncoming.pData + rIncoming.iNext, iEnd - rIncoming.iNext );
				rIncoming.iNext = iEnd;
			} else {
				uint32_t iEnd;
				if constexpr ( REJECT_EQUAL ) {
					iEnd = SIRAlgorithms::boundRange( old.pData, old.iNext + 1, old.nCount, rNew, rLess );
				} else {
					iEnd = SIRAlgorithms::boundRange( old.pData, old.iNext + 1, old.nCount, rNew, SIRAlgorithms::UpperBefore<T, Less>{ rLess } );
				}
				eResult = append_range( rOutput, old.pData + old.iNext, iEnd - old.iNext );
				old.iNext = iEnd;
			}
			if ( !eResult ) {
				return eResult;
			}
		}
		if ( old.iNext < old.nCount ) {
			return append_range( rOutput, old.pData + old.iNext, old.nCount - old.iNext );
		}
		return true;
	}

	template <typename T, typename Storage, typename Less>
	static bool merge_disjoint( SIRVector<T>& rOutput, const Storage& rLeft, const T *pRight, uint32_t nRight, const Less& rLess )
	{
		RunCursor<T> incoming{ pRight, nRight, 0 };
		const bool eResult = merge_run<true>( rOutput, RunCursor<T>{ rLeft.data(), rLeft.size(), 0 }, incoming, rLess );
		if ( !eResult ) {
			return eResult;
		}
		if ( incoming.iNext != incoming.nCount ) {
			return append_range( rOutput, incoming.pData + incoming.iNext, incoming.nCount - incoming.iNext );
		}
		return true;
	}

	template <bool REJECT_EQUAL, typename T, typename Slots, typename Less>
	static bool merge_occupied( SIRVector<T>& rOutput, const Slots& rSlots, const T *pIncoming, uint32_t nCount, const Less& rLess )
	{
		SIROrderedMergeOps::RunCursor<T> incoming{ pIncoming, nCount, 0 };
		uint32_t iOld = rSlots.next_occupied( 0 );
		while ( iOld < rSlots.size() ) {
			const uint32_t iRunEnd = SIRBitWords::find_next( rSlots.occupied(), iOld, rSlots.size(), false );
			const bool eResult =
				SIROrderedMergeOps::merge_run<REJECT_EQUAL>( rOutput, SIROrderedMergeOps::RunCursor<T>{ rSlots.data(), iRunEnd, iOld }, incoming, rLess );
			if ( !eResult ) {
				return eResult;
			}
			iOld = rSlots.next_occupied( iRunEnd );
		}
		if ( incoming.iNext < nCount ) {
			return SIROrderedMergeOps::append_range( rOutput, pIncoming + incoming.iNext, nCount - incoming.iNext );
		}
		return true;
	}
};
#endif

#ifndef __SIR_PACKEDFENCEDIRECTORY_H__
#define __SIR_PACKEDFENCEDIRECTORY_H__

#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/Containers/Sequences/SIRInlineVector.h>
#include <Core/Containers/Detail/SIRBitWords.h>
#include <string.h>
#include <type_traits>

// Dense maxima for nonempty occupancy words. The sparse slots remain the
// lifetime authority; allocation failure disables only the accelerator.
template <typename Key>
class SIRPackedFenceDirectory
{
public:
	struct Fence
	{
		Key nKey;
		uint32_t iSlot;
	};

	explicit SIRPackedFenceDirectory( const SIRContainerAllocator *pAllocator ) noexcept
		: m_fences( pAllocator )
	{
		static_assert( std::is_integral<Key>::value, "Fence keys must be integral" );
	}

	void clear( void ) noexcept
	{
		m_fences.clear();
		m_nCount = 0;
	}

	bool available( void ) const noexcept
	{
		return m_nCount != 0;
	}

	uint32_t size( void ) const noexcept
	{
		return m_nCount;
	}

	const Fence& operator[]( uint32_t iFence ) const noexcept
	{
		return m_fences.data()[iFence];
	}

	uint32_t lower_bound( Key nKey ) const noexcept
	{
		return SIRAlgorithms::lowerBoundMember<Fence, Key, &Fence::nKey>( m_fences.data(), m_nCount, nKey );
	}

	template <typename KeyAt>
	void rebuild( const uint64_t *pOccupied, uint32_t nSlots, const KeyAt& rKeyAt )
	{
		m_nCount = 0;
		const uint32_t nWords = nSlots / 64 + static_cast<uint32_t>( nSlots % 64 != 0 );
		if ( m_fences.resize( nWords ) != true ) {
			clear();
			return;
		}

		Fence *pFences = m_fences.data();
		for ( uint32_t iWord = 0; iWord < nWords; ++iWord ) {
			const uint64_t nOccupied = pOccupied[iWord];
			if ( nOccupied != 0 ) {
				const uint32_t iSlot = iWord * 64 + SIRBitOps::lastBit( nOccupied );
				pFences[m_nCount++] = Fence{ rKeyAt( iSlot ), iSlot };
			}
		}
	}

	template <typename KeyAt>
	void refresh( const uint64_t *pOccupied, uint32_t iFirstWord, uint32_t iLastWord, const KeyAt& rKeyAt ) noexcept
	{
		if ( m_fences.empty() ) {
			return;
		}

		Fence *pFences = m_fences.data();
		// A completely represented word directory needs no index search.
		if ( m_nCount == m_fences.size() ) {
			bool bAllPresent = true;
			for ( uint32_t iWord = iFirstWord; iWord <= iLastWord; ++iWord ) {
				if ( pOccupied[iWord] == 0 ) {
					bAllPresent = false;
					break;
				}
			}
			if ( bAllPresent ) {
				for ( uint32_t iWord = iFirstWord; iWord <= iLastWord; ++iWord ) {
					const uint32_t iSlot = iWord * 64 + SIRBitOps::lastBit( pOccupied[iWord] );
					pFences[iWord] = Fence{ rKeyAt( iSlot ), iSlot };
				}
				return;
			}
		}

		const uint32_t iFirst = SIRAlgorithms::lowerBoundMember<Fence, uint32_t, &Fence::iSlot>( pFences, m_nCount, iFirstWord * 64 );
		uint32_t iEnd = iFirst;
		while ( iEnd < m_nCount && pFences[iEnd].iSlot / 64 <= iLastWord ) {
			++iEnd;
		}
		uint32_t nNewFences = 0;
		for ( uint32_t iWord = iFirstWord; iWord <= iLastWord; ++iWord ) {
			nNewFences += static_cast<uint32_t>( pOccupied[iWord] != 0 );
		}
		const uint32_t iTail = iFirst + nNewFences;
		if ( iTail != iEnd && iEnd != m_nCount ) {
			SIRMemoryOps::moveBytes( pFences + iTail, pFences + iEnd, static_cast<size_t>( m_nCount - iEnd ) * sizeof( Fence ) );
		}

		uint32_t iWrite = iFirst;
		for ( uint32_t iWord = iFirstWord; iWord <= iLastWord; ++iWord ) {
			const uint64_t nOccupied = pOccupied[iWord];
			if ( nOccupied != 0 ) {
				const uint32_t iSlot = iWord * 64 + SIRBitOps::lastBit( nOccupied );
				pFences[iWrite++] = Fence{ rKeyAt( iSlot ), iSlot };
			}
		}
		m_nCount = iTail + ( m_nCount - iEnd );
	}

private:
	SIRInlineVector<Fence, 4> m_fences;
	uint32_t m_nCount = 0;
};

#endif // __SIR_PACKEDFENCEDIRECTORY_H__

#ifndef __SIR_FROZEN_LOOKUP_PLANE_H__
#define __SIR_FROZEN_LOOKUP_PLANE_H__

#include <Core/Containers/Detail/SIRSequenceOps.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <utility>
#include <type_traits>
#include <string.h>

// Conditionally materialize a compact search-only plane. The disabled
// specialization carries no dynamic storage or allocation requests.
template <typename T, bool bEnabled>
class SIRFrozenLookupPlane;

template <typename T>
class SIRFrozenLookupPlane<T, false>
{
public:
	explicit SIRFrozenLookupPlane( const SIRContainerAllocator * ) noexcept
	{
	}

	bool resize( uint32_t ) noexcept
	{
		return true;
	}

	void set( uint32_t, const T& ) noexcept
	{
	}

	const T *data( void ) const noexcept
	{
		return nullptr;
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return {};
	}
};

template <typename T>
class SIRFrozenLookupPlane<T, true>
{
public:
	explicit SIRFrozenLookupPlane( const SIRContainerAllocator *pAllocator ) noexcept
		: m_items( pAllocator )
	{
	}

	bool resize( uint32_t nCount )
	{
		return m_items.resize( nCount );
	}

	bool reserve( uint32_t nCount )
	{
		return m_items.reserve( nCount );
	}

	uint32_t capacity( void ) const noexcept
	{
		return m_items.capacity();
	}

	bool insert( uint32_t iIndex, const T& rValue )
	{
		const uint32_t nSize = m_items.size();
		if ( iIndex > nSize ) {
			return false;
		}
		if ( iIndex == nSize ) {
			return m_items.emplace_back( rValue );
		}
		if constexpr ( std::is_trivially_copyable<T>::value ) {
			const T staged = rValue;
			const bool eResult = m_items.resize( nSize + 1 );
			if ( !eResult ) {
				return eResult;
			}
			SIRMemoryOps::moveBytes( m_items.data() + iIndex + 1, m_items.data() + iIndex, static_cast<size_t>( nSize - iIndex ) * sizeof( T ) );
			m_items[iIndex] = staged;
			return true;
		} else {
			return m_items.insert( iIndex, rValue );
		}
	}

	bool try_erase_ordered( uint32_t iIndex ) noexcept
	{
		return m_items.try_erase_ordered( iIndex );
	}

	bool erase_range( uint32_t iIndex, uint32_t nCount ) noexcept
	{
		return m_items.erase_range( iIndex, nCount );
	}

	void clear( void ) noexcept
	{
		m_items.clear();
	}

	void shift_left( uint32_t iVacant, uint32_t iLast ) noexcept
	{
		static_assert( std::is_trivially_copyable<T>::value, "Cold-plane keys must support block relocation" );
		if ( iLast > iVacant ) {
			SIRMemoryOps::moveBytes( m_items.data() + iVacant, m_items.data() + iVacant + 1, static_cast<size_t>( iLast - iVacant ) * sizeof( T ) );
		}
	}

	void shift_right( uint32_t iFirst, uint32_t iVacant ) noexcept
	{
		static_assert( std::is_trivially_copyable<T>::value, "Cold-plane keys must support block relocation" );
		if ( iFirst < iVacant ) {
			SIRMemoryOps::moveBytes( m_items.data() + iFirst + 1, m_items.data() + iFirst, static_cast<size_t>( iVacant - iFirst ) * sizeof( T ) );
		}
	}

	T& operator[]( uint32_t iIndex ) noexcept
	{
		return m_items[iIndex];
	}

	void set( uint32_t iIndex, const T& rValue ) noexcept
	{
		m_items[iIndex] = rValue;
	}

	const T *data( void ) const noexcept
	{
		return m_items.data();
	}

	const T& operator[]( uint32_t iIndex ) const noexcept
	{
		return m_items[iIndex];
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return m_items.footprint();
	}

private:
	SIRVector<T> m_items;
};

#endif // __SIR_FROZEN_LOOKUP_PLANE_H__
