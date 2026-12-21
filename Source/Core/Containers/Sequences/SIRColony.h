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

#ifndef __SIR_COLONY_H__
#define __SIR_COLONY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Detail/SIRContainerValidation.h>

#include <Core/Base/SIRIndexViewOps.h>

#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/Algorithms/SIRBitWords.h>
#include <iterator>
#include <atomic>
#include <type_traits>


#include <Core/Base/SIRAssertCore.h>
#include <Core/Containers/Sequences/SIRInlineVector.h>
#include <new>
#include <stdint.h>
#include <utility>
#include <Core/Containers/Detail/SIRLifetimeOps.h>

template <bool ENABLED, auto nBlockSize>
struct SIRColonyGenerationStorage
{
	static constexpr uint32_t BLOCK_SIZE = SIRTemplateExtent<nBlockSize>::template as<uint32_t>();
};

template <auto nBlockSize>
struct SIRColonyGenerationStorage<true, nBlockSize>
{
	static constexpr uint32_t BLOCK_SIZE = SIRTemplateExtent<nBlockSize>::template as<uint32_t>();
	uint64_t nGenerations[BLOCK_SIZE] = {};
};

template <typename, typename, typename, bool, bool, bool>
class SIRStableValueMap;

template <typename T, auto nBlockSize = 64, bool TRACK_GENERATIONS = false, bool INDEXED_SLOTS = false>
class SIRColony
{
	template <typename, typename, typename, bool, bool, bool>
	friend class SIRStableValueMap;
	static constexpr uint32_t BLOCK_SIZE = SIRTemplateExtent<nBlockSize>::template as<uint32_t>();
	static_assert( BLOCK_SIZE > 0 && BLOCK_SIZE <= 64, "Block size must fit a bitmap" );

	struct Block;

	// Occupancy and payload storage are accessed by iteration and allocation.
	// Generation counters are handle-validation data and are intentionally laid
	// out after this hot prefix rather than before its first cache line.
	struct BlockHot
	{
		Block *pNext;
		Block *pNextAvailable;
		uint64_t nOccupied;
		uint32_t iBlockId;
		alignas( T ) unsigned char szSlots[BLOCK_SIZE * sizeof( T )];
	};

	struct Block : BlockHot, SIRColonyGenerationStorage<TRACK_GENERATIONS, BLOCK_SIZE>
	{
	};

	const SIRContainerAllocator *m_pAllocator;
	Block *m_pFirst = nullptr;
	Block *m_pAvailable = nullptr;
	uint32_t m_nSize = 0;
	uint32_t m_nBlocks = 0;
	uint64_t m_nNextGeneration = 0;
	uint32_t m_nOwnerId = 0;
	static constexpr uint32_t SLOT_BITS = 6;
	static constexpr uint32_t SLOT_MASK = ( 1u << SLOT_BITS ) - 1;
	static constexpr uint32_t MAX_OWNER_ID = UINT32_MAX >> SLOT_BITS;
	inline static std::atomic<uint64_t> s_nNextOwnerId{ 0 };

	struct UntrackedDirectory
	{
		explicit UntrackedDirectory( const SIRContainerAllocator * ) noexcept
		{
		}

		void clear( void ) noexcept
		{
		}

		SIRContainerFootprint footprint( void ) const noexcept
		{
			return {};
		}
	};

	using BlockIdDirectory = std::conditional_t<TRACK_GENERATIONS || INDEXED_SLOTS, SIRInlineVector<Block *, 4>, UntrackedDirectory>;
	BlockIdDirectory m_BlockById;
	SIRInlineVector<uintptr_t, 4> m_BlocksSorted;
	// Read-mostly erase/getHandle operations commonly visit adjacent slots.
	// Cache the last *validated* owner block; mutations and clear already reset it.
	mutable Block *m_pRecentBlock = nullptr;
	uint64_t m_nAddressScale = 0;

	static T *slot( Block *pBlock, uint32_t iIndex ) noexcept
	{
		return ( T * )( pBlock->szSlots + static_cast<size_t>( iIndex * sizeof( T ) ) );
	}

