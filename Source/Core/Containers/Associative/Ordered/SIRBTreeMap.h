// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIRBTREEMAP_H__
#define __SIRBTREEMAP_H__

#include <Core/Algorithms/SIRBitOps.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/Containers/Detail/SIRSequenceOps.h>

#include <Core/Containers/Detail/SIROrderedIndexOps.h>
#include <Core/SIMD/SIRSIMD.h>
#include <Core/Containers/Detail/SIRIndexViewOps.h>
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Containers/Associative/Ordered/SIRBTreeLeafStorage.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <cassert>
#include <cstdint>
#include <functional>
#include <iterator>
#include <new>
#include <type_traits>
#include <utility>

// Cache-oriented B+ leaf map. Leaves hold exactly their constructed entries,
// without optional-per-slot state. The directory has one fence per leaf for
// trivially-copyable keys. Split/merge operations preserve leaf addresses.
template <typename K, typename V, typename Less = std::less<K>, auto nLeafSize = 32, bool bKeyOnly = false, bool bGapLeaves = false>
class SIRBTreeMap
{
	static constexpr uint32_t LEAF_SIZE = SIRTemplateExtent<nLeafSize>::template as<uint32_t>();
	static constexpr uint32_t LEAVES_PER_POOL_GROUP = 16;
	static constexpr uint32_t POOL_DIRECT_THRESHOLD = 16;
	static constexpr uint32_t POOL_DIRECT_HANDLE = UINT32_MAX;
	static constexpr bool CACHE_LEAF_KEYS =
		!bKeyOnly && ( sizeof( V ) >= 64 || std::is_pointer<V>::value ) && std::is_trivially_copyable<K>::value && std::is_default_constructible<K>::value;
	static constexpr uint32_t PREFIX_BITS = 8;
	static constexpr uint32_t PREFIX_COUNT = 1u << PREFIX_BITS;
	static constexpr bool SIMD_DIRECTORY = ( std::is_same<K, int32_t>::value || std::is_same<K, uint32_t>::value ) && std::is_same<Less, std::less<K>>::value;
	static constexpr bool NUMERIC_INDEX_SUPPORTED =
		std::is_integral<K>::value && std::is_unsigned<K>::value && sizeof( K ) <= 4 && std::is_same<Less, std::less<K>>::value;

public:
	using Entry = std::conditional_t<bKeyOnly, K, std::pair<K, V>>;

	struct Leaf : SIRInlineKeyPlane<K, LEAF_SIZE, CACHE_LEAF_KEYS>, SIRGapStoragePosition<bGapLeaves>
	{
		alignas( Entry ) unsigned char m_szEntries[sizeof( Entry ) * LEAF_SIZE]{};
		uint32_t nCount = 0;
		uint32_t m_nPoolHandle = POOL_DIRECT_HANDLE;

		const K *hot_keys( void ) const noexcept
		{
			if constexpr ( CACHE_LEAF_KEYS ) {
				return this->keys();
			}
			return nullptr;
		}

		Leaf( void ) noexcept = default;
		Leaf( const Leaf& ) = delete;
		Leaf& operator=( const Leaf& ) = delete;

		~Leaf( void ) noexcept
		{
			truncate( 0 );
		}

		uint32_t contiguous_run( uint32_t iFirst, uint32_t iLast ) const noexcept
		{
			if constexpr ( bGapLeaves ) {
				const uint32_t iGap = this->gap_position( nCount );
				if ( iFirst < iGap && iGap < iLast && nCount < LEAF_SIZE ) {
					return iGap - iFirst;
				}
			}
			return iLast - iFirst;
		}

		uint32_t physical_index( uint32_t iEntry ) const noexcept
		{
			if constexpr ( bGapLeaves ) {
				if ( iEntry >= this->gap_position( nCount ) ) {
					return iEntry + LEAF_SIZE - nCount;
				}
			}
			return iEntry;
		}

		void move_gap( uint32_t iPosition ) noexcept
		{
			if constexpr ( bGapLeaves ) {
				SIRGapStorageOps::move( reinterpret_cast<Entry *>( m_szEntries ), this->gap_position( nCount ), iPosition, LEAF_SIZE - nCount );
				this->set_gap_position( iPosition );
			}
		}

		Entry& at( uint32_t iEntry ) noexcept
		{
			return *std::launder( reinterpret_cast<Entry *>( m_szEntries + static_cast<size_t>( physical_index( iEntry ) ) * sizeof( Entry ) ) );
		}

		const Entry& at( uint32_t iEntry ) const noexcept
		{
			return *std::launder( reinterpret_cast<const Entry *>( m_szEntries + static_cast<size_t>( physical_index( iEntry ) ) * sizeof( Entry ) ) );
		}

		void append_moved( Entry&& rEntry ) noexcept
		{
			SIR_ASSERT( nCount < LEAF_SIZE );
			move_gap( nCount );
			const uint32_t iNew = nCount;
			new ( &m_szEntries[static_cast<size_t>( iNew ) * sizeof( Entry )] ) Entry( std::move( rEntry ) );
			++nCount;
			this->set_gap_position( nCount );
			if constexpr ( CACHE_LEAF_KEYS ) {
				this->set_key( iNew, key_of( at( iNew ) ) );
			}
		}

		void truncate( uint32_t nSize ) noexcept
		{
			SIR_ASSERT( nSize <= nCount );
			if ( nSize != nCount ) {
				move_gap( nCount );
				SIRLifetimeOps<Entry>::destroy( &at( nSize ), nCount - nSize );
				nCount = nSize;
				this->set_gap_position( nSize );
			}
		}

		void append_copied_range( const Entry *pEntries, uint32_t nEntries )
		{
			SIR_ASSERT( nEntries <= LEAF_SIZE - nCount );
			move_gap( nCount );
			if constexpr ( std::is_nothrow_copy_constructible<Entry>::value ) {
				SIRLifetimeOps<Entry>::copy_construct_range( reinterpret_cast<Entry *>( m_szEntries ) + nCount, pEntries, nEntries );
				if constexpr ( CACHE_LEAF_KEYS ) {
					for ( uint32_t iEntry = 0; iEntry < nEntries; ++iEntry ) {
						this->set_key( nCount + iEntry, key_of( pEntries[iEntry] ) );
					}
				}
				nCount += nEntries;
				this->set_gap_position( nCount );
			} else {
				for ( uint32_t i = 0; i < nEntries; ++i ) {
					const uint32_t iNew = nCount;
					new ( m_szEntries + static_cast<size_t>( iNew ) * sizeof( Entry ) ) Entry( pEntries[i] );
					++nCount;
					this->set_gap_position( nCount );
					if constexpr ( CACHE_LEAF_KEYS ) {
						this->set_key( iNew, key_of( at( iNew ) ) );
					}
				}
			}
		}

		void transfer_suffix( Leaf& rSource, uint32_t iStart ) noexcept
		{
			SIR_ASSERT( iStart <= rSource.nCount );
			const uint32_t nTransfer = rSource.nCount - iStart;
			SIR_ASSERT( nTransfer <= LEAF_SIZE - nCount );
			if ( nTransfer == 0 ) {
				return;
			}
			move_gap( nCount );
			rSource.move_gap( rSource.nCount );
			SIRLifetimeOps<Entry>::relocate( reinterpret_cast<Entry *>( m_szEntries ) + nCount, &rSource.at( iStart ), nTransfer );
			SIRLifetimeOps<Entry>::destroy_source_after_relocate( &rSource.at( iStart ), nTransfer );
			if constexpr ( CACHE_LEAF_KEYS ) {
				this->copy_keys_from( rSource, nCount, iStart, nTransfer );
			}
			nCount += nTransfer;
			this->set_gap_position( nCount );
			rSource.nCount = iStart;
			rSource.set_gap_position( iStart );
		}

