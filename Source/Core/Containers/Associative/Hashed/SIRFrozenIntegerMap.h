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

#ifndef __SIR_FROZENINTEGERMAP_H__
#define __SIR_FROZENINTEGERMAP_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdlib>
#include <Core/Base/SIRAssertCore.h>

#include <Core/Base/SIRBitOps.h>
#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/SIMD/SIRSIMD.h>

#include <Core/Containers/Associative/Hashed/SIRDirectIntegerMap.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Containers/Sequences/SIRVectorAppendWriter.h>
#include <algorithm>
#include <stdint.h>
#include <type_traits>
#include <utility>

// One-time-built integer index. Dense sets use direct addressing; sparse sets
// use a binary-searched contiguous key plane and parallel value plane.
// Construction is transactional; repeated builds replace the complete snapshot.
// The default layout has no accelerator state. The opt-in policy is intended
// for cooked, sparse integer indexes whose distribution is known at build time.
template <typename Key, bool bAccelerateSparse>
class SIRFrozenIntegerMapSparseStorage
{
protected:
	explicit constexpr SIRFrozenIntegerMapSparseStorage( const SIRContainerAllocator * ) noexcept
	{
	}
	constexpr SIRFrozenIntegerMapSparseStorage( const SIRFrozenIntegerMapSparseStorage& ) noexcept = default;
	constexpr SIRFrozenIntegerMapSparseStorage( SIRFrozenIntegerMapSparseStorage&& ) noexcept = default;
	constexpr SIRFrozenIntegerMapSparseStorage& operator=( const SIRFrozenIntegerMapSparseStorage& ) noexcept = default;
	constexpr SIRFrozenIntegerMapSparseStorage& operator=( SIRFrozenIntegerMapSparseStorage&& ) noexcept = default;
	~SIRFrozenIntegerMapSparseStorage( void ) = default;

};

template <typename Key>
class SIRFrozenIntegerMapSparseStorage<Key, true>
{
protected:
	explicit SIRFrozenIntegerMapSparseStorage( const SIRContainerAllocator *pAllocator ) noexcept
		: m_directory( pAllocator )
	{
	}




	SIRFrozenIntegerMapSparseStorage( const SIRFrozenIntegerMapSparseStorage& ) = default;
	SIRFrozenIntegerMapSparseStorage( SIRFrozenIntegerMapSparseStorage&& ) = default;
	SIRFrozenIntegerMapSparseStorage& operator=( const SIRFrozenIntegerMapSparseStorage& ) = default;
	SIRFrozenIntegerMapSparseStorage& operator=( SIRFrozenIntegerMapSparseStorage&& ) = default;
	~SIRFrozenIntegerMapSparseStorage( void ) = default;

	SIRVector<uint32_t> m_directory;
	uint32_t m_nSparseInverse = 0;
	Key m_nSparseFirst = 0;
	uint32_t m_nSparseShift = 0;
	uint32_t m_nDirectoryShift = 0;
	uint32_t m_nDirectoryLast = 0;
};

template <typename Key, typename V, bool bAccelerateSparse = false>
class SIRFrozenIntegerMap : private SIRFrozenIntegerMapSparseStorage<Key, bAccelerateSparse>
{
	static_assert( std::is_integral<Key>::value && std::is_unsigned<Key>::value, "SIRFrozenIntegerMap keys must be unsigned integers" );
	static_assert( std::is_nothrow_copy_constructible<V>::value && std::is_nothrow_move_constructible<V>::value && std::is_nothrow_copy_assignable<V>::value &&
					   std::is_nothrow_move_assignable<V>::value,
		"Frozen values require nonthrowing copy/move" );

public:
	struct Entry
	{
		Key key;
		V value;
	};

	struct EntryLess
	{
		constexpr bool operator()( const Entry& rLeft, const Entry& rRight ) const noexcept
		{
			return rLeft.key < rRight.key;
		}
	};