	// Recover the owner only from a validated directory entry. BlockHot is
	// standard-layout even when the derived block carries generation storage.
	static Block *block_from_slots( uintptr_t nAddress ) noexcept
	{
		static_assert( std::is_standard_layout<BlockHot>::value, "Block prefix must be standard layout" );
		return static_cast<Block *>( reinterpret_cast<BlockHot *>( nAddress - offsetof( BlockHot, szSlots ) ) );
	}

	void attach_available( Block *pBlock ) noexcept
	{
		pBlock->pNextAvailable = m_pAvailable;
		m_pAvailable = pBlock;
	}

	// Allocation always takes the first available block.
	void detach_available( Block *pBlock ) noexcept
	{
		m_pAvailable = pBlock->pNextAvailable;
		pBlock->pNextAvailable = nullptr;
	}

	// The sorted directory permits pointer validation without dereferencing an
	// arbitrary or already-freed pointer. Block IDs remain stable for handles.
	uint32_t lower_bound_block( uintptr_t nAddress ) const noexcept
	{
		return SIRAlgorithms::boundPower2( m_BlocksSorted.data(), m_BlocksSorted.size(), nAddress, SIRAlgorithms::DirectLess<uintptr_t>{} );
	}

	Block *find_block( const T *pValue, uint32_t *piSlot ) const noexcept
	{
		if ( pValue == nullptr || m_BlocksSorted.empty() ) {
			return nullptr;
		}
		const uintptr_t nAddress = reinterpret_cast<uintptr_t>( pValue );
		if ( m_pRecentBlock != nullptr ) {
			const uintptr_t nStart = reinterpret_cast<uintptr_t>( m_pRecentBlock->szSlots );
			const size_t nOffset = nAddress - nStart;
			if ( nOffset < sizeof( m_pRecentBlock->szSlots ) ) {
				if ( nOffset % sizeof( T ) != 0 ) {
					return nullptr;
				}
				*piSlot = static_cast<uint32_t>( nOffset / sizeof( T ) );
				return m_pRecentBlock;
			}
		}
		uint32_t iFirst = 0;
		uint32_t nSearch = m_BlocksSorted.size();
		if ( m_nAddressScale != 0 ) {
			const uintptr_t nDelta = nAddress - m_BlocksSorted[0];
			const uint32_t nLast = m_BlocksSorted.size() - 1;
			if ( nDelta <= UINT32_MAX ) {
				const uint64_t nGuess = ( nDelta * m_nAddressScale ) >> 32;
				const uint32_t iGuess = nGuess < nLast ? static_cast<uint32_t>( nGuess ) : nLast;
				const uint32_t iNext = iGuess < nLast ? iGuess + 1 : iGuess;
				const uint32_t iCandidate = nAddress >= m_BlocksSorted[iNext] ? iNext : iGuess;
				const uintptr_t nOffset = nAddress - m_BlocksSorted[iCandidate];
				if ( nOffset < BLOCK_SIZE * sizeof( T ) && nOffset % sizeof( T ) == 0 ) {
					*piSlot = static_cast<uint32_t>( nOffset / sizeof( T ) );
					m_pRecentBlock = block_from_slots( m_BlocksSorted[iCandidate] );
					return m_pRecentBlock;
				}
				if ( nAddress >= m_BlocksSorted[iCandidate] ) {
					iFirst = iCandidate + 1;
					nSearch -= iFirst;
				} else {
					nSearch = iCandidate;
				}
			}
		}
		const uint32_t iUpper =
			iFirst + SIRAlgorithms::boundPower2( m_BlocksSorted.data() + iFirst, nSearch, nAddress, SIRAlgorithms::DirectLessEqual<uintptr_t>{} );
		if ( iUpper == 0 ) {
			return nullptr;
		}
		const uintptr_t nStart = m_BlocksSorted[iUpper - 1];
		const size_t nOffset = nAddress - nStart;
		if ( nOffset >= BLOCK_SIZE * sizeof( T ) || nOffset % sizeof( T ) != 0 ) {
			return nullptr;
		}
		Block *pBlock = block_from_slots( nStart );
		*piSlot = static_cast<uint32_t>( nOffset / sizeof( T ) );
		m_pRecentBlock = pBlock;
		return pBlock;
	}