		void transfer_suffix_inserted( Leaf& rSource, uint32_t iStart, uint32_t iPosition, Entry&& rEntry ) noexcept
		{
			SIR_ASSERT( nCount == 0 && iStart <= iPosition && iPosition <= rSource.nCount );
			rSource.move_gap( rSource.nCount );
			Entry *pEntries = reinterpret_cast<Entry *>( m_szEntries );
			const uint32_t nPrefix = iPosition - iStart;
			const uint32_t nSuffix = rSource.nCount - iPosition;
			if ( nPrefix != 0 ) {
				SIRLifetimeOps<Entry>::relocate( pEntries, &rSource.at( iStart ), nPrefix );
			}
			new ( pEntries + nPrefix ) Entry( std::move( rEntry ) );
			if ( nSuffix != 0 ) {
				SIRLifetimeOps<Entry>::relocate( pEntries + nPrefix + 1, &rSource.at( iPosition ), nSuffix );
			}
			if constexpr ( CACHE_LEAF_KEYS ) {
				this->copy_keys_from( rSource, 0, iStart, nPrefix );
				this->set_key( nPrefix, key_of( pEntries[nPrefix] ) );
				this->copy_keys_from( rSource, nPrefix + 1, iPosition, nSuffix );
			}
			SIRLifetimeOps<Entry>::destroy_source_after_relocate( &rSource.at( iStart ), nPrefix + nSuffix );
			nCount = nPrefix + nSuffix + 1;
			this->set_gap_position( nCount );
			rSource.nCount = iStart;
			rSource.set_gap_position( iStart );
		}

		// Reconstruct scalar pairs with their trivial copy constructor. The
		// public pair type is unchanged; no byte relocation of nontrivial pairs.
		static SIR_FORCEINLINE void shift_entry( Entry& rDestination, Entry& rSource ) noexcept
		{
			if constexpr ( !bKeyOnly && std::is_scalar<K>::value && std::is_scalar<V>::value && std::is_trivially_copy_constructible<Entry>::value &&
						   std::is_trivially_destructible<Entry>::value ) {
				new ( &rDestination ) Entry( rSource );
			} else {
				rDestination = std::move( rSource );
			}
		}

		void insert_moved( uint32_t iPosition, Entry&& rEntry ) noexcept
		{
			SIR_ASSERT( iPosition <= nCount && nCount < LEAF_SIZE );
			if constexpr ( bGapLeaves ) {
				move_gap( iPosition );
				new ( m_szEntries + size_t( iPosition ) * sizeof( Entry ) ) Entry( std::move( rEntry ) );
				if constexpr ( CACHE_LEAF_KEYS ) {
					this->shift_keys( iPosition + 1, iPosition, nCount - iPosition );
				}
				++nCount;
				this->set_gap_position( iPosition + 1 );
				if constexpr ( CACHE_LEAF_KEYS ) {
					this->set_key( iPosition, key_of( at( iPosition ) ) );
				}
				return;
			}
			if ( iPosition == nCount ) {
				append_moved( std::move( rEntry ) );
				return;
			}

			append_moved( std::move( at( nCount - 1 ) ) );
			if constexpr ( std::is_trivially_copyable<Entry>::value ) {
				SIRMemoryOps::moveBytes( &at( iPosition + 1 ), &at( iPosition ), static_cast<size_t>( nCount - 2 - iPosition ) * sizeof( Entry ) );
			} else {
				for ( uint32_t iEntry = nCount - 2; iEntry > iPosition; --iEntry ) {
					shift_entry( at( iEntry ), at( iEntry - 1 ) );
				}
			}
			at( iPosition ) = std::move( rEntry );
			if constexpr ( CACHE_LEAF_KEYS ) {
				this->shift_keys( iPosition + 1, iPosition, nCount - 2 - iPosition );
				this->set_key( iPosition, key_of( at( iPosition ) ) );
			}
		}

		// The boundary entry has been moved to a neighboring leaf, but its
		// lifetime has not ended. Shift only the prefix that precedes insertion.
		void replace_moved_first( uint32_t iPosition, Entry&& rEntry ) noexcept
		{
			SIR_ASSERT( iPosition != 0 && iPosition <= nCount );
			const uint32_t nMove = iPosition - 1;
			if constexpr ( std::is_trivially_copyable<Entry>::value ) {
				if ( nMove != 0 ) {
					SIRMemoryOps::moveBytes( &at( 0 ), &at( 1 ), size_t( nMove ) * sizeof( Entry ) );
				}
			} else {
				for ( uint32_t iEntry = 0; iEntry < nMove; ++iEntry ) {
					shift_entry( at( iEntry ), at( iEntry + 1 ) );
				}
			}
			at( nMove ) = std::move( rEntry );
			if constexpr ( CACHE_LEAF_KEYS ) {
				this->shift_keys( 0, 1, nMove );
				this->set_key( nMove, key_of( at( nMove ) ) );
			}
		}

		void replace_moved_last( uint32_t iPosition, Entry&& rEntry ) noexcept
		{
			SIR_ASSERT( iPosition < nCount );
			const uint32_t nMove = nCount - 1 - iPosition;
			if constexpr ( std::is_trivially_copyable<Entry>::value ) {
				if ( nMove != 0 ) {
					SIRMemoryOps::moveBytes( &at( iPosition + 1 ), &at( iPosition ), size_t( nMove ) * sizeof( Entry ) );
				}
			} else {
				for ( uint32_t iEntry = nCount - 1; iEntry > iPosition; --iEntry ) {
					shift_entry( at( iEntry ), at( iEntry - 1 ) );
				}
			}
			at( iPosition ) = std::move( rEntry );
			if constexpr ( CACHE_LEAF_KEYS ) {
				this->shift_keys( iPosition + 1, iPosition, nMove );
				this->set_key( iPosition, key_of( at( iPosition ) ) );
			}
		}

		void erase_at( uint32_t iPosition ) noexcept
		{
			SIR_ASSERT( iPosition < nCount );
			if constexpr ( bGapLeaves ) {
				move_gap( iPosition );
				at( iPosition ).~Entry();
				if constexpr ( CACHE_LEAF_KEYS ) {
					this->shift_keys( iPosition, iPosition + 1, nCount - iPosition - 1 );
				}
				--nCount;
				return;
			}
			if constexpr ( std::is_trivially_copyable<Entry>::value ) {
				if ( iPosition + 1 < nCount ) {
					SIRMemoryOps::moveBytes( &at( iPosition ), &at( iPosition + 1 ), static_cast<size_t>( nCount - iPosition - 1 ) * sizeof( Entry ) );
				}
			} else {
				for ( uint32_t iEntry = iPosition + 1; iEntry < nCount; ++iEntry ) {
					shift_entry( at( iEntry - 1 ), at( iEntry ) );
				}
			}
			if constexpr ( CACHE_LEAF_KEYS ) {
				this->shift_keys( iPosition, iPosition + 1, nCount - iPosition - 1 );
			}
			pop_back();
		}

		void pop_back( void ) noexcept
		{
			SIR_ASSERT( nCount != 0 );
			if constexpr ( bGapLeaves ) {
				erase_at( nCount - 1 );
			} else {
				--nCount;
				at( nCount ).~Entry();
			}
		}
	};

	struct LeafPoolGroup
	{
		alignas( Leaf ) unsigned char m_szLeaves[sizeof( Leaf ) * LEAVES_PER_POOL_GROUP];
		uint32_t m_nUsedMask = 0;
	};

	class const_iterator
	{
	public:
		using iterator_category = std::forward_iterator_tag;
		using value_type = Entry;
		using reference = const Entry&;
		using pointer = const Entry *;

		const_iterator( const SIRBTreeMap *pOwner, uint32_t iLeaf, uint32_t iItem ) noexcept
			: m_pOwner( pOwner ),
			  m_iLeaf( iLeaf ),
			  m_iItem( iItem )
		{
			advance_leaf();
		}

		reference operator*( void ) const noexcept
		{
			return m_pLeaf->at( m_iItem );
		}

		pointer operator->( void ) const noexcept
		{
			return &operator*();
		}

		const_iterator& operator++( void ) noexcept
		{
			++m_iItem;
			advance_leaf();
			return *this;
		}

		const_iterator operator++( int ) noexcept
		{
			const_iterator old = *this;
			++*this;
			return old;
		}

		bool operator==( const const_iterator& rOther ) const noexcept
		{
			return m_pOwner == rOther.m_pOwner && m_iLeaf == rOther.m_iLeaf && m_iItem == rOther.m_iItem;
		}

		bool operator!=( const const_iterator& rOther ) const noexcept
		{
			return !( *this == rOther );
		}

	private:
		void advance_leaf( void ) noexcept
		{
			if ( m_pLeaf != nullptr && m_iItem < m_pLeaf->nCount ) {
				return;
			}
			while ( m_iLeaf < m_pOwner->m_leaves.size() ) {
				m_pLeaf = m_pOwner->m_leaves[m_iLeaf];
				if ( m_iItem < m_pLeaf->nCount ) {
					return;
				}
				++m_iLeaf;
				m_iItem = 0;
			}
			m_pLeaf = nullptr;
		}

