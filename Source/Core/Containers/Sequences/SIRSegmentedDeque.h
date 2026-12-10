// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIR_SEGMENTED_DEQUE_H__
#define __SIR_SEGMENTED_DEQUE_H__
#include <Core/Iterators/SIRIterators.h>
#include <Core/SIRPCH.h>
#include <Core/Algorithms/SIRAlgorithms.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Containers/Sequences/SIRDeque.h>
#include <Core/Containers/Views/SIRIndexedContainerIterator.h>

// Block addresses never change during insertion at either end. The pointer
// directory is a growing ring; indexed iterators are invalidated by insertion.
template <typename T, uint32_t BlockSize = ( sizeof( T ) < 512 ? 512 / sizeof( T ) : 1 )>
class SIRSegmentedDeque
{
	static_assert( BlockSize > 0 && sizeof( T ) <= SIZE_MAX / BlockSize, "Invalid block extent" );
	struct Block
	{
		alignas( T ) unsigned char szStorage[sizeof( T ) * BlockSize];
		T *slot( uint32_t iItem ) noexcept { return reinterpret_cast<T*>( szStorage + sizeof( T ) * iItem ); }
		const T *slot( uint32_t iItem ) const noexcept { return reinterpret_cast<const T*>( szStorage + sizeof( T ) * iItem ); }
	};
public:
	using value_type = T;
	using size_type = uint32_t;
	using iterator = SIRIndexedContainerIterator<SIRSegmentedDeque, false>;
	using const_iterator = SIRIndexedContainerIterator<SIRSegmentedDeque, true>;
	using reverse_iterator = SIRReverseIterator<iterator>;
	using const_reverse_iterator = SIRReverseIterator<const_iterator>;
	explicit SIRSegmentedDeque( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept : m_blocks( pAllocator ) {}
	~SIRSegmentedDeque( void ) noexcept { clear(); }
	SIRSegmentedDeque( const SIRSegmentedDeque& ) = delete;
	SIRSegmentedDeque& operator=( const SIRSegmentedDeque& ) = delete;
	SIRSegmentedDeque( SIRSegmentedDeque&& rOther ) noexcept : SIRSegmentedDeque( rOther.get_allocator() ) { swap( rOther ); }
	SIRSegmentedDeque& operator=( SIRSegmentedDeque&& rOther ) noexcept
	{
		if ( this != &rOther ) { SIRSegmentedDeque staged( std::move( rOther ) ); swap( staged ); }
		return *this;
	}
	uint32_t size( void ) const noexcept { return m_nSize; }
	bool empty( void ) const noexcept { return m_nSize == 0; }
	uint32_t max_size( void ) const noexcept { return UINT32_MAX; }
	const SIRContainerAllocator *get_allocator( void ) const noexcept { return m_blocks.get_allocator(); }
	T& operator[]( uint32_t iItem ) noexcept
	{
		const uint64_t iSlot = static_cast<uint64_t>( m_iOffset ) + iItem;
		return *m_blocks[static_cast<uint32_t>( iSlot / BlockSize )]->slot( static_cast<uint32_t>( iSlot % BlockSize ) );
	}
	const T& operator[]( uint32_t iItem ) const noexcept
	{
		const uint64_t iSlot = static_cast<uint64_t>( m_iOffset ) + iItem;
		return *m_blocks[static_cast<uint32_t>( iSlot / BlockSize )]->slot( static_cast<uint32_t>( iSlot % BlockSize ) );
	}
	T *try_at( uint32_t iItem ) noexcept { return iItem < size() ? &operator[]( iItem ) : nullptr; }
	const T *try_at( uint32_t iItem ) const noexcept { return iItem < size() ? &operator[]( iItem ) : nullptr; }
	T& front( void ) noexcept { return *m_blocks.front()->slot( m_iOffset ); }
	const T& front( void ) const noexcept { return *m_blocks.front()->slot( m_iOffset ); }
	T& back( void ) noexcept
	{
		const uint32_t iSlot = static_cast<uint32_t>( ( static_cast<uint64_t>( m_iOffset ) + m_nSize - 1 ) % BlockSize );
		return *m_blocks.back()->slot( iSlot );
	}
	const T& back( void ) const noexcept
	{
		const uint32_t iSlot = static_cast<uint32_t>( ( static_cast<uint64_t>( m_iOffset ) + m_nSize - 1 ) % BlockSize );
		return *m_blocks.back()->slot( iSlot );
	}
	iterator begin( void ) noexcept { return iterator( this, 0 ); }
	iterator end( void ) noexcept { return iterator( this, size() ); }
	const_iterator begin( void ) const noexcept { return const_iterator( this, 0 ); }
	const_iterator end( void ) const noexcept { return const_iterator( this, size() ); }
	const_iterator cbegin( void ) const noexcept { return begin(); }
	const_iterator cend( void ) const noexcept { return end(); }
	reverse_iterator rbegin( void ) noexcept { return reverse_iterator( end() ); }
	reverse_iterator rend( void ) noexcept { return reverse_iterator( begin() ); }
	const_reverse_iterator rbegin( void ) const noexcept { return const_reverse_iterator( end() ); }
	const_reverse_iterator rend( void ) const noexcept { return const_reverse_iterator( begin() ); }
	const_reverse_iterator crbegin( void ) const noexcept { return rbegin(); }
	const_reverse_iterator crend( void ) const noexcept { return rend(); }
	template <typename... Args> bool emplace_back( Args&&... args ) noexcept
	{
		static_assert( std::is_nothrow_constructible<T, Args...>::value, "Construction must not throw" );
		if ( m_nSize == UINT32_MAX ) { return false; }
		const uint32_t iSlot = static_cast<uint32_t>( ( static_cast<uint64_t>( m_iOffset ) + m_nSize ) % BlockSize );
		if ( iSlot == 0 && !add_block( false ) ) {
			return false;
		}
		new ( m_blocks.back()->slot( iSlot ) ) T( std::forward<Args>( args )... );
		++m_nSize;
		return true;
	}
	template <typename... Args> bool emplace_front( Args&&... args ) noexcept
	{
		static_assert( std::is_nothrow_constructible<T, Args...>::value, "Construction must not throw" );
		if ( m_nSize == UINT32_MAX ) { return false; }
		if ( m_iOffset == 0 ) {
			if ( !add_block( true ) ) { return false; }
			m_iOffset = BlockSize;
		}
		--m_iOffset;
		new ( m_blocks.front()->slot( m_iOffset ) ) T( std::forward<Args>( args )... );
		++m_nSize;
		return true;
	}
	bool push_back( const T& rValue ) noexcept { return emplace_back( rValue ); }
	bool push_back( T&& rValue ) noexcept { return emplace_back( std::move( rValue ) ); }
	bool push_front( const T& rValue ) noexcept { return emplace_front( rValue ); }
	bool push_front( T&& rValue ) noexcept { return emplace_front( std::move( rValue ) ); }
	SIR_FORCEINLINE bool pop_back( void ) noexcept
	{
		if ( empty() ) {
			return false;
		}
		if constexpr ( !std::is_trivially_destructible<T>::value ) {
			back().~T();
		}
		--m_nSize;
		if ( m_nSize == 0 || ( static_cast<uint64_t>( m_iOffset ) + m_nSize ) % BlockSize == 0 ) {
			finish_pop_back();
		}
		return true;
	}
	SIR_FORCEINLINE bool pop_front( void ) noexcept
	{
		if ( empty() ) {
			return false;
		}
		if constexpr ( !std::is_trivially_destructible<T>::value ) {
			front().~T();
		}
		++m_iOffset;
		--m_nSize;
		if ( m_nSize == 0 || m_iOffset == BlockSize ) {
			finish_pop_front();
		}
		return true;
	}
	// Prewarm one spare block and enough directory slots for fixed-population FIFO.
	// Call after initial population, before starting the consumer/producer loop.
	bool try_prepare_fifo( void ) noexcept
	{
		const uint64_t nBlocks = m_nSize == 0 ? 1 : ( uint64_t( m_nSize ) + 2ULL * BlockSize - 2 ) / BlockSize;
		if ( nBlocks > UINT32_MAX || !m_blocks.reserve( static_cast<uint32_t>( nBlocks ) ) ) {
			return false;
		}
		if ( nBlocks <= m_blocks.size() ) {
			release_spare();
			return true;
		}
		if ( m_pSpare == nullptr ) {
			void *pMemory = nullptr;
			if ( !SIRRawStorage::tryAllocate( get_allocator(), sizeof( Block ), alignof( Block ), &pMemory ) ) {
				return false;
			}
			m_pSpare = new ( pMemory ) Block;
		}
		return true;
	}
	void clear( void ) noexcept
	{
		while ( !empty() ) { pop_back(); }
		release_spare();
	}
	void swap( SIRSegmentedDeque& rOther ) noexcept
	{
		m_blocks.swap( rOther.m_blocks );
		std::swap( m_nSize, rOther.m_nSize );
		std::swap( m_iOffset, rOther.m_iOffset );
		std::swap( m_pSpare, rOther.m_pSpare );
	}
	template <typename I, typename std::enable_if<!std::is_integral<I>::value, int>::type = 0> bool assign( I first, I last ) noexcept
	{
		SIRSegmentedDeque staged( get_allocator() );
		for ( ; first != last; ++first ) { if ( !staged.emplace_back( *first ) ) { return false; } }
		swap( staged );
		return true;
	}
	bool assign( uint32_t nCount, const T& rValue ) noexcept
	{
		SIRSegmentedDeque staged( get_allocator() );
		for ( uint32_t iItem = 0; iItem < nCount; ++iItem ) { if ( !staged.push_back( rValue ) ) { return false; } }
		swap( staged );
		return true;
	}
	bool try_copy_from( const SIRSegmentedDeque& rOther ) noexcept { return assign( rOther.begin(), rOther.end() ); }
	bool resize( uint32_t nCount, const T& rValue ) noexcept
	{
		const uint32_t nOldSize = size();
		while ( size() > nCount ) { pop_back(); }
		while ( size() < nCount ) {
			if ( !push_back( rValue ) ) {
				while ( size() > nOldSize ) { pop_back(); }
				return false;
			}
		}
		return true;
	}
	bool resize( uint32_t nCount ) noexcept
	{
		const uint32_t nOldSize = size();
		while ( size() > nCount ) { pop_back(); }
		while ( size() < nCount ) {
			if ( !emplace_back() ) {
				while ( size() > nOldSize ) { pop_back(); }
				return false;
			}
		}
		return true;
	}
	template <typename... Args> bool try_emplace( const_iterator position, iterator *pResult, Args&&... args ) noexcept
	{
		static_assert( std::is_nothrow_move_assignable<T>::value && std::is_nothrow_move_constructible<T>::value, "Positional insertion requires nonthrowing movement" );
		static_assert( std::is_nothrow_constructible<T, Args...>::value, "Construction must not throw" );
		const uint32_t iIndex = static_cast<uint32_t>( position - cbegin() );
		if ( iIndex > size() ) { return false; }
		if ( iIndex == size() ) { if ( !emplace_back( std::forward<Args>( args )... ) ) { return false; } }
		else if ( iIndex == 0 ) { if ( !emplace_front( std::forward<Args>( args )... ) ) { return false; } }
		else {
			const uint32_t nOldSize = size();
			if ( nOldSize == UINT32_MAX ) { return false; }
			const bool bFront = iIndex < nOldSize - iIndex;
			const uint32_t iBackSlot = static_cast<uint32_t>( ( uint64_t( m_iOffset ) + nOldSize ) % BlockSize );
			const bool bNewBlock = bFront ? m_iOffset == 0 : iBackSlot == 0;
			if ( bNewBlock && !add_block( bFront ) ) { return false; }
			// Blocks do not relocate. Construct before moving any live element.
			T staged( std::forward<Args>( args )... );
			if ( bFront ) {
				T& rOldFront = bNewBlock ? *m_blocks[1]->slot( 0 ) : front();
				if ( bNewBlock ) { m_iOffset = BlockSize; }
				--m_iOffset;
				new ( m_blocks.front()->slot( m_iOffset ) ) T( std::move( rOldFront ) );
				++m_nSize;
				for ( uint32_t iItem = 1; iItem < iIndex; ++iItem ) {
					operator[]( iItem ) = std::move( operator[]( iItem + 1 ) );
				}
			} else {
				T& rOldBack = bNewBlock ? *m_blocks[m_blocks.size() - 2]->slot( BlockSize - 1 ) : back();
				new ( m_blocks.back()->slot( iBackSlot ) ) T( std::move( rOldBack ) );
				++m_nSize;
				for ( uint32_t iItem = nOldSize - 1; iItem > iIndex; --iItem ) {
					operator[]( iItem ) = std::move( operator[]( iItem - 1 ) );
				}
			}
			operator[]( iIndex ) = std::move( staged );
		}
		if ( pResult != nullptr ) { *pResult = iterator( this, iIndex ); }
		return true;
	}
	bool try_insert( const_iterator position, const T& rValue, iterator *pResult = nullptr ) noexcept { return try_emplace( position, pResult, rValue ); }
	bool try_insert( const_iterator position, T&& rValue, iterator *pResult = nullptr ) { return try_emplace( position, pResult, std::move( rValue ) ); }
	bool assign( std::initializer_list<T> values ) { return assign( values.begin(), values.end() ); }
	template <typename I> bool try_insert_range( const_iterator position, I first, I last, iterator *pResult = nullptr )
	{
		const uint32_t iIndex = static_cast<uint32_t>( position - cbegin() );
		if ( iIndex > size() ) { return false; }
		SIRSegmentedDeque staged( get_allocator() );
		if ( !staged.assign( first, last ) ) { return false; }
		return insert_staged( iIndex, staged, pResult );
	}
	bool try_insert( const_iterator position, uint32_t nCount, const T& rValue, iterator *pResult = nullptr )
	{
		const uint32_t iIndex = static_cast<uint32_t>( position - cbegin() );
		if ( iIndex > size() || nCount > max_size() - size() ) { return false; }
		SIRSegmentedDeque staged( get_allocator() );
		if ( !staged.assign( nCount, rValue ) ) { return false; }
		return insert_staged( iIndex, staged, pResult );
	}
	bool try_insert( const_iterator position, std::initializer_list<T> values, iterator *pResult = nullptr )
	{
		return try_insert_range( position, values.begin(), values.end(), pResult );
	}
	bool operator==( const SIRSegmentedDeque& rOther ) const { return SIRAlgorithms::equal( begin(), end(), rOther.begin(), rOther.end() ); }
	bool operator!=( const SIRSegmentedDeque& rOther ) const { return !( *this == rOther ); }
	bool operator<( const SIRSegmentedDeque& rOther ) const { return SIRAlgorithms::lexicographical_compare( begin(), end(), rOther.begin(), rOther.end() ); }
	bool operator>( const SIRSegmentedDeque& rOther ) const { return rOther < *this; }
	bool operator<=( const SIRSegmentedDeque& rOther ) const { return !( rOther < *this ); }
	bool operator>=( const SIRSegmentedDeque& rOther ) const { return !( *this < rOther ); }
	iterator erase( const_iterator first, const_iterator last ) noexcept
	{
		static_assert( std::is_nothrow_move_assignable<T>::value, "Erasure requires nonthrowing move assignment" );
		const uint32_t iFirst = static_cast<uint32_t>( first - cbegin() );
		const uint32_t nCount = static_cast<uint32_t>( last - first );
		if ( iFirst > size() || nCount > size() - iFirst ) { return end(); }
		if ( nCount == 0 ) { return iterator( this, iFirst ); }
		if ( iFirst == 0 || iFirst < size() - iFirst - nCount ) {
			for ( uint32_t iItem = iFirst; iItem != 0; --iItem ) {
				operator[]( iItem + nCount - 1 ) = std::move( operator[]( iItem - 1 ) );
			}
			for ( uint32_t iItem = 0; iItem < nCount; ++iItem ) {
				pop_front();
			}
		} else {
			for ( uint32_t iItem = iFirst; iItem < size() - nCount; ++iItem ) { operator[]( iItem ) = std::move( operator[]( iItem + nCount ) ); }
			for ( uint32_t iItem = 0; iItem < nCount; ++iItem ) { pop_back(); }
		}
		return iterator( this, iFirst );
	}
	iterator erase( const_iterator position ) noexcept { return position == cend() ? end() : erase( position, position + 1 ); }
private:
	SIR_NOINLINE void finish_pop_back( void ) noexcept
	{
		if ( m_nSize == 0 ) {
			release_all_blocks();
		} else {
			recycle_block( m_blocks.back() );
			m_blocks.pop_back();
		}
	}
	SIR_NOINLINE void finish_pop_front( void ) noexcept
	{
		if ( m_nSize == 0 ) {
			release_all_blocks();
		} else {
			recycle_block( m_blocks.front() );
			m_blocks.pop_front();
			m_iOffset = 0;
		}
	}
	bool insert_staged( uint32_t iIndex, SIRSegmentedDeque& rStaged, iterator *pResult )
	{
		static_assert( std::is_nothrow_move_constructible<T>::value && std::is_nothrow_move_assignable<T>::value, "Range insertion requires nonthrowing movement" );
		const uint32_t nOld = size();
		const uint32_t nCount = rStaged.size();
		if ( nCount > max_size() - nOld ) { return false; }
		if ( iIndex == 0 ) {
			for ( uint32_t i = nCount; i != 0; --i ) {
				if ( !emplace_front( std::move( rStaged[i - 1] ) ) ) {
					while ( size() > nOld ) { pop_front(); }
					return false;
				}
			}
		} else {
			for ( uint32_t i = 0; i < nCount; ++i ) {
				if ( !emplace_back( std::move( rStaged[i] ) ) ) {
					while ( size() > nOld ) { pop_back(); }
					return false;
				}
			}
			if ( iIndex != nOld && nCount != 0 ) { SIRAlgorithms::rotate( begin() + iIndex, begin() + nOld, end() ); }
		}
		if ( pResult != nullptr ) { *pResult = iterator( this, iIndex ); }
		return true;
	}
	bool add_block( bool bFront ) noexcept
	{
		Block *pBlock = m_pSpare;
		if ( pBlock == nullptr ) {
			void *pMemory = nullptr;
			if ( !SIRRawStorage::tryAllocate( get_allocator(), sizeof( Block ), alignof( Block ), &pMemory ) ) { return false; }
			pBlock = new ( pMemory ) Block;
		}
		const bool bSuccess = bFront ? m_blocks.push_front( pBlock ) : m_blocks.push_back( pBlock );
		if ( bSuccess ) { m_pSpare = nullptr; }
		else if ( pBlock != m_pSpare ) { release_block( pBlock ); }
		return bSuccess;
	}
	void release_block( Block *pBlock ) noexcept
	{
		pBlock->~Block();
		SIRRawStorage::deallocate( get_allocator(), pBlock, sizeof( Block ), alignof( Block ) );
	}
	void release_spare( void ) noexcept
	{
		if ( m_pSpare != nullptr ) {
			release_block( m_pSpare );
			m_pSpare = nullptr;
		}
	}
	void recycle_block( Block *pBlock ) noexcept
	{
		if ( m_pSpare == nullptr ) { m_pSpare = pBlock; }
		else { release_block( pBlock ); }
	}
	void release_all_blocks( void ) noexcept
	{
		while ( !m_blocks.empty() ) { recycle_block( m_blocks.back() ); m_blocks.pop_back(); }
		m_iOffset = 0;
	}
	SIRDeque<Block*> m_blocks;
	Block *m_pSpare = nullptr;
	uint32_t m_iOffset = 0;
	uint32_t m_nSize = 0;
};
#endif // __SIR_SEGMENTED_DEQUE_H__
