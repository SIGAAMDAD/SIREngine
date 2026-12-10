// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIRSORTEDVECTORSET_H__
#define __SIRSORTEDVECTORSET_H__

#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/Containers/Detail/SIROrderedIndexOps.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <functional>
#include <utility>
#include <Core/Algorithms/SIRAlgorithms.h>

// Sorted unique contiguous values; excellent for small and read-heavy sets.
template <typename T, typename Less = std::less<T>, bool FAST_SMALL = false>
class SIRSortedVectorSet
{
public:
	explicit SIRSortedVectorSet( const SIRContainerAllocator *pAllocator, Less less = Less() )
		: m_entries( pAllocator ),
		  m_less( std::move( less ) )
	{
	}

	uint32_t size( void ) const noexcept
	{
		return m_entries.size();
	}

	bool empty( void ) const noexcept
	{
		return m_entries.empty();
	}

	const T *begin( void ) const noexcept
	{
		return m_entries.data();
	}

	const T *end( void ) const noexcept
	{
		return m_entries.data() ? m_entries.data() + m_entries.size() : nullptr;
	}

	bool contains( const T& value ) const
	{
		if constexpr ( std::is_integral<T>::value && sizeof( T ) == 4 && std::is_same<Less, std::less<T>>::value ) {
			const uint32_t nCount = size();
			if ( nCount == 0 ) {
				return false;
			}
			const T *pKeys = m_entries.data();
			const uint32_t iCandidate = static_cast<uint32_t>( value ) - static_cast<uint32_t>( pKeys[0] );
			if ( iCandidate < nCount && pKeys[iCandidate] == value ) {
				return true;
			}
			if ( value < pKeys[0] || value > pKeys[nCount - 1] ) {
				return false;
			}
			if ( nCount <= 128 ) {
				return SIRSIMD::getKernels().containsU32( reinterpret_cast<const uint32_t *>( pKeys ), nCount, uint32_t( value ) );
			}
			const uint32_t iIndex = SIRAlgorithms::lowerBoundBlocked32( pKeys, nCount, value, m_less );
			return iIndex < nCount && pKeys[iIndex] == value;
		}
		const uint32_t iIndex = lower_bound( value );
		return iIndex < size() && !m_less( value, m_entries[iIndex] );
	}

	bool insert( const T& value )
	{
		const uint32_t nSize = size();
		if ( nSize == 0 || m_less( m_entries.data()[nSize - 1], value ) ) {
			return m_entries.push_back( value );
		}
		const uint32_t iIndex = lower_bound<true>( value );
		if ( iIndex < nSize && !m_less( value, m_entries.data()[iIndex] ) ) {
			return false;
		}
		return m_entries.insert( iIndex, value );
	}

	bool erase( const T& value ) noexcept
	{
		uint32_t iIndex = lower_bound( value );
		if ( iIndex >= size() || m_less( value, m_entries[iIndex] ) ) {
			return false;
		}
		m_entries.try_erase_ordered( iIndex );
		return true;
	}

	// The incoming range must be strictly sorted, unique, and disjoint from this set.
	// Validation precedes allocation, so a rejected range leaves the set unchanged.
	bool try_insert_sorted_unique( const T *pValues, uint32_t nCount )
	{
		if ( nCount == 0 ) {
			return true;
		}
		if ( pValues == nullptr || nCount > UINT32_MAX - size() || nCount > SIZE_MAX / sizeof( T ) ) {
			return false;
		}

#if SIR_CONTAINER_VALIDATE == 1
		for ( uint32_t iIndex = 1; iIndex < nCount; ++iIndex ) {
			if ( !m_less( pValues[iIndex - 1], pValues[iIndex] ) ) {
				return false;
			}
		}
#endif
		const uint32_t nSize = size();
		if constexpr ( std::is_nothrow_copy_constructible<T>::value ) {
			if ( nSize == 0 || m_less( m_entries.data()[nSize - 1], pValues[0] ) ) {
				return m_entries.append_range( pValues, nCount );
			}
		}
		if ( nCount <= nSize / 8 ) {
			for ( uint32_t iNew = 0; iNew < nCount; ++iNew ) {
				const uint32_t iOld = lower_bound( pValues[iNew] );
				if ( iOld < nSize && !m_less( pValues[iNew], m_entries[iOld] ) ) {
					return false;
				}
			}
		} else {
			uint32_t iOld = 0;
			uint32_t iNew = 0;
			while ( iOld < nSize && iNew < nCount ) {
				if ( m_less( m_entries[iOld], pValues[iNew] ) ) {
					++iOld;
				} else if ( m_less( pValues[iNew], m_entries[iOld] ) ) {
					++iNew;
				} else {
					return false;
				}
			}
		}

		if constexpr ( std::is_integral<T>::value && sizeof( T ) == 4 && std::is_same<Less, std::less<T>>::value ) {
			if ( ( nCount <= nSize / 8 || nCount >= nSize / 4 ) && m_entries.can_merge_disjoint( pValues, nCount ) ) {
				return m_entries.merge_disjoint( pValues, nCount );
			}
		}
		SIRVector<T> merged( m_entries.get_allocator() );
		bool eResult = merged.reserve( size() + nCount );
		if ( !eResult ) {
			return eResult;
		}
		eResult = SIROrderedMergeOps::merge_disjoint( merged, m_entries, pValues, nCount, m_less );
		if ( !eResult ) {
			return eResult;
		}
		m_entries = std::move( merged );
		return true;
	}