	explicit SIRFrozenIntegerMap( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: SIRFrozenIntegerMapSparseStorage<Key, bAccelerateSparse>( pAllocator ),
		  m_pAllocator( pAllocator ),
		  m_direct( pAllocator ),
		  m_keys( pAllocator ),
		  m_values( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = SIRLifetimeCopyTraits<V>::CAN_COPY;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRFrozenIntegerMap, CAN_FALLIBLE_COPY>::Type;

	SIRFrozenIntegerMap( CopyArgument rOther )
		: SIRFrozenIntegerMap( rOther.m_pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRFrozenIntegerMap( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRFrozenIntegerMap( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRFrozenIntegerMap& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRFrozenIntegerMap *pDestination, const SIRFrozenIntegerMap& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRFrozenIntegerMap( rSource.m_pAllocator );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRFrozenIntegerMap();
		return false;
	}

	bool try_copy_from( const SIRFrozenIntegerMap& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRFrozenIntegerMap replacement( m_pAllocator );
		if ( !replacement.m_direct.try_copy_from( rOther.m_direct ) ) {
			return false;
		}
		if ( !replacement.m_keys.try_copy_from( rOther.m_keys ) ) {
			return false;
		}
		if ( !replacement.m_values.try_copy_from( rOther.m_values ) ) {
			return false;
		}
		replacement.m_bDense = rOther.m_bDense;
		replacement.m_nSize = rOther.m_nSize;
		if constexpr ( bAccelerateSparse ) {
			if ( !replacement.m_directory.try_copy_from( rOther.m_directory ) ) {
				return false;
			}
			replacement.m_nSparseInverse = rOther.m_nSparseInverse;
			replacement.m_nSparseFirst = rOther.m_nSparseFirst;
			replacement.m_nSparseShift = rOther.m_nSparseShift;
			replacement.m_nDirectoryShift = rOther.m_nDirectoryShift;
			replacement.m_nDirectoryLast = rOther.m_nDirectoryLast;
		}
		*this = std::move( replacement );
		return true;
	}
	SIRFrozenIntegerMap( SIRFrozenIntegerMap&& rOther ) noexcept
		: SIRFrozenIntegerMap( rOther.m_pAllocator )
	{
		*this = std::move( rOther );
	}

	SIRFrozenIntegerMap& operator=( SIRFrozenIntegerMap&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_direct = std::move( rOther.m_direct );
			m_keys = std::move( rOther.m_keys );
			m_values = std::move( rOther.m_values );
			m_bDense = std::exchange( rOther.m_bDense, false );
			m_nSize = std::exchange( rOther.m_nSize, 0u );
			m_pAllocator = rOther.m_pAllocator;
			if constexpr ( bAccelerateSparse ) {
				this->m_directory = std::move( rOther.m_directory );
				this->m_nSparseInverse = std::exchange( rOther.m_nSparseInverse, 0 );
				this->m_nSparseFirst = std::exchange( rOther.m_nSparseFirst, 0 );
				this->m_nSparseShift = std::exchange( rOther.m_nSparseShift, 0 );
				this->m_nDirectoryShift = std::exchange( rOther.m_nDirectoryShift, 0 );
				this->m_nDirectoryLast = std::exchange( rOther.m_nDirectoryLast, 0 );
			}
		}
		return *this;
	}

	~SIRFrozenIntegerMap( void ) noexcept = default;


	bool try_build( const Entry *pEntries, uint32_t nCount ) noexcept
	{
		if ( nCount != 0 && pEntries == nullptr ) {
			return false;
		}
		SIRVector<Entry> staged( m_pAllocator );
		const Entry *pOrdered = pEntries;
		bool bOrdered = true;
		for ( uint32_t iEntry = 1; iEntry < nCount; ++iEntry ) {
			if ( pEntries[iEntry].key <= pEntries[iEntry - 1].key ) {
				bOrdered = false;
				break;
			}
		}
		bool eResult = true;
		if ( !bOrdered ) {
			eResult = staged.append_range( pEntries, nCount );
			if ( !eResult ) {
				return eResult;
			}
			SIRAlgorithms::sort( staged.data(), staged.size(), EntryLess{} );
			pOrdered = staged.data();
			for ( uint32_t iEntry = 1; iEntry < nCount; ++iEntry ) {
				if ( pOrdered[iEntry - 1].key == pOrdered[iEntry].key ) {
					return false;
				}
			}
		}
		SIRDirectIntegerMap<V, Key> newDirect( m_pAllocator );
		SIRVector<Key> newKeys( m_pAllocator );
		SIRVector<V> newValues( m_pAllocator );
		SIRVector<uint32_t> newDirectory( m_pAllocator );
		Key nSparseFirst = 0;
		uint32_t nDirectoryShift = 0;
		uint32_t nDirectoryLast = 0;
		bool bDense = false;
		uint32_t nSparseStride = 0;
		uint32_t nSparseInverse = 0;
		uint32_t nSparseShift = 0;
		if ( nCount != 0 ) {
			const uint64_t nFirst = static_cast<uint64_t>( pOrdered[0].key );
			const uint64_t nLast = static_cast<uint64_t>( pOrdered[nCount - 1].key );
			const uint64_t nDifference = nLast - nFirst;
			bDense = nDifference < ( uint64_t( 1 ) << 20 ) && nDifference + 1u <= static_cast<uint64_t>( nCount ) * 4u;
			const uint64_t nSpan = bDense ? nDifference + 1u : 0u;
			if ( bDense ) {
				eResult = newDirect.initialize( pOrdered[0].key, static_cast<uint32_t>( nSpan ) );
				if ( !eResult ) {
					return eResult;
				}
				for ( uint32_t iEntry = 0; iEntry < nCount; ++iEntry ) {
					eResult = newDirect.insert( pOrdered[iEntry].key, pOrdered[iEntry].value );
					if ( !eResult ) {
						return eResult;
					}
				}
			} else {
				nSparseFirst = pOrdered[0].key;
				if constexpr ( bAccelerateSparse && sizeof( Key ) <= 4 ) {
					if ( nCount >= 2 ) {
						nSparseStride = static_cast<uint32_t>( pOrdered[1].key - pOrdered[0].key );
						for ( uint32_t iEntry = 2; iEntry < nCount; ++iEntry ) {
							if ( static_cast<uint32_t>( pOrdered[iEntry].key - pOrdered[iEntry - 1].key ) != nSparseStride ) {
								nSparseStride = 0;
								break;
							}
						}
						if ( nSparseStride != 0 ) {
							// Invert the odd factor modulo 2^32. Rotating the product
							// rejects nonmultiples and computes exact ranks in one step.
							nSparseShift = SIRBitOps::firstBit( nSparseStride );
							const uint32_t nOdd = nSparseStride >> nSparseShift;
							nSparseInverse = nOdd;
							for ( uint32_t iStep = 0; iStep < 5; ++iStep ) {
								nSparseInverse *= 2u - nOdd * nSparseInverse;
							}
						}
					}
				}
				if ( nSparseInverse == 0 ) {
					eResult = newKeys.reserve( nCount );
					if ( !eResult ) {
						return eResult;
					}
				}
				eResult = newValues.reserve( nCount );
				if ( !eResult ) {
					return eResult;
				}
				SIRVectorAppendWriter<Key> keyWriter( newKeys );
				SIRVectorAppendWriter<V> valueWriter( newValues );
				if ( nSparseInverse == 0 ) {
					eResult = keyWriter.try_begin_append( nCount );
					if ( !eResult ) {
						return eResult;
					}
				}
				eResult = valueWriter.try_begin_append( nCount );
				if ( !eResult ) {
					return eResult;
				}
				for ( uint32_t iEntry = 0; iEntry < nCount; ++iEntry ) {
					if ( nSparseInverse == 0 ) {
						keyWriter.emplace_next_reserved( pOrdered[iEntry].key );
					}
					valueWriter.emplace_next_reserved( pOrdered[iEntry].value );
				}
				if ( nSparseInverse == 0 ) {
					eResult = keyWriter.commit();
					if ( !eResult ) {
						return eResult;
					}
				}
				eResult = valueWriter.commit();
				if ( !eResult ) {
					return eResult;
				}
				if constexpr ( bAccelerateSparse && sizeof( Key ) <= 4 ) {
					if ( nSparseInverse == 0 && nCount >= 1024 ) {
						const uint32_t nBuckets = nCount / 8 < 2048 ? nCount / 8 : 2048;
						const uint32_t nSpan = static_cast<uint32_t>( nDifference );
						while ( ( nSpan >> nDirectoryShift ) >= nBuckets ) {
							++nDirectoryShift;
						}
						const uint32_t nDirectorySize = ( nSpan >> nDirectoryShift ) + 2;
						// Optional sparse index. A failed auxiliary allocation leaves the
						// exact sorted lookup available without changing build semantics.
						if ( newDirectory.resize( nDirectorySize ) == true ) {
							nDirectoryLast = nDirectorySize - 1;
							uint32_t iEntry = 0;
							for ( uint32_t iBucket = 0; iBucket < nDirectorySize; ++iBucket ) {
								while ( iEntry < nCount && ( static_cast<uint32_t>( pOrdered[iEntry].key - nSparseFirst ) >> nDirectoryShift ) < iBucket ) {
									++iEntry;
								}
								newDirectory[iBucket] = iEntry;
							}
						}
					}
				}
			}
		}
		m_direct = std::move( newDirect );
		m_keys = std::move( newKeys );
		m_values = std::move( newValues );
		if constexpr ( bAccelerateSparse ) {
			this->m_directory = std::move( newDirectory );
			this->m_nSparseFirst = nSparseFirst;
			this->m_nSparseShift = nSparseShift;
			this->m_nDirectoryShift = nDirectoryShift;
			this->m_nDirectoryLast = nDirectoryLast;
			this->m_nSparseInverse = nSparseInverse;
		}
		m_bDense = bDense;
		m_nSize = nCount;
		return true;
	}

	const V *find( Key nKey ) const noexcept
	{
		if constexpr ( bAccelerateSparse && sizeof( Key ) <= 4 ) {
			if ( this->m_nSparseInverse != 0 ) {
				const uint32_t nDelta = static_cast<uint32_t>( nKey ) - static_cast<uint32_t>( this->m_nSparseFirst );
				const uint32_t nProduct = nDelta * this->m_nSparseInverse;
				const uint32_t nShift = this->m_nSparseShift;
				const uint32_t iRank = ( nProduct >> nShift ) | ( nProduct << ( ( 0u - nShift ) & 31u ) );
				return iRank < m_nSize ? m_values.data() + iRank : nullptr;
			}
		}
		if ( m_bDense ) {
			return m_direct.find( nKey );
		}
		if constexpr ( bAccelerateSparse ) {
			if constexpr ( sizeof( Key ) <= 4 ) {
				if ( this->m_nDirectoryLast != 0 ) {
					return find_sparse( nKey );
				}
			}
			const uint32_t iBegin = find_index( nKey );
			return iBegin < m_keys.size() && m_keys[iBegin] == nKey ? &m_values[iBegin] : nullptr;
		} else {
			const uint32_t iBegin = find_index( nKey );
			return iBegin < m_keys.size() && m_keys[iBegin] == nKey ? &m_values[iBegin] : nullptr;
		}
	}

	bool contains( Key nKey ) const noexcept
	{
		if ( m_bDense ) {
			return m_direct.contains( nKey );
		}
		if constexpr ( bAccelerateSparse ) {
			return find( nKey ) != nullptr;
		} else {
			const uint32_t iBegin = find_index( nKey );
			return iBegin < m_keys.size() && m_keys[iBegin] == nKey;
		}
	}

	uint32_t count( Key nKey ) const noexcept
	{
		return contains( nKey ) ? 1u : 0u;
	}

	V get_or( Key nKey, const V& rFallback ) const
	{
		const V *pValue = find( nKey );
		return pValue != nullptr ? *pValue : rFallback;
	}

	const V& at( Key nKey ) const
	{
		const V *pValue = find( nKey );
		if ( pValue == nullptr ) {
			SIR_ASSERT( pValue != nullptr && "SIRFrozenIntegerMap::at: key not found" );
			std::abort();
		}
		return *pValue;
	}

	const V& operator[]( Key nKey ) const
	{
		return at( nKey );
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	constexpr bool empty( void ) const noexcept
	{
		return m_nSize == 0;
	}

	constexpr bool uses_direct_index( void ) const noexcept
	{
		return m_bDense;
	}

	size_t retained_bytes( void ) const noexcept
	{
		size_t nBytes =
			m_direct.retained_bytes() + static_cast<size_t>( m_keys.capacity() ) * sizeof( Key ) + static_cast<size_t>( m_values.capacity() ) * sizeof( V );
		if constexpr ( bAccelerateSparse ) {
			nBytes += static_cast<size_t>( this->m_directory.capacity() ) * sizeof( uint32_t );
		}
		return nBytes;
	}

private:
	uint32_t find_index( Key nKey ) const noexcept
	{
		if constexpr ( sizeof( Key ) == 4 ) {
			return SIRAlgorithms::lowerBoundBlocked32( m_keys.data(), m_keys.size(), nKey, std::less<Key>{} );
		}
		return SIRAlgorithms::lowerBoundPower2( m_keys.data(), m_keys.size(), nKey, std::less<Key>{} );
	}

	SIR_FORCEINLINE const V *find_sparse( Key nKey ) const noexcept
	{
		const Key *pKeys = m_keys.data();
		uint32_t iFirst = 0;
		uint32_t iEnd = m_nSize;
		if constexpr ( bAccelerateSparse && sizeof( Key ) <= 4 ) {
			const uint32_t nDelta = static_cast<uint32_t>( nKey ) - static_cast<uint32_t>( this->m_nSparseFirst );

			if ( this->m_nDirectoryLast != 0 ) {
				const uint32_t iBucket = nDelta >> this->m_nDirectoryShift;
				if ( iBucket >= this->m_nDirectoryLast ) {
					return nullptr;
				}
				const uint32_t *pDirectory = this->m_directory.data();
				iFirst = pDirectory[iBucket];
				iEnd = pDirectory[iBucket + 1];
			}
		}
		const uint32_t nCount = iEnd - iFirst;
		if ( nCount == 0 ) {
			return nullptr;
		}
		uint32_t iRank;
		if constexpr ( sizeof( Key ) == 4 ) {
			iRank = iFirst + SIRAlgorithms::lowerBoundBlocked32( pKeys + iFirst, nCount, nKey, std::less<Key>{} );
		} else {
			iRank = iFirst + SIRAlgorithms::lowerBoundPower2( pKeys + iFirst, nCount, nKey, std::less<Key>{} );
		}
		return iRank < iEnd && pKeys[iRank] == nKey ? m_values.data() + iRank : nullptr;
	}

	const SIRContainerAllocator *m_pAllocator = nullptr;
	SIRDirectIntegerMap<V, Key> m_direct;
	SIRVector<Key> m_keys;
	SIRVector<V> m_values;
	bool m_bDense = false;
	uint32_t m_nSize = 0;
};
#endif // __SIR_FROZENINTEGERMAP_H__