		const SIRBTreeMap *m_pOwner;
		uint32_t m_iLeaf;
		uint32_t m_iItem;
		const Leaf *m_pLeaf = nullptr;
	};

	using iterator = const_iterator;

	explicit SIRBTreeMap( const SIRContainerAllocator *pAllocator, Less less = Less() )
		: m_pAllocator( pAllocator ),
		  m_leaves( pAllocator ),
		  m_fences( pAllocator ),
		  m_poolGroups( pAllocator ),
		  m_numericBuckets( pAllocator ),
		  m_prefixFences( pAllocator ),
		  m_less( std::move( less ) )
	{
		static_assert( LEAF_SIZE >= 4 && ( LEAF_SIZE % 2 ) == 0, "Even B+ leaf size required" );
		static_assert(
			std::is_nothrow_move_constructible<Entry>::value && std::is_nothrow_move_assignable<Entry>::value,
			"B+ leaf shifts require noexcept key/value relocation"
		);
	}

	~SIRBTreeMap( void ) noexcept
	{
		clear();
	}

	SIRBTreeMap( const SIRBTreeMap& ) = delete;
	SIRBTreeMap& operator=( const SIRBTreeMap& ) = delete;

	uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	bool empty( void ) const noexcept
	{
		return m_nSize == 0;
	}

	uint32_t leaf_count( void ) const noexcept
	{
		return m_leaves.size();
	}

	const_iterator begin( void ) const noexcept
	{
		return const_iterator( this, 0, 0 );
	}

	const_iterator end( void ) const noexcept
	{
		return const_iterator( this, m_leaves.size(), 0 );
	}

	V *find( const K& rKey ) noexcept
	{
		static_assert( !bKeyOnly, "Key-only storage exposes membership, not a mapped value" );
		Entry *pEntry = find_entry( rKey );
		return pEntry != nullptr ? &pEntry->second : nullptr;
	}

	const V *find( const K& rKey ) const noexcept
	{
		return const_cast<SIRBTreeMap *>( this )->find( rKey );
	}

	bool contains( const K& rKey ) const noexcept
	{
		return const_cast<SIRBTreeMap *>( this )->find_entry( rKey ) != nullptr;
	}

	// Prepared numeric index: a 256-way root, with smaller radix nodes only
	// for buckets that would otherwise require a long fence search. Mutation
	// that changes routing or extends its key domain invalidates the index.
	bool try_prepare_numeric_lookup( void )
	{
		if constexpr ( !NUMERIC_INDEX_SUPPORTED ) {
			return false;
		} else {
			m_bNumericPrepared = false;
			m_numericBuckets.clear();
			if ( m_leaves.size() < 32 ) {
				return true;
			}

			// A regular fence progression needs only one record. The last leaf
			// may be partially filled; every earlier fence must match the stride.
			const uint32_t nFences = m_fences.size();
			const uint32_t nFirstFence = static_cast<uint32_t>( m_fences[0] );
			const uint32_t nStride = static_cast<uint32_t>( m_fences[1] ) - nFirstFence;
			bool bRegular = nStride != 0;
			for ( uint32_t iFence = 2; bRegular && iFence < nFences - 1; ++iFence ) {
				bRegular = static_cast<uint32_t>( m_fences[iFence] ) - static_cast<uint32_t>( m_fences[iFence - 1] ) == nStride;
			}
			if ( bRegular && static_cast<uint32_t>( m_fences[nFences - 1] ) - static_cast<uint32_t>( m_fences[nFences - 2] ) <= nStride ) {
				const bool eResize = m_numericBuckets.resize( 1 );
				if ( !eResize ) {
					return eResize;
				}
				m_nNumericMinimum = nFirstFence;
				m_nNumericMaximum = static_cast<uint32_t>( m_fences[nFences - 1] );
				const bool bPowerOfTwo = ( nStride & ( nStride - 1 ) ) == 0;
				m_nNumericShift = bPowerOfTwo ? SIRBitOps::firstBit( nStride ) : 32u;
				m_numericBuckets[0] = { bPowerOfTwo ? 0u : static_cast<uint32_t>( ( ( uint64_t( 1 ) << 32 ) + nStride - 1 ) / nStride ), nStride, UINT32_MAX };
				m_bNumericPrepared = true;
				return true;
			}

			const uint32_t nMinimum = static_cast<uint32_t>( key_of( m_leaves[0]->at( 0 ) ) );
			const uint32_t nMaximum = static_cast<uint32_t>( m_fences[m_fences.size() - 1] );
			const uint64_t nSpan = uint64_t( nMaximum ) - nMinimum + 1;
			const uint32_t nShift = nSpan <= 256 ? 0 : SIRBitOps::lastBit( nSpan - 1 ) - 7;
			const NumericBuild build{ nMinimum, nShift, 256, 0, m_fences.size() };
			const bool eResult = build_numeric_node( build );
			if ( !eResult ) {
				m_numericBuckets.clear();
				return eResult;
			}

			m_nNumericMinimum = nMinimum;
			m_nNumericMaximum = nMaximum;
			m_nNumericShift = nShift;
			m_bNumericPrepared = true;
			return true;
		}
	}

	bool insert( const K& rKey, const V& rValue )
	{
		return insert_impl<false>( rKey, rValue );
	}

	// Produce a scalar payload only after uniqueness is established.
	// The factory owns rollback until this operation succeeds.
	template <typename Factory>
	bool try_insert_generated( const K& rKey, Factory& rFactory )
	{
		static_assert( !bKeyOnly && std::is_scalar<V>::value, "Generated insertion requires a scalar-valued index" );
		return insert_impl<true>( rKey, rFactory );
	}

private:
	template <bool GENERATED, typename ValueArg>
	bool insert_impl( const K& rKey, ValueArg& rValue )
	{
		uint32_t iLeaf = 0;
		uint32_t iPosition = 0;
		if ( !m_leaves.empty() ) {
			iLeaf = find_leaf( rKey );
			const bool bAppend = iLeaf == m_leaves.size();
			if ( bAppend ) {
				--iLeaf;
			}
			iPosition = bAppend ? m_leaves[iLeaf]->nCount : find_item( *m_leaves[iLeaf], rKey );
			if ( iPosition < m_leaves[iLeaf]->nCount && equal( key_of( m_leaves[iLeaf]->at( iPosition ) ), rKey ) ) {
				return false;
			}
		}
		if constexpr ( GENERATED ) {
			V pValue{};
			const bool eResult = rValue( &pValue );
			if ( !eResult ) {
				return eResult;
			}
			return insert_at( iLeaf, iPosition, make_entry( rKey, pValue ) );
		} else {
			return insert_at( iLeaf, iPosition, make_entry( rKey, rValue ) );
		}
	}

	SIR_FORCEINLINE bool insert_into_leaf( Leaf& rLeaf, uint32_t iLeaf, uint32_t iPosition, Entry&& staged )
	{
		const bool bFenceChanged = iPosition == rLeaf.nCount;
		if constexpr ( NUMERIC_INDEX_SUPPORTED ) {
			if ( m_bNumericPrepared && key_of( staged ) < m_nNumericMinimum ) {
				m_bNumericPrepared = false;
			}
		}
		rLeaf.insert_moved( iPosition, std::move( staged ) );
		if constexpr ( std::is_trivially_copyable<K>::value ) {
			// A fence is an upper separator, not necessarily a live key.
			// Insertions inside its range do not change directory routing.
			if ( bFenceChanged && m_less( m_fences[iLeaf], key_of( rLeaf.at( rLeaf.nCount - 1 ) ) ) ) {
				update_fence( iLeaf );
			}
		}
		++m_nSize;
		return true;
	}

	SIR_NOINLINE bool insert_full_leaf( uint32_t iLeaf, uint32_t iPosition, Entry&& staged )
	{
		if ( try_redistribute( iLeaf, iPosition, staged ) ) {
			m_bNumericPrepared = false;
			++m_nSize;
			return true;
		}
		if ( ( iLeaf == m_leaves.size() - 1 && iPosition == LEAF_SIZE ) || ( iLeaf == 0 && iPosition == 0 ) ) {
			return insert_boundary( iLeaf, iPosition, std::move( staged ) );
		}
		return split_leaf_and_insert( iLeaf, iPosition, std::move( staged ) );
	}