	// Delete a strictly sorted unique key range with one forward compaction pass.
	// The input must not alias the set's own backing storage.
	bool try_erase_sorted_unique( const T *pValues, uint32_t nCount, uint32_t *pRemoved ) noexcept
	{
		static_assert( std::is_nothrow_move_assignable<T>::value, "Batch erase requires nothrow move assignment" );
		if ( pRemoved != nullptr ) {
			*pRemoved = 0;
		}
		if ( nCount == 0 ) {
			return true;
		}
		if ( pValues == nullptr ) {
			return false;
		}
		const uintptr_t nBegin = reinterpret_cast<uintptr_t>( m_entries.data() );
		const uintptr_t nInput = reinterpret_cast<uintptr_t>( pValues );
		if ( nCount > SIZE_MAX / sizeof( T ) ) {
			return false;
		}
		const size_t nInputBytes = static_cast<size_t>( nCount ) * sizeof( T );
		const size_t nStorageBytes = static_cast<size_t>( size() ) * sizeof( T );
		if ( m_entries.data() != nullptr ) {
			const bool bOverlap = nInput >= nBegin ? nInput - nBegin < nStorageBytes : nBegin - nInput < nInputBytes;
			if ( bOverlap ) {
				return false;
			}
		}
#if SIR_CONTAINER_VALIDATE == 1
		for ( uint32_t iIndex = 1; iIndex < nCount; ++iIndex ) {
			if ( !m_less( pValues[iIndex - 1], pValues[iIndex] ) ) {
				return false;
			}
		}
#endif

		const uint32_t nOriginal = size();
		DifferencePolicy policy{ m_entries, m_less };
		const uint32_t iWrite = SIROrderedMergeOps::compact_difference( pValues, nCount, nOriginal, policy );
		const uint32_t nRemoved = nOriginal - iWrite;
		m_entries.erase_range( iWrite, nRemoved );
		if ( pRemoved != nullptr ) {
			*pRemoved = nRemoved;
		}
		return true;
	}

	// Remove all stored values in [rFirst, rLast), performing one suffix move.
	uint32_t erase_range( const T& rFirst, const T& rLast ) noexcept
	{
		if ( !m_less( rFirst, rLast ) ) {
			return 0;
		}

		const uint32_t iFirst = lower_bound( rFirst );
		const uint32_t iLast = lower_bound( rLast );
		const uint32_t nRemoved = iLast - iFirst;
		if ( nRemoved != 0 ) {
			m_entries.erase_range( iFirst, nRemoved );
		}
		return nRemoved;
	}

	void clear( void ) noexcept
	{
		m_entries.clear();
	}

private:
	using Storage = std::conditional_t<std::is_integral<T>::value && sizeof( T ) == 4, SIRSortedWindowStorage<T>, SIRVector<T>>;

	struct DifferencePolicy
	{
		Storage& rEntries;
		const Less& rLess;

		const T& key( uint32_t iRead ) const noexcept
		{
			return rEntries[iRead];
		}

		bool less( const T& rLeft, const T& rRight ) const
		{
			return rLess( rLeft, rRight );
		}

		void relocate( uint32_t iWrite, uint32_t iRead ) noexcept
		{
			rEntries[iWrite] = std::move( rEntries[iRead] );
		}
	};

	template <bool INSERT = false>
	uint32_t lower_bound( const T& value ) const
	{
		if constexpr ( std::is_integral<T>::value && std::is_same<Less, std::less<T>>::value ) {
			if constexpr ( sizeof( T ) == 4 ) {
				const uint32_t nCount = m_entries.size();
				if ( nCount != 0 ) {
					const uint32_t iCandidate = static_cast<uint32_t>( value ) - static_cast<uint32_t>( m_entries.data()[0] );
					if ( iCandidate < nCount ) {
						const T nAt = m_entries.data()[iCandidate];
						if ( nAt == value ) {
							return iCandidate;
						}
						if constexpr ( INSERT ) {
							if ( value < nAt && ( iCandidate == 0 || m_entries.data()[iCandidate - 1] < value ) ) {
								return iCandidate;
							}
						}
					}
				}
				if ( nCount <= 32 ) {
					return SIRAlgorithms::lowerBoundOrdered( m_entries.data(), nCount, value, m_less );
				}
				return SIRAlgorithms::lowerBoundBlocked32( m_entries.data(), nCount, value, m_less );
			}
			return SIRAlgorithms::lowerBoundPower2( m_entries.data(), m_entries.size(), value, m_less );
		}
		return SIRAlgorithms::lowerBoundOrdered( m_entries.data(), m_entries.size(), value, m_less );
	}

	Storage m_entries;
	Less m_less;
};

template <typename T, typename Less = std::less<T>>
using SIRSmallSortedVectorSet = SIRSortedVectorSet<T, Less, true>;

#endif // __SIRSORTEDVECTORSET_H__