	// Stable maps own the slot IDs. No arbitrary external pointer is decoded.
	template <typename... Args>
	bool try_emplace_slot( uint32_t *pSlot, Args&&...args ) noexcept
	{
		static_assert( INDEXED_SLOTS, "Slot IDs require indexed storage" );
		return try_emplace_internal<true>( pSlot, std::forward<Args>( args )... );
	}

	T *resolve_slot( uint32_t nSlot ) const noexcept
	{
		static_assert( INDEXED_SLOTS, "Slot IDs require indexed storage" );
		return slot( m_BlockById[nSlot >> SLOT_BITS], nSlot & SLOT_MASK );
	}

	bool erase_slot( uint32_t nSlot ) noexcept
	{
		static_assert( INDEXED_SLOTS, "Slot IDs require indexed storage" );
		return erase_at( m_BlockById[nSlot >> SLOT_BITS], nSlot & SLOT_MASK );
	}

	bool erase_at( Block *pBlock, uint32_t iSlot ) noexcept
	{
		const uint64_t nMask = uint64_t( 1 ) << iSlot;
		if ( ( pBlock->nOccupied & nMask ) == 0 ) {
			return false;
		}
		SIRLifetimeOps<T>::destroy_one( slot( pBlock, iSlot ) );
		constexpr uint64_t FULL_MASK = UINT64_MAX >> ( 64 - BLOCK_SIZE );
		const bool bWasFull = pBlock->nOccupied == FULL_MASK;
		pBlock->nOccupied &= ~nMask;
		if ( bWasFull ) {
			attach_available( pBlock );
		}
		--m_nSize;
		return true;
	}

	static uint32_t first_free_bit( uint64_t nOccupied ) noexcept
	{
		return SIRBitWords::first_vacant( nOccupied );
	}

	static uint32_t first_occupied_bit( uint64_t nOccupied ) noexcept
	{
		return SIRBitWords::first_occupied( nOccupied );
	}

	template <bool SLOT_ID, typename Output, typename... Args>
#if defined( __GNUC__ ) || defined( __clang__ )
	__attribute__( ( noinline ) )
#endif
	bool
	try_emplace_new_block( Output *pOutput, Args&&...args ) noexcept
	{
		static_assert( std::is_nothrow_constructible<T, Args&&...>::value && std::is_nothrow_destructible<T>::value,
			"try_emplace_new_block: requires nonthrowing element operations" );
		if constexpr ( INDEXED_SLOTS ) {
			if ( m_nBlocks > UINT32_MAX >> SLOT_BITS ) {
				return false;
			}
		}
		Block *pBlock = nullptr;
		bool eResult = SIRRawStorage::tryAllocate( m_pAllocator, &pBlock );
		if ( !eResult ) {
			return eResult;
		}
		pBlock->pNext = nullptr;
		pBlock->pNextAvailable = nullptr;
		pBlock->nOccupied = 0;
		pBlock->iBlockId = 0;
		T *pValue = SIRLifetimeOps<T>::construct( slot( pBlock, 0 ), std::forward<Args>( args )... );
		const uintptr_t nAddress = reinterpret_cast<uintptr_t>( pBlock->szSlots );
		const uint32_t iSorted = lower_bound_block( nAddress );
		eResult = m_BlocksSorted.insert_range( iSorted, &nAddress, 1 );
		if constexpr ( TRACK_GENERATIONS || INDEXED_SLOTS ) {
			if ( eResult ) {
				eResult = m_BlockById.push_back( pBlock );
				if ( !eResult ) {
					m_BlocksSorted.try_erase_ordered( iSorted );
				}
			}
		}
		if ( !eResult ) {
			SIRLifetimeOps<T>::destroy_one( pValue );
			SIRRawStorage::release( m_pAllocator, pBlock );
			return eResult;
		}
		pBlock->iBlockId = m_nBlocks;
		pBlock->pNext = m_pFirst;
		m_pFirst = pBlock;
		++m_nBlocks;
		if ( m_nBlocks >= 8 ) {
			const uint64_t nSpan = m_BlocksSorted[m_nBlocks - 1] - m_BlocksSorted[0];
			m_nAddressScale = nSpan <= UINT32_MAX && nSpan <= uint64_t( m_nBlocks ) * sizeof( Block ) * 4 ? ( uint64_t( m_nBlocks - 1 ) << 32 ) / nSpan : 0;
		}
		pBlock->nOccupied = 1;
		if constexpr ( TRACK_GENERATIONS ) {
			pBlock->nGenerations[0] = ++m_nNextGeneration;
		}
		if constexpr ( BLOCK_SIZE != 1 ) {
			attach_available( pBlock );
		}
		++m_nSize;
		if constexpr ( SLOT_ID ) {
			*pOutput = pBlock->iBlockId << SLOT_BITS;
		} else if constexpr ( std::is_same<Output, Handle>::value ) {
			*pOutput = { pBlock->nGenerations[0], pBlock->iBlockId, SIRIndexOps::encode<SLOT_BITS>( 0, m_nOwnerId ) };
		} else {
			m_pRecentBlock = pBlock;
			*pOutput = pValue;
		}
		return true;
	}

public:
	using size_type = uint32_t;