	SIR_FORCEINLINE bool insert_at( uint32_t iLeaf, uint32_t iPosition, Entry&& staged )
	{
		if ( m_leaves.empty() ) {
			return insert_initial( std::move( staged ) );
		}
		Leaf& rLeaf = *m_leaves[iLeaf];
		if ( rLeaf.nCount == LEAF_SIZE ) {
			return insert_full_leaf( iLeaf, iPosition, std::move( staged ) );
		}
		return insert_into_leaf( rLeaf, iLeaf, iPosition, std::move( staged ) );
	}

public:
	// Streaming append for strictly increasing keys. Avoids directory search and
	// pays for directory growth only when the rightmost leaf is full.
	bool try_append_increasing( const K& rKey, const V& rValue )
	{
		if ( m_leaves.empty() ) {
			return insert_initial( make_entry( rKey, rValue ) );
		}
		const uint32_t iLast = m_leaves.size() - 1;
		Leaf& rLast = *m_leaves[iLast];
		if ( !m_less( key_of( rLast.at( rLast.nCount - 1 ) ), rKey ) ) {
			return false;
		}

		Entry staged = make_entry( rKey, rValue );
		if ( rLast.nCount == LEAF_SIZE ) {
			return insert_boundary( iLast, LEAF_SIZE, std::move( staged ) );
		}
		rLast.append_moved( std::move( staged ) );
		m_bNumericPrepared = false;
		update_fence( iLast );
		++m_nSize;
		return true;
	}

	bool erase( const K& rKey ) noexcept
	{
		return erase_impl<false>( rKey, nullptr );
	}

	// Extract pointer-valued payloads before destroying their index entry.
	bool erase_pointer( const K& rKey, V *pRemoved ) noexcept
	{
		static_assert( std::is_pointer<V>::value, "Pointer extraction requires pointer-valued entries" );
		return pRemoved != nullptr && erase_impl<true>( rKey, pRemoved );
	}

	bool erase_scalar( const K& rKey, V *pRemoved ) noexcept
	{
		static_assert( std::is_scalar<V>::value, "Scalar extraction requires scalar-valued entries" );
		return pRemoved != nullptr && erase_impl<true>( rKey, pRemoved );
	}

private:
	template <bool EXTRACT>
	bool erase_impl( const K& rKey, V *pRemoved ) noexcept
	{
		const uint32_t iLeaf = find_leaf( rKey );
		if ( iLeaf >= m_leaves.size() ) {
			return false;
		}
		Leaf& rLeaf = *m_leaves[iLeaf];
		const uint32_t iPosition = find_item( rLeaf, rKey );
		if ( iPosition == rLeaf.nCount || !equal( key_of( rLeaf.at( iPosition ) ), rKey ) ) {
			return false;
		}

		if constexpr ( EXTRACT ) {
			*pRemoved = rLeaf.at( iPosition ).second;
		}
		rLeaf.erase_at( iPosition );
		--m_nSize;
		if ( rLeaf.nCount == 0 ) {
			release_empty_leaf( iLeaf );
		} else if ( rLeaf.nCount < LEAF_SIZE / 2 && iLeaf + 1 < m_leaves.size() && rLeaf.nCount + m_leaves[iLeaf + 1]->nCount <= LEAF_SIZE / 2 ) {
			merge_next( iLeaf );
		} else if ( rLeaf.nCount < LEAF_SIZE / 2 && iLeaf > 0 && rLeaf.nCount + m_leaves[iLeaf - 1]->nCount <= LEAF_SIZE / 2 ) {
			merge_next( iLeaf - 1 );
		}
		// Preserve the upper separator on ordinary erasure. Splits, merges,
		// and redistribution still refresh fences when keys cross boundaries.
		return true;
	}

	SIR_NOINLINE void release_empty_leaf( uint32_t iLeaf ) noexcept
	{
		Leaf *pLeaf = m_leaves[iLeaf];
		( void )m_leaves.try_erase_ordered( iLeaf );
		if constexpr ( std::is_trivially_copyable<K>::value ) {
			( void )m_fences.try_erase_ordered( iLeaf );
			rebuild_prefix_fences();
		}
		release_leaf( pLeaf );
	}

public:
	template <typename Visitor>
	void for_each( Visitor&& visitor ) const
	{
		for ( uint32_t iLeaf = 0; iLeaf < m_leaves.size(); ++iLeaf ) {
			const Leaf& rLeaf = *m_leaves[iLeaf];
			for ( uint32_t iItem = 0; iItem < rLeaf.nCount; ++iItem ) {
				const Entry& rEntry = rLeaf.at( iItem );
				if constexpr ( bKeyOnly ) {
					visitor( rEntry );
				} else {
					visitor( rEntry.first, rEntry.second );
				}
			}
		}
	}

	// Merge an already-sorted, unique input range into the tree in one pass.
	// Existing data is unchanged on duplicate keys or allocation failure.
	bool try_insert_sorted_range( const Entry *pSorted, uint32_t nCount )
	{
		if ( nCount == 0 ) {
			return true;
		}
		if ( pSorted == nullptr ) {
			return false;
		}
		if ( nCount > UINT32_MAX - m_nSize ) {
			return false;
		}
#if SIR_CONTAINER_VALIDATE == 1
		for ( uint32_t iEntry = 1; iEntry < nCount; ++iEntry ) {
			if ( !m_less( key_of( pSorted[iEntry - 1] ), key_of( pSorted[iEntry] ) ) ) {
				return false;
			}
		}
#endif

		SIRVector<Entry> merged( m_pAllocator );
		bool eResult = merged.reserve( m_nSize + nCount );
		if ( !eResult ) {
			return eResult;
		}
		SIROrderedMergeOps::RunCursor<Entry> incoming{ pSorted, nCount, 0 };
		for ( uint32_t iLeaf = 0; iLeaf < m_leaves.size(); ++iLeaf ) {
			const Leaf& rLeaf = *m_leaves[iLeaf];
			if ( rLeaf.nCount == 0 ) {
				continue;
			}
			for ( uint32_t iStart = 0; iStart < rLeaf.nCount; ) {
				const uint32_t nRun = rLeaf.contiguous_run( iStart, rLeaf.nCount );
				eResult = SIROrderedMergeOps::merge_run<true>(
					merged, SIROrderedMergeOps::RunCursor<Entry>{ &rLeaf.at( iStart ), nRun, 0 }, incoming, EntryLess{ m_less }
				);
				if ( !eResult ) {
					return eResult;
				}
				iStart += nRun;
			}
		}
		if ( incoming.iNext < nCount ) {
			eResult = append_copied_range( merged, pSorted + incoming.iNext, nCount - incoming.iNext );
			if ( !eResult ) {
				return eResult;
			}
		}
		return try_build_sorted( merged.data(), merged.size() );
	}

	// Remove sorted keys in a linear merge instead of repeating leaf-directory
	// erasures. Missing keys are ignored, like individual erase misses.
	bool try_erase_sorted_range( const K *pSortedKeys, uint32_t nCount, uint32_t *pRemoved = nullptr )
	{
		if ( nCount == 0 ) {
			if ( pRemoved != nullptr ) {
				*pRemoved = 0;
			}
			return true;
		}
		if ( pSortedKeys == nullptr ) {
			return false;
		}
#if SIR_CONTAINER_VALIDATE == 1
		for ( uint32_t iKey = 1; iKey < nCount; ++iKey ) {
			if ( !m_less( pSortedKeys[iKey - 1], pSortedKeys[iKey] ) ) {
				return false;
			}
		}
#endif

		SIRVector<Entry> remaining( m_pAllocator );
		bool eResult = remaining.reserve( m_nSize );
		if ( !eResult ) {
			return eResult;
		}
		uint32_t iKey = 0;
		uint32_t nRemoved = 0;
		for ( uint32_t iLeaf = 0; iLeaf < m_leaves.size(); ++iLeaf ) {
			const Leaf& rLeaf = *m_leaves[iLeaf];
			uint32_t iLocal = 0;
			while ( iLocal < rLeaf.nCount && iKey < nCount ) {
				const K& rCurrent = key_of( rLeaf.at( iLocal ) );
				iKey = lower_bound_keys( pSortedKeys, iKey, nCount, rCurrent );
				if ( iKey == nCount ) {
					break;
				}
				if ( equal( pSortedKeys[iKey], rCurrent ) ) {
					++iLocal;
					++iKey;
					++nRemoved;
					continue;
				}
				const uint32_t iEnd =
					bGapLeaves ? find_item( rLeaf, pSortedKeys[iKey] ) : lower_bound_entries( &rLeaf.at( 0 ), iLocal + 1, rLeaf.nCount, pSortedKeys[iKey] );
				eResult = append_leaf_range( remaining, rLeaf, iLocal, iEnd );
				if ( !eResult ) {
					return eResult;
				}
				iLocal = iEnd;
			}
			if ( iLocal < rLeaf.nCount ) {
				eResult = append_leaf_range( remaining, rLeaf, iLocal, rLeaf.nCount );
				if ( !eResult ) {
					return eResult;
				}
			}
		}
		if ( nRemoved == 0 ) {
			if ( pRemoved != nullptr ) {
				*pRemoved = 0;
			}
			return true;
		}
		eResult = try_build_sorted( remaining.data(), remaining.size() );
		if ( eResult && pRemoved != nullptr ) {
			*pRemoved = nRemoved;
		}
		return eResult;
	}

