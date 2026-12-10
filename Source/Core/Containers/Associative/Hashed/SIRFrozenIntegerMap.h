// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_FROZEN_INTEGER_MAP_H__
#define __SIR_FROZEN_INTEGER_MAP_H__

#include <Core/Algorithms/SIRBitOps.h>
#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/SIMD/SIRSIMD.h>
#include <Core/SIRPCH.h>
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
	explicit SIRFrozenIntegerMapSparseStorage( const SIRContainerAllocator * ) noexcept
	{
	}
};

template <typename Key>
class SIRFrozenIntegerMapSparseStorage<Key, true>
{
protected:
	explicit SIRFrozenIntegerMapSparseStorage( const SIRContainerAllocator *pAllocator ) noexcept
		: m_directory( pAllocator )
	{
	}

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
	static_assert(
		std::is_nothrow_copy_constructible<V>::value && std::is_nothrow_move_constructible<V>::value && std::is_nothrow_copy_assignable<V>::value &&
			std::is_nothrow_move_assignable<V>::value,
		"Frozen values require nonthrowing copy/move"
	);

public:
	struct Entry
	{
		Key key;
		V value;
	};

	struct EntryLess
	{
		bool operator()( const Entry& rLeft, const Entry& rRight ) const noexcept
		{
			return rLeft.key < rRight.key;
		}
	};

	explicit SIRFrozenIntegerMap( const SIRContainerAllocator *pAllocator ) noexcept
		: SIRFrozenIntegerMapSparseStorage<Key, bAccelerateSparse>( pAllocator ),
		  m_pAllocator( pAllocator ),
		  m_direct( pAllocator ),
		  m_keys( pAllocator ),
		  m_values( pAllocator )
	{
	}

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

	uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	bool empty( void ) const noexcept
	{
		return m_nSize == 0;
	}

	bool uses_direct_index( void ) const noexcept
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
#endif // __SIR_FROZEN_INTEGER_MAP_H__