	constexpr bool empty( void ) const noexcept
	{
		return size() == 0;
	}

	using value_type = T;
	using reference = T&;
	using const_reference = const T&;
	using pointer = T *;
	using const_pointer = const T *;

	using difference_type = ptrdiff_t;

	template <bool IS_CONST>
	class IteratorBase
	{
		template <bool>
		friend class IteratorBase;

	public:
		using value_type = T;
		using difference_type = ptrdiff_t;
		using iterator_category = std::forward_iterator_tag;
		using pointer = typename std::conditional<IS_CONST, const T *, T *>::type;
		using reference = typename std::conditional<IS_CONST, const T&, T&>::type;

		IteratorBase( void ) noexcept = default;

		IteratorBase( const IteratorBase& ) noexcept = default;
		IteratorBase( IteratorBase&& ) noexcept = default;
		IteratorBase& operator=( const IteratorBase& ) noexcept = default;
		IteratorBase& operator=( IteratorBase&& ) noexcept = default;
		~IteratorBase( void ) = default;

		IteratorBase( Block *pBlock, uint32_t iSlot ) noexcept
			: m_pBlock( pBlock ),
			  m_iSlot( iSlot )
		{
			skip_vacant();
		}

		template <bool OTHER_CONST, typename std::enable_if<IS_CONST && !OTHER_CONST, int>::type = 0>
		IteratorBase( const IteratorBase<OTHER_CONST>& rOther ) noexcept
			: m_pBlock( rOther.m_pBlock ),
			  m_iSlot( rOther.m_iSlot )
		{
		}

		reference operator*( void ) const
		{
			SIR_ASSERT( ( m_pBlock != nullptr && m_iSlot < BLOCK_SIZE ) && "SIRColony::operator*: m_pBlock != nullptr && m_iSlot < BLOCK_SIZE" );
			return *slot( m_pBlock, m_iSlot );
		}

		pointer operator->( void ) const noexcept
		{
			return &operator*();
		}

		IteratorBase& operator++( void ) noexcept
		{
			++m_iSlot;
			if ( m_iSlot < BLOCK_SIZE ) {
				const uint64_t nOccupied = m_pBlock->nOccupied;
				if ( ( nOccupied & ( uint64_t( 1 ) << m_iSlot ) ) != 0 ) {
					return *this;
				}
				const uint64_t nLive = nOccupied & ( UINT64_MAX << m_iSlot );
				if ( nLive != 0 ) {
					m_iSlot = first_occupied_bit( nLive );
					return *this;
				}
			}
			m_pBlock = m_pBlock->pNext;
			m_iSlot = 0;
			skip_vacant();
			return *this;
		}

		IteratorBase operator++( int ) noexcept
		{
			IteratorBase old( *this );
			++*this;
			return old;
		}

		constexpr bool operator==( const IteratorBase& rOther ) const noexcept
		{
			return m_pBlock == rOther.m_pBlock && m_iSlot == rOther.m_iSlot;
		}

		constexpr bool operator!=( const IteratorBase& rOther ) const noexcept
		{
			return !( *this == rOther );
		}

	private:
		Block *m_pBlock = nullptr;
		uint32_t m_iSlot = 0;