	// Strong failure guarantee: validate ordering and build replacement leaves
	// before changing the current tree. Useful for cooked/sorted data.
	bool try_build_sorted( const Entry *pSorted, uint32_t nCount )
	{
		if ( nCount != 0 && pSorted == nullptr ) {
			return false;
		}
#if SIR_CONTAINER_VALIDATE == 1
		for ( uint32_t iEntry = 1; iEntry < nCount; ++iEntry ) {
			if ( !m_less( key_of( pSorted[iEntry - 1] ), key_of( pSorted[iEntry] ) ) ) {
				return false;
			}
		}
#endif

		SIRBTreeMap replacement( m_pAllocator, m_less );
		const uint32_t nLeaves = nCount / LEAF_SIZE + static_cast<uint32_t>( nCount % LEAF_SIZE != 0 );
		bool eResult = replacement.m_leaves.reserve( nLeaves );
		if ( !eResult ) {
			return eResult;
		}
		if constexpr ( std::is_trivially_copyable<K>::value ) {
			eResult = replacement.m_fences.reserve( nLeaves );
			if ( !eResult ) {
				return eResult;
			}
		}

		for ( uint32_t iStart = 0; iStart < nCount; ) {
			Leaf *pLeaf = replacement.allocate_leaf();
			if ( pLeaf == nullptr ) {
				return false;
			}
			eResult = replacement.m_leaves.push_back( pLeaf );
			if ( !eResult ) {
				replacement.release_leaf( pLeaf );
				return eResult;
			}

			const uint32_t nBatch = ( nCount - iStart < LEAF_SIZE ) ? nCount - iStart : LEAF_SIZE;
			pLeaf->append_copied_range( pSorted + iStart, nBatch );
			if constexpr ( std::is_trivially_copyable<K>::value ) {
				eResult = replacement.m_fences.emplace_back( key_of( pLeaf->at( pLeaf->nCount - 1 ) ) );
				SIR_ASSERT( eResult );
			}
			iStart += nBatch;
		}

		m_leaves.swap( replacement.m_leaves );
		m_fences.swap( replacement.m_fences );
		m_prefixFences.clear();
		rebuild_prefix_fences();
		m_poolGroups.swap( replacement.m_poolGroups );
		m_numericBuckets.swap( replacement.m_numericBuckets );
		m_bNumericPrepared = false;
		const uint32_t iPreviousPoolHint = m_iPoolHint;
		m_iPoolHint = replacement.m_iPoolHint;
		replacement.m_iPoolHint = iPreviousPoolHint;
		const uint32_t nOldSize = m_nSize;
		m_nSize = nCount;
		replacement.m_nSize = nOldSize;
		return true;
	}

	void clear( void ) noexcept
	{
		for ( uint32_t iLeaf = 0; iLeaf < m_leaves.size(); ++iLeaf ) {
			release_leaf( m_leaves[iLeaf] );
		}
		m_leaves.clear();
		m_fences.clear();
		m_prefixFences.clear();
		m_nFenceScale = 0;
		m_poolGroups.clear();
		m_numericBuckets.clear();
		m_bNumericPrepared = false;
		m_iPoolHint = 0;
		m_nSize = 0;
	}

	// Clear and return retained directory capacity to the caller's allocator.
	void clear_and_release( void ) noexcept
	{
		clear();
		( void )m_leaves.shrink_to_fit();
		( void )m_fences.shrink_to_fit();
		( void )m_prefixFences.shrink_to_fit();
		( void )m_poolGroups.shrink_to_fit();
		( void )m_numericBuckets.shrink_to_fit();
	}

	bool try_compact_directory( void ) noexcept
	{
		bool eResult = m_leaves.shrink_to_fit();
		if ( !eResult ) {
			return eResult;
		}
		eResult = m_fences.shrink_to_fit();
		if ( !eResult ) {
			return eResult;
		}
		eResult = m_poolGroups.shrink_to_fit();
		if ( !eResult ) {
			return eResult;
		}
		eResult = m_prefixFences.shrink_to_fit();
		if ( !eResult ) {
			return eResult;
		}
		return m_numericBuckets.shrink_to_fit();
	}

private:
	Leaf *allocate_leaf( void ) noexcept
	{
		if ( m_leaves.size() < POOL_DIRECT_THRESHOLD || sizeof( Leaf ) > 8192 ) {
			void *pMemory = nullptr;
			if ( SIRRawStorage::tryAllocate( m_pAllocator, sizeof( Leaf ), alignof( Leaf ), &pMemory ) != true ) {
				return nullptr;
			}
			return new ( pMemory ) Leaf();
		}

		uint32_t iGroup = m_iPoolHint;
		LeafPoolGroup *pGroup = nullptr;
		const uint32_t nGroups = m_poolGroups.size();
		uint32_t iVacant = nGroups;
		for ( uint32_t iCandidate = m_iPoolHint; iCandidate < nGroups; ++iCandidate ) {
			LeafPoolGroup *pCandidate = m_poolGroups[iCandidate];
			if ( pCandidate != nullptr && pCandidate->m_nUsedMask != 0xFFFFu ) {
				pGroup = pCandidate;
				iGroup = iCandidate;
				break;
			}
			if ( pCandidate == nullptr ) {
				iVacant = iCandidate;
			}
		}
		if ( pGroup == nullptr ) {
			void *pMemory = nullptr;
			if ( SIRRawStorage::tryAllocate( m_pAllocator, sizeof( LeafPoolGroup ), alignof( LeafPoolGroup ), &pMemory ) != true ) {
				return nullptr;
			}
			LeafPoolGroup *pNewGroup = new ( pMemory ) LeafPoolGroup;
			if ( iVacant == nGroups ) {
				const bool eResult = m_poolGroups.push_back( pNewGroup );
				if ( !eResult ) {
					SIRRawStorage::deallocate( m_pAllocator, pNewGroup, sizeof( LeafPoolGroup ), alignof( LeafPoolGroup ) );
					return nullptr;
				}
				iGroup = nGroups;
			} else {
				iGroup = iVacant;
				m_poolGroups[iGroup] = pNewGroup;
			}
			pGroup = pNewGroup;
		}

		const uint32_t nFreeMask = ~pGroup->m_nUsedMask & 0xFFFFu;
		const uint32_t iSlot = SIRBitOps::firstBit( nFreeMask );
		pGroup->m_nUsedMask |= 1u << iSlot;
		m_iPoolHint = iGroup;
		void *pSlot = &pGroup->m_szLeaves[static_cast<size_t>( iSlot ) * sizeof( Leaf )];
		Leaf *pLeaf = new ( pSlot ) Leaf();
		pLeaf->m_nPoolHandle = ( iGroup << 4 ) | iSlot;
		return pLeaf;
	}

	void release_leaf( Leaf *pLeaf ) noexcept
	{
		const uint32_t nHandle = pLeaf->m_nPoolHandle;
		pLeaf->~Leaf();
		if ( nHandle == POOL_DIRECT_HANDLE ) {
			SIRRawStorage::deallocate( m_pAllocator, pLeaf, sizeof( Leaf ), alignof( Leaf ) );
			return;
		}

		const uint32_t iGroup = nHandle >> 4;
		const uint32_t iSlot = nHandle & 15u;
		LeafPoolGroup *pGroup = m_poolGroups[iGroup];
		SIR_ASSERT( pGroup != nullptr && ( pGroup->m_nUsedMask & ( 1u << iSlot ) ) != 0 );
		pGroup->m_nUsedMask &= ~( 1u << iSlot );
		m_iPoolHint = iGroup;
		if ( pGroup->m_nUsedMask == 0 ) {
			m_poolGroups[iGroup] = nullptr;
			SIRRawStorage::deallocate( m_pAllocator, pGroup, sizeof( LeafPoolGroup ), alignof( LeafPoolGroup ) );
		}
	}

	bool equal( const K& rLeft, const K& rRight ) const
	{
		if constexpr ( std::is_integral<K>::value && std::is_same<Less, std::less<K>>::value ) {
			return rLeft == rRight;
		}
		return !m_less( rLeft, rRight ) && !m_less( rRight, rLeft );
	}

	// Prefix hints narrow the flat directory. Verify their boundaries after
	// a fence update; only topology changes rebuild the hint plane.
	static uint32_t fence_prefix( const K& rKey ) noexcept
	{
		const uint32_t nKey = uint32_t( rKey ) ^ ( std::is_signed<K>::value ? 0x80000000u : 0u );
		return nKey >> ( 32 - PREFIX_BITS );
	}

	void rebuild_prefix_fences( void ) noexcept
	{
		m_bNumericPrepared = false;
		if constexpr ( SIMD_DIRECTORY ) {
			if ( !SIRSIMD::getCapabilities().bAVX2 ) {
				m_prefixFences.clear();
				return;
			}
			const uint32_t nFences = m_fences.size();
			m_nFenceScale = 0;
			if ( nFences >= 16 ) {
				const int64_t nSpan = int64_t( m_fences[nFences - 1] ) - int64_t( m_fences[0] );
				m_nFenceScale = nSpan > 0 ? ( uint64_t( nFences - 1 ) << 32 ) / uint64_t( nSpan ) : 0;
			}
			if ( nFences < 8 || fence_prefix( m_fences[nFences - 1] ) - fence_prefix( m_fences[0] ) < 16 ) {
				m_prefixFences.clear();
				return;
			}
			if ( m_prefixFences.resize( PREFIX_COUNT + 1 ) != true ) {
				m_prefixFences.clear();
				return;
			}
			uint32_t iFence = 0;
			for ( uint32_t iPrefix = 0; iPrefix < PREFIX_COUNT; ++iPrefix ) {
				while ( iFence < nFences && fence_prefix( m_fences[iFence] ) < iPrefix ) {
					++iFence;
				}
				m_prefixFences[iPrefix] = iFence;
			}
			m_prefixFences[PREFIX_COUNT] = nFences;
		}
	}

	struct NumericBucket
	{
		uint32_t iFirst = 0;
		uint32_t iLast = 0;
		uint32_t iChild = UINT32_MAX;
	};

	struct NumericBuild
	{
		uint64_t nStart;
		uint32_t nShift;
		uint32_t nBuckets;
		uint32_t iFirst;
		uint32_t iLast;
	};

	bool build_numeric_node( const NumericBuild& rBuild )
	{
		const uint32_t iBase = m_numericBuckets.size();
		if ( rBuild.nBuckets > UINT32_MAX - iBase ) {
			return false;
		}
		const bool eReserve = m_numericBuckets.resize( iBase + rBuild.nBuckets );
		if ( !eReserve ) {
			return eReserve;
		}

		uint32_t iFence = rBuild.iFirst;
		const uint32_t nLeaves = m_fences.size();
		for ( uint32_t iBucket = 0; iBucket < rBuild.nBuckets; ++iBucket ) {
			const uint64_t nStart = rBuild.nStart + ( uint64_t( iBucket ) << rBuild.nShift );
			const uint64_t nEnd = nStart + ( uint64_t( 1 ) << rBuild.nShift );
			const uint32_t iFirst = iFence;
			while ( iFence < rBuild.iLast && uint64_t( m_fences[iFence] ) < nEnd ) {
				++iFence;
			}

			const uint32_t iRecord = iBase + iBucket;
			m_numericBuckets[iRecord] = { iFirst, iFence < nLeaves ? iFence + 1 : nLeaves, UINT32_MAX };
			if ( iFence - iFirst > 32 && rBuild.nShift != 0 ) {
				const uint32_t nBits = rBuild.nShift < 4 ? rBuild.nShift : 4;
				const NumericBuild child{ nStart, rBuild.nShift - nBits, 1u << nBits, iFirst, iFence };
				m_numericBuckets[iRecord].iChild = m_numericBuckets.size();
				const bool eChild = build_numeric_node( child );
				if ( !eChild ) {
					return eChild;
				}
			}
		}
		return true;
	}

	const NumericBucket& numeric_bucket( uint32_t nKey ) const noexcept
	{
		const uint32_t nRelative = nKey - m_nNumericMinimum;
		uint32_t nShift = m_nNumericShift;
		uint32_t iBucket = nRelative >> nShift;
		while ( m_numericBuckets[iBucket].iChild != UINT32_MAX ) {
			const uint32_t nBits = nShift < 4 ? nShift : 4;
			nShift -= nBits;
			const uint32_t nLane = ( nRelative >> nShift ) & ( ( 1u << nBits ) - 1 );
			iBucket = m_numericBuckets[iBucket].iChild + nLane;
		}
		return m_numericBuckets[iBucket];
	}

	SIR_FORCEINLINE uint32_t find_leaf( const K& rKey ) const
	{
		if constexpr ( SIMD_DIRECTORY ) {
			const uint32_t nFences = m_fences.size();
			if ( nFences == 1 ) {
				return static_cast<uint32_t>( m_fences[0] < rKey );
			}
			if ( nFences == 2 ) {
				return uint32_t( m_fences[0] < rKey ) + uint32_t( m_fences[1] < rKey );
			}
			if ( nFences <= 8 ) {
				return SIRAlgorithms::lowerBoundSmall8( m_fences.data(), nFences, rKey );
			}
		}
		return find_leaf_slow( rKey );
	}