		void skip_vacant( void ) noexcept
		{
			while ( m_pBlock != nullptr ) {
				if ( m_iSlot < BLOCK_SIZE ) {
					const uint64_t nLive = m_pBlock->nOccupied & ( UINT64_MAX << m_iSlot );
					if ( nLive != 0 ) {
						m_iSlot = first_occupied_bit( nLive );
						return;
					}
				}
				m_pBlock = m_pBlock->pNext;
				m_iSlot = 0;
			}
		}
	};

	using iterator = IteratorBase<false>;
	using const_iterator = IteratorBase<true>;

	iterator begin( void ) noexcept
	{
		return { m_pFirst, 0 };
	}

	iterator end( void ) noexcept
	{
		return {};
	}

	const_iterator begin( void ) const noexcept
	{
		return { m_pFirst, 0 };
	}

	const_iterator end( void ) const noexcept
	{
		return {};
	}

	const_iterator cbegin( void ) const noexcept
	{
		return begin();
	}

	const_iterator cend( void ) const noexcept
	{
		return end();
	}

	// Owner identity and slot location share one word (26 + 6 bits).
	// The unique owner ID prevents handles from resolving in a different colony.
	struct Handle
	{
		uint64_t nGeneration = 0;
		uint32_t iBlockId = UINT32_MAX;
		uint32_t iSlotAndOwner = 0;
	};

	static_assert( sizeof( Handle ) == 16, "Generational handles must occupy 16 bytes" );