	SIR_NOINLINE uint32_t find_leaf_slow( const K& rKey ) const
	{
		uint32_t iFirst = 0;
		uint32_t iLast = m_leaves.size();
		if constexpr ( NUMERIC_INDEX_SUPPORTED ) {
			if ( m_bNumericPrepared ) {
				const uint32_t nKey = static_cast<uint32_t>( rKey );
				if ( nKey < m_nNumericMinimum ) {
					return 0;
				}
				if ( nKey > m_nNumericMaximum ) {
					return iLast;
				}
				if ( m_numericBuckets.size() == 1 ) {
					const uint32_t nDelta = nKey - m_nNumericMinimum;
					if ( nDelta == 0 ) {
						return 0;
					}
					if ( m_nNumericShift < 32 ) {
						return ( ( nDelta - 1 ) >> m_nNumericShift ) + 1;
					}
					const NumericBucket& rRank = m_numericBuckets[0];
					const uint32_t nDividend = nDelta - 1;
					uint32_t iRank = static_cast<uint32_t>( ( uint64_t( nDividend ) * rRank.iFirst ) >> 32 );
					iRank -= static_cast<uint32_t>( uint64_t( iRank ) * rRank.iLast > nDividend );
					return iRank + 1;
				}
				const NumericBucket& rBucket = numeric_bucket( nKey );
				iFirst = rBucket.iFirst;
				iLast = rBucket.iLast;
			}
		}
		if constexpr ( std::is_trivially_copyable<K>::value ) {
			if ( iFirst == iLast ) {
				return iFirst;
			}
			if constexpr ( SIMD_DIRECTORY && LEAF_SIZE >= 32 ) {
				if ( iLast - iFirst <= 8 ) {
					return iFirst + SIRAlgorithms::lowerBoundSmall8( m_fences.data() + iFirst, iLast - iFirst, rKey );
				}
			}
			if ( m_less( m_fences[iLast - 1], rKey ) ) {
				return iLast;
			}
			if ( iLast - iFirst == 1 || !m_less( m_fences[iFirst], rKey ) ) {
				return iFirst;
			}
			if constexpr ( SIMD_DIRECTORY ) {
				const uint32_t nFences = iLast - iFirst;
				if ( nFences < 16 ) {
					if ( nFences >= 8 ) {
						return iFirst + SIRSIMD::getKernels().lowerBound32(
											{ m_fences.data() + iFirst, nFences, sizeof( K ), std::is_signed<K>::value }, uint32_t( rKey )
										);
					}
					return iFirst + SIRAlgorithms::lowerBoundPower2( m_fences.data() + iFirst, nFences, rKey, m_less );
				}
			}
			if constexpr ( SIMD_DIRECTORY ) {
				if ( !m_prefixFences.empty() && ( !NUMERIC_INDEX_SUPPORTED || !m_bNumericPrepared ) ) {
					const uint32_t iPrefix = fence_prefix( rKey );
					const uint32_t iLow = m_prefixFences[iPrefix];
					const uint32_t iHigh = m_prefixFences[iPrefix + 1];
					if ( ( iLow == 0 || m_fences[iLow - 1] < rKey ) && ( iHigh == iLast || !( m_fences[iHigh] < rKey ) ) ) {
						return iLow + SIRAlgorithms::lowerBoundPower2( m_fences.data() + iLow, iHigh - iLow, rKey, m_less );
					}
				}
			}
			if constexpr ( ( std::is_same<K, int32_t>::value || std::is_same<K, uint32_t>::value ) && std::is_same<Less, std::less<K>>::value ) {
				if ( iLast - iFirst >= 16 ) {
					const uint32_t nMin = static_cast<uint32_t>( m_fences[iFirst] );
					const uint32_t nDelta = static_cast<uint32_t>( rKey ) - nMin;
					const uint32_t nSpan = static_cast<uint32_t>( m_fences[iLast - 1] ) - nMin;
					if constexpr ( NUMERIC_INDEX_SUPPORTED ) {
						const uint32_t nFences = iLast - iFirst;
						if ( nSpan <= static_cast<uint64_t>( nFences - 1 ) * LEAF_SIZE ) {
							const uint32_t iDense = ( nDelta - 1 ) / LEAF_SIZE + 1;
							if ( iDense < nFences ) {
								const uint32_t iCandidate = iFirst + iDense;
								if ( m_fences[iCandidate - 1] < rKey && !( m_fences[iCandidate] < rKey ) ) {
									return iCandidate;
								}
							}
						}
					}
					const uint64_t nProduct = uint64_t( nDelta ) * ( iLast - iFirst - 1 );
					uint32_t nGuess;
					if ( SIRSIMD::getCapabilities().bAVX2 ) {
						const uint64_t nScale = iFirst == 0 && iLast == m_fences.size() ? m_nFenceScale : ( uint64_t( iLast - iFirst - 1 ) << 32 ) / nSpan;
						nGuess = uint32_t( ( uint64_t( nDelta ) * nScale ) >> 32 );
					} else {
						nGuess = nProduct <= UINT32_MAX ? static_cast<uint32_t>( nProduct ) / nSpan : static_cast<uint32_t>( nProduct / nSpan );
					}
					const uint32_t iGuess = nGuess >= iLast - iFirst - 1 ? iLast - 1 : iFirst + nGuess;
					if ( m_less( m_fences[iGuess], rKey ) ) {
						iFirst = iGuess + 1;
						if ( !m_less( m_fences[iFirst], rKey ) ) {
							return iFirst;
						}
						++iFirst;
					} else {
						if ( !m_less( m_fences[iGuess - 1], rKey ) ) {
							iLast = iGuess;
						} else {
							return iGuess;
						}
					}
				}
			}
			return iFirst + SIRAlgorithms::lowerBoundPower2( m_fences.data() + iFirst, iLast - iFirst, rKey, m_less );
		} else {
			while ( iFirst < iLast ) {
				const uint32_t iMiddle = iFirst + ( iLast - iFirst ) / 2;
				const Leaf& rLeaf = *m_leaves[iMiddle];
				if ( m_less( key_of( rLeaf.at( rLeaf.nCount - 1 ) ), rKey ) ) {
					iFirst = iMiddle + 1;
				} else {
					iLast = iMiddle;
				}
			}
		}
		return iFirst;
	}

	static const K& leaf_key( const Leaf& rLeaf, uint32_t iEntry ) noexcept
	{
		if constexpr ( CACHE_LEAF_KEYS ) {
			return rLeaf.hot_keys()[iEntry];
		} else {
			return key_of( rLeaf.at( iEntry ) );
		}
	}

	template <bool DENSE = true>
	uint32_t find_item( const Leaf& rLeaf, const K& rKey ) const
	{
		if constexpr ( DENSE && SIMD_DIRECTORY ) {
			if ( rLeaf.nCount == 0 ) {
				return 0;
			}
			const uint32_t iCandidate = uint32_t( rKey ) - uint32_t( leaf_key( rLeaf, 0 ) );
			if ( iCandidate < rLeaf.nCount && leaf_key( rLeaf, iCandidate ) == rKey ) {
				return iCandidate;
			}
		}
		if constexpr ( ( std::is_same<K, uint32_t>::value || std::is_same<K, int32_t>::value ) && std::is_same<Less, std::less<K>>::value &&
					   ( CACHE_LEAF_KEYS || sizeof( Entry ) == ( bKeyOnly ? 4 : 8 ) ) && LEAF_SIZE <= 32 && ( !bGapLeaves || CACHE_LEAF_KEYS ) ) {
			if ( rLeaf.nCount >= 8 ) {
				if constexpr ( CACHE_LEAF_KEYS ) {
					return SIRSIMD::getKernels().lowerBound32( { rLeaf.hot_keys(), rLeaf.nCount, sizeof( K ), std::is_signed<K>::value }, uint32_t( rKey ) );
				} else {
					return SIRSIMD::getKernels().lowerBound32(
						{ rLeaf.m_szEntries, rLeaf.nCount, sizeof( Entry ), std::is_signed<K>::value }, uint32_t( rKey )
					);
				}
			}
		}
		uint32_t iFirst = 0;
		uint32_t iLast = rLeaf.nCount;
		while ( iFirst < iLast ) {
			const uint32_t iMiddle = iFirst + ( iLast - iFirst ) / 2;
			const bool bLess = m_less( leaf_key( rLeaf, iMiddle ), rKey );
			iFirst = bLess ? iMiddle + 1 : iFirst;
			iLast = bLess ? iLast : iMiddle;
		}
		return iFirst;
	}

	SIR_NOINLINE void update_fence( uint32_t iLeaf ) noexcept
	{
		m_bNumericPrepared = false;
		if constexpr ( std::is_trivially_copyable<K>::value ) {
			const Leaf& rLeaf = *m_leaves[iLeaf];
			if constexpr ( SIMD_DIRECTORY ) {
				const K nPrevious = m_fences[iLeaf];
				m_fences[iLeaf] = key_of( rLeaf.at( rLeaf.nCount - 1 ) );
				if ( m_fences.size() >= 16 && nPrevious != m_fences[iLeaf] && ( iLeaf == 0 || iLeaf + 1 == m_fences.size() ) ) {
					const int64_t nSpan = int64_t( m_fences[m_fences.size() - 1] ) - int64_t( m_fences[0] );
					m_nFenceScale = nSpan > 0 ? ( uint64_t( m_fences.size() - 1 ) << 32 ) / uint64_t( nSpan ) : 0;
				}

			} else {
				m_fences[iLeaf] = key_of( rLeaf.at( rLeaf.nCount - 1 ) );
			}
		}
	}

	bool reserve_fence_insert( void )
	{
		if constexpr ( std::is_trivially_copyable<K>::value ) {
			const uint32_t nRequired = m_fences.size() + 1;
			if ( nRequired > m_fences.capacity() ) {
				const uint32_t nCapacity = m_fences.capacity();
				const uint32_t nGrowth = nCapacity <= UINT32_MAX / 2 ? nCapacity * 2 : UINT32_MAX;
				return m_fences.reserve( nGrowth >= nRequired ? nGrowth : nRequired );
			}
		}
		return true;
	}

	bool insert_initial( Entry&& rEntry )
	{
		bool eResult = reserve_fence_insert();
		if ( !eResult ) {
			return eResult;
		}
		Leaf *pLeaf = allocate_leaf();
		if ( pLeaf == nullptr ) {
			return false;
		}
		eResult = m_leaves.push_back( pLeaf );
		if ( !eResult ) {
			release_leaf( pLeaf );
			return eResult;
		}
		pLeaf->append_moved( std::move( rEntry ) );
		m_bNumericPrepared = false;
		if constexpr ( std::is_trivially_copyable<K>::value ) {
			eResult = m_fences.emplace_back( key_of( pLeaf->at( 0 ) ) );
			SIR_ASSERT( eResult );
		}
		++m_nSize;
		return true;
	}

	bool try_redistribute( uint32_t iLeaf, uint32_t iPosition, Entry& rStaged ) noexcept
	{
		Leaf& rLeaf = *m_leaves[iLeaf];
		const bool bLeft = iLeaf > 0 && m_leaves[iLeaf - 1]->nCount < LEAF_SIZE;
		const bool bRight = iLeaf + 1 < m_leaves.size() && m_leaves[iLeaf + 1]->nCount < LEAF_SIZE;
		const uint32_t nLeftMoves = iPosition == 0 ? 0 : iPosition - 1;
		const uint32_t nRightMoves = bRight ? m_leaves[iLeaf + 1]->nCount + LEAF_SIZE - 1 - iPosition : UINT32_MAX;
		if ( bLeft && nLeftMoves <= nRightMoves ) {
			Leaf& rLeft = *m_leaves[iLeaf - 1];
			if ( iPosition == 0 ) {
				rLeft.append_moved( std::move( rStaged ) );
			} else {
				rLeft.append_moved( std::move( rLeaf.at( 0 ) ) );
				rLeaf.replace_moved_first( iPosition, std::move( rStaged ) );
			}
			update_fence( iLeaf - 1 );
			if ( iPosition == LEAF_SIZE ) {
				update_fence( iLeaf );
			}
			return true;
		}
		if ( bRight ) {
			Leaf& rRight = *m_leaves[iLeaf + 1];
			if ( iPosition == LEAF_SIZE ) {
				rRight.insert_moved( 0, std::move( rStaged ) );
			} else {
				rRight.insert_moved( 0, std::move( rLeaf.at( LEAF_SIZE - 1 ) ) );
				rLeaf.replace_moved_last( iPosition, std::move( rStaged ) );
			}
			update_fence( iLeaf );
			return true;
		}
		return false;
	}

	bool insert_boundary( uint32_t iLeaf, uint32_t iPosition, Entry&& rEntry )
	{
		const bool bFront = iLeaf == 0 && iPosition == 0;
		const uint32_t iNewLeaf = bFront ? 0 : iLeaf + 1;
		bool eResult = reserve_fence_insert();
		if ( !eResult ) {
			return eResult;
		}
		Leaf *pLeaf = allocate_leaf();
		if ( pLeaf == nullptr ) {
			return false;
		}
		eResult = m_leaves.insert( iNewLeaf, pLeaf );
		if ( !eResult ) {
			release_leaf( pLeaf );
			return eResult;
		}
		pLeaf->append_moved( std::move( rEntry ) );
		m_bNumericPrepared = false;
		if constexpr ( std::is_trivially_copyable<K>::value ) {
			eResult = m_fences.insert( iNewLeaf, key_of( pLeaf->at( 0 ) ) );
			SIR_ASSERT( eResult );
			rebuild_prefix_fences();
		}
		++m_nSize;
		return true;
	}

	bool split_leaf_and_insert( uint32_t iLeaf, uint32_t iPosition, Entry&& rEntry )
	{
		bool eResult = reserve_fence_insert();
		if ( !eResult ) {
			return eResult;
		}
		Leaf *pRight = allocate_leaf();
		if ( pRight == nullptr ) {
			return false;
		}
		eResult = m_leaves.insert( iLeaf + 1, pRight );
		if ( !eResult ) {
			release_leaf( pRight );
			return eResult;
		}

		Leaf& rLeft = *m_leaves[iLeaf];
		const uint32_t nLeft = LEAF_SIZE / 2;
		if ( iPosition < nLeft ) {
			pRight->transfer_suffix( rLeft, nLeft );
			rLeft.insert_moved( iPosition, std::move( rEntry ) );
		} else {
			pRight->transfer_suffix_inserted( rLeft, nLeft, iPosition, std::move( rEntry ) );
		}
		if constexpr ( std::is_trivially_copyable<K>::value ) {
			eResult = m_fences.insert( iLeaf + 1, key_of( pRight->at( pRight->nCount - 1 ) ) );
			SIR_ASSERT( eResult );
		}
		update_fence( iLeaf );
		rebuild_prefix_fences();
		++m_nSize;
		return true;
	}

	void merge_next( uint32_t iLeaf ) noexcept
	{
		Leaf& rLeft = *m_leaves[iLeaf];
		Leaf *pRight = m_leaves[iLeaf + 1];
		rLeft.transfer_suffix( *pRight, 0 );
		update_fence( iLeaf );
		if constexpr ( std::is_trivially_copyable<K>::value ) {
			( void )m_fences.try_erase_ordered( iLeaf + 1 );
			rebuild_prefix_fences();
		}
		( void )m_leaves.try_erase_ordered( iLeaf + 1 );
		release_leaf( pRight );
	}

	static const K& key_of( const Entry& rEntry ) noexcept
	{
		if constexpr ( bKeyOnly ) {
			return rEntry;
		} else {
			return rEntry.first;
		}
	}

	static Entry make_entry( const K& rKey, const V& rValue )
	{
		if constexpr ( bKeyOnly ) {
			( void )rValue;
			return rKey;
		} else {
			return Entry( rKey, rValue );
		}
	}

	Entry *find_entry( const K& rKey ) noexcept
	{
		const uint32_t iLeaf = find_leaf( rKey );
		if ( iLeaf >= m_leaves.size() ) {
			return nullptr;
		}
		Leaf& rLeaf = *m_leaves[iLeaf];
		if constexpr ( SIMD_DIRECTORY ) {
			const uint32_t iCandidate = uint32_t( rKey ) - uint32_t( leaf_key( rLeaf, 0 ) );
			if ( iCandidate < rLeaf.nCount && leaf_key( rLeaf, iCandidate ) == rKey ) {
				return &rLeaf.at( iCandidate );
			}
		}
		const uint32_t iItem = find_item<false>( rLeaf, rKey );
		if ( iItem == rLeaf.nCount || !equal( key_of( rLeaf.at( iItem ) ), rKey ) ) {
			return nullptr;
		}
		return &rLeaf.at( iItem );
	}

	struct EntryLess
	{
		const Less& rLess;

		bool operator()( const Entry& rLeft, const Entry& rRight ) const
		{
			return rLess( key_of( rLeft ), key_of( rRight ) );
		}
	};

	struct EntryBefore
	{
		const Less& rLess;

		bool operator()( const Entry& rEntry, const K& rKey ) const
		{
			return rLess( key_of( rEntry ), rKey );
		}
	};

	uint32_t lower_bound_entries( const Entry *pEntries, uint32_t iFirst, uint32_t iLast, const K& rKey ) const
	{
		return SIRAlgorithms::boundRange( pEntries, iFirst, iLast, rKey, EntryBefore{ m_less } );
	}

	uint32_t lower_bound_keys( const K *pKeys, uint32_t iFirst, uint32_t iLast, const K& rKey ) const
	{
		return SIRAlgorithms::boundRange( pKeys, iFirst, iLast, rKey, m_less );
	}

	static bool append_leaf_range( SIRVector<Entry>& rOutput, const Leaf& rLeaf, uint32_t iFirst, uint32_t iLast )
	{
		while ( iFirst < iLast ) {
			const uint32_t nRun = rLeaf.contiguous_run( iFirst, iLast );
			const bool eResult = append_copied_range( rOutput, &rLeaf.at( iFirst ), nRun );
			if ( !eResult ) {
				return eResult;
			}
			iFirst += nRun;
		}
		return true;
	}

	static bool append_copied_range( SIRVector<Entry>& rDestination, const Entry *pEntries, uint32_t nCount )
	{
		return SIROrderedMergeOps::append_range( rDestination, pEntries, nCount );
	}

	const SIRContainerAllocator *m_pAllocator;
	SIRVector<Leaf *> m_leaves;
	SIRVector<K> m_fences;
	SIRVector<LeafPoolGroup *> m_poolGroups;
	SIRVector<NumericBucket> m_numericBuckets;
	SIRVector<uint32_t> m_prefixFences;
	uint64_t m_nFenceScale = 0;
	Less m_less;
	uint32_t m_nNumericMinimum = 0;
	uint32_t m_nNumericMaximum = 0;
	uint32_t m_nNumericShift = 0;
	bool m_bNumericPrepared = false;
	uint32_t m_iPoolHint = 0;
	uint32_t m_nSize = 0;
};

#endif // __SIRBTREEMAP_H__