	explicit SIRColony( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_pAllocator( pAllocator ),
		  m_BlockById( pAllocator ),
		  m_BlocksSorted( pAllocator )
	{
		if constexpr ( TRACK_GENERATIONS ) {
			const uint64_t nOwnerId = s_nNextOwnerId.fetch_add( 1, std::memory_order_relaxed ) + 1;
			m_nOwnerId = nOwnerId <= MAX_OWNER_ID ? nOwnerId : 0;
		}
	}

	~SIRColony() noexcept
	{
		clear();
	}

	static constexpr bool CAN_FALLIBLE_COPY = !TRACK_GENERATIONS && !INDEXED_SLOTS && SIRLifetimeCopyTraits<T>::CAN_COPY &&
		( std::is_nothrow_move_constructible<T>::value || std::is_nothrow_copy_constructible<T>::value );
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRColony, CAN_FALLIBLE_COPY>::Type;

	SIRColony( CopyArgument rOther )
		: SIRColony( rOther.m_pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRColony( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRColony( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRColony& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRColony *pDestination, const SIRColony& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRColony( rSource.m_pAllocator );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRColony();
		return false;
	}

	bool try_copy_from( const SIRColony& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Stable indexed/generational storage cannot be implicitly cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRColony replacement( m_pAllocator );
		for ( const T& rValue : rOther ) {
			T *pValue = nullptr;
			if constexpr ( std::is_nothrow_copy_constructible<T>::value ) {
				if ( !replacement.emplace( &pValue, rValue ) ) {
					return false;
				}
			} else {
				alignas( T ) unsigned char szValue[sizeof( T )];
				T *pStaged = reinterpret_cast<T *>( szValue );
				if ( !SIRLifetimeCopyTraits<T>::try_construct( pStaged, rValue ) ) {
					return false;
				}
				const bool bInserted = replacement.emplace( &pValue, std::move( *pStaged ) );
				pStaged->~T();
				if ( !bInserted ) {
					return false;
				}
			}
		}
		*this = std::move( replacement );
		return true;
	}
	SIRColony( SIRColony&& rOther ) noexcept
		: m_pAllocator( rOther.m_pAllocator ),
		  m_BlockById( rOther.m_pAllocator ),
		  m_BlocksSorted( rOther.m_pAllocator )
	{
		*this = std::move( rOther );
	}

	SIRColony& operator=( SIRColony&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			clear();
			m_pAllocator = rOther.m_pAllocator;
			m_pFirst = std::exchange( rOther.m_pFirst, nullptr );
			m_pAvailable = std::exchange( rOther.m_pAvailable, nullptr );
			m_nSize = std::exchange( rOther.m_nSize, 0u );
			m_nBlocks = std::exchange( rOther.m_nBlocks, 0u );
			m_nNextGeneration = std::exchange( rOther.m_nNextGeneration, uint64_t( 0 ) );
			m_nOwnerId = rOther.m_nOwnerId;
			m_BlockById = std::move( rOther.m_BlockById );
			m_BlocksSorted = std::move( rOther.m_BlocksSorted );
			m_pRecentBlock = std::exchange( rOther.m_pRecentBlock, nullptr );
			m_nAddressScale = std::exchange( rOther.m_nAddressScale, uint64_t( 0 ) );
			if constexpr ( TRACK_GENERATIONS ) {
				const uint64_t nOwnerId = s_nNextOwnerId.fetch_add( 1, std::memory_order_relaxed ) + 1;
				rOther.m_nOwnerId = nOwnerId <= MAX_OWNER_ID ? static_cast<uint32_t>( nOwnerId ) : 0;
			}
		}
		return *this;
	}


	template <typename... Args>
	bool emplace( T **ppValue, Args&&...args )
	{
		return try_emplace_internal<false>( ppValue, std::forward<Args>( args )... );
	}

	// Generation-aware handles are enabled only for tracked colony variants.
	// Untracked colonies retain the original compact block representation.
	bool try_get_handle( T *pValue, Handle& rHandle ) const noexcept
	{
		static_assert( TRACK_GENERATIONS, "Generation handles require SIRGenerationColony" );
		if ( m_nOwnerId == 0 ) {
			rHandle = {};
			return false;
		}

		uint32_t iSlot = 0;
		Block *pBlock = find_block( pValue, &iSlot );
		if ( pBlock == nullptr || ( pBlock->nOccupied & ( uint64_t( 1 ) << iSlot ) ) == 0 ) {
			rHandle = {};
			return false;
		}

		rHandle = { pBlock->nGenerations[iSlot], pBlock->iBlockId, SIRIndexOps::encode<SLOT_BITS>( iSlot, m_nOwnerId ) };
		return true;
	}

	bool try_resolve_handle( Handle rHandle, T *& rpValue ) const noexcept
	{
		Block *pBlock = resolve_handle_block( rHandle );
		rpValue = pBlock != nullptr ? slot( pBlock, SIRIndexOps::index<SLOT_BITS>( rHandle.iSlotAndOwner ) ) : nullptr;
		return rpValue != nullptr;
	}

	template <typename... Args>
	bool try_emplace_handle( Handle *pHandle, Args&&...args ) noexcept
	{
		static_assert( TRACK_GENERATIONS, "Generation handles require SIRGenerationColony" );
		SIR_CONTAINER_TRY_REQUIRE( !( pHandle == nullptr ), false );
		if ( m_nOwnerId == 0 ) {
			return false;
		}
		return try_emplace_internal<false>( pHandle, std::forward<Args>( args )... );
	}

	bool erase_handle( Handle rHandle ) noexcept
	{
		Block *pBlock = resolve_handle_block( rHandle );
		return pBlock != nullptr && erase_at( pBlock, SIRIndexOps::index<SLOT_BITS>( rHandle.iSlotAndOwner ) );
	}

	bool erase( T *pValue ) noexcept
	{
		uint32_t iSlot = 0;
		Block *pBlock = find_block( pValue, &iSlot );
		if ( pBlock == nullptr ) {
			return false;
		}
		if ( !erase_at( pBlock, iSlot ) ) {
			return false;
		}
		m_pRecentBlock = pBlock;
		return true;
	}

	template <typename Visitor>
	void for_each( Visitor&& visitor )
	{
		for ( T& rValue : *this ) {
			visitor( rValue );
		}
	}

	template <typename Visitor>
	void for_each( Visitor&& visitor ) const
	{
		for ( const T& rValue : *this ) {
			visitor( rValue );
		}
	}

	void clear( void ) noexcept
	{
		Block *pBlock = m_pFirst;
		while ( pBlock != nullptr ) {
			Block *pNext = pBlock->pNext;
			uint64_t nLive = pBlock->nOccupied;
			while ( nLive != 0 ) {
				SIRLifetimeOps<T>::destroy_one( slot( pBlock, first_occupied_bit( nLive ) ) );
				nLive = SIRBitWords::clear_lowest( nLive );
			}
			SIRRawStorage::release( m_pAllocator, pBlock );
			pBlock = pNext;
		}
		m_pFirst = nullptr;
		m_pAvailable = nullptr;
		m_pRecentBlock = nullptr;
		m_BlockById.clear();
		m_BlocksSorted.clear();
		m_nBlocks = 0;
		m_nAddressScale = 0;
		m_nSize = 0;
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		const uint64_t nDirectoryBytes = m_BlockById.footprint().nLiveDomainBytes + m_BlocksSorted.footprint().nLiveDomainBytes;
		return { sizeof( *this ),
			static_cast<uint64_t>( m_nBlocks * sizeof( Block ) ) + ( m_nBlocks == 0 ? 0 : nDirectoryBytes ),
			m_nBlocks == 0 ? nDirectoryBytes : 0,
			0,
			static_cast<uint64_t>( m_nSize * sizeof( T ) ) };
	}
private:
	template <bool SLOT_ID, typename Output, typename... Args>
	bool try_emplace_internal( Output *pOutput, Args&&...args ) noexcept
	{
		static_assert( std::is_nothrow_constructible<T, Args&&...>::value && std::is_nothrow_destructible<T>::value,
			"try_emplace_internal: requires nonthrowing element operations" );
		SIR_CONTAINER_TRY_REQUIRE( !( pOutput == nullptr ), false );
		if ( m_nSize == UINT32_MAX ) {
			return false;
		}
		if constexpr ( TRACK_GENERATIONS ) {
			if ( m_nNextGeneration == UINT64_MAX ) {
				return false;
			}
		}
		Block *pBlock = m_pAvailable;
		if ( pBlock == nullptr ) {
			return try_emplace_new_block<SLOT_ID>( pOutput, std::forward<Args>( args )... );
		}
		const uint64_t nOccupied = pBlock->nOccupied;
		const uint32_t iFree = first_free_bit( nOccupied );
		T *pValue = SIRLifetimeOps<T>::construct( slot( pBlock, iFree ), std::forward<Args>( args )... );
		const uint64_t nUpdated = nOccupied | ( nOccupied + 1 );
		pBlock->nOccupied = nUpdated;
		if constexpr ( TRACK_GENERATIONS ) {
			pBlock->nGenerations[iFree] = ++m_nNextGeneration;
		}
		if ( nUpdated == ( UINT64_MAX >> ( 64 - BLOCK_SIZE ) ) ) {
			detach_available( pBlock );
		}
		++m_nSize;
		if constexpr ( SLOT_ID ) {
			*pOutput = ( pBlock->iBlockId << SLOT_BITS ) | iFree;
		} else if constexpr ( std::is_same<Output, Handle>::value ) {
			*pOutput = { pBlock->nGenerations[iFree], pBlock->iBlockId, SIRIndexOps::encode<SLOT_BITS>( iFree, m_nOwnerId ) };
		} else {
			m_pRecentBlock = pBlock;
			*pOutput = pValue;
		}
		return true;
	}

	Block *resolve_handle_block( Handle rHandle ) const noexcept
	{
		static_assert( TRACK_GENERATIONS, "Generation handles require SIRGenerationColony" );
		if ( rHandle.nGeneration == 0 || m_nOwnerId == 0 || SIRIndexOps::generation<SLOT_BITS>( rHandle.iSlotAndOwner ) != m_nOwnerId ) {
			return nullptr;
		}
		const uint32_t iSlot = SIRIndexOps::index<SLOT_BITS>( rHandle.iSlotAndOwner );
		if ( iSlot >= BLOCK_SIZE || rHandle.iBlockId >= m_BlockById.size() ) {
			return nullptr;
		}
		Block *pBlock = m_BlockById[rHandle.iBlockId];
		const uint64_t nMask = uint64_t( 1 ) << iSlot;
		return ( pBlock->nOccupied & nMask ) != 0 && SIRIndexOps::matches( pBlock->nGenerations[iSlot], rHandle.nGeneration ) ? pBlock : nullptr;
	}

};

template <typename T, auto nBlockSize = 64>
using SIRGenerationColony = SIRColony<T, nBlockSize, true>;

#endif // __SIR_COLONY_H__
