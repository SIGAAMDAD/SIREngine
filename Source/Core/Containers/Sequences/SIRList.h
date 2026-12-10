// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIR_LIST_H__
#define __SIR_LIST_H__
#include <Core/Iterators/SIRIterators.h>
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Algorithms/SIRAlgorithms.h>

// Owning circular doubly linked list. Only the erased node loses its references.
// Descriptor identity is required for allocation-free transfer.
template <typename T>
class SIRList
{
	struct Link
	{
		Link *pNext;
		Link *pPrevious;
	};
	struct Node : Link
	{
		template <typename... Args>
		explicit Node( Args&&... args ) noexcept
			: Link{ nullptr, nullptr }, value( std::forward<Args>( args )... )
		{
			static_assert( std::is_nothrow_constructible<T, Args...>::value, "Node construction must not throw" );
		}
		T value;
	};

public:
	using value_type = T;
	using size_type = uint32_t;
	using reference = T&;
	using const_reference = const T&;

	template <bool bConst>
	class Iterator
	{
		friend class SIRList;
		template <bool> friend class Iterator;
		using LinkType = typename std::conditional<bConst, const Link, Link>::type;
		using NodeType = typename std::conditional<bConst, const Node, Node>::type;
		explicit Iterator( LinkType *pLink ) noexcept : m_pLink( pLink ) {}
	public:
		using value_type = T;
		using difference_type = ptrdiff_t;
		using iterator_category = std::bidirectional_iterator_tag;
		using reference = typename std::conditional<bConst, const T&, T&>::type;
		using pointer = typename std::conditional<bConst, const T*, T*>::type;
		Iterator( void ) noexcept = default;
		template <bool bOther, typename std::enable_if<bConst && !bOther, int>::type = 0>
		Iterator( const Iterator<bOther>& rOther ) noexcept : m_pLink( rOther.m_pLink ) {}
		reference operator*( void ) const noexcept { return static_cast<NodeType*>( m_pLink )->value; }
		pointer operator->( void ) const noexcept { return &operator*(); }
		Iterator& operator++( void ) noexcept { m_pLink = m_pLink->pNext; return *this; }
		Iterator operator++( int ) noexcept { Iterator previous( *this ); ++*this; return previous; }
		Iterator& operator--( void ) noexcept { m_pLink = m_pLink->pPrevious; return *this; }
		Iterator operator--( int ) noexcept { Iterator previous( *this ); --*this; return previous; }
		template <bool bOther> bool operator==( const Iterator<bOther>& rOther ) const noexcept { return m_pLink == rOther.m_pLink; }
		template <bool bOther> bool operator!=( const Iterator<bOther>& rOther ) const noexcept { return !( *this == rOther ); }
	private:
		LinkType *m_pLink = nullptr;
	};
	using iterator = Iterator<false>;
	using const_iterator = Iterator<true>;
	using reverse_iterator = SIRReverseIterator<iterator>;
	using const_reverse_iterator = SIRReverseIterator<const_iterator>;

	explicit SIRList( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept : m_pAllocator( pAllocator ) {}
	~SIRList( void ) noexcept { clear(); }
	SIRList( const SIRList& ) = delete;
	SIRList& operator=( const SIRList& ) = delete;
	SIRList( SIRList&& rOther ) noexcept : SIRList( rOther.m_pAllocator ) { splice( end(), rOther ); }
	SIRList& operator=( SIRList&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			clear();
			m_pAllocator = rOther.m_pAllocator;
			splice( end(), rOther );
		}
		return *this;
	}
	iterator begin( void ) noexcept { return iterator( m_root.pNext ); }
	iterator end( void ) noexcept { return iterator( &m_root ); }
	const_iterator begin( void ) const noexcept { return const_iterator( m_root.pNext ); }
	const_iterator end( void ) const noexcept { return const_iterator( &m_root ); }
	const_iterator cbegin( void ) const noexcept { return begin(); }
	const_iterator cend( void ) const noexcept { return end(); }
	reverse_iterator rbegin( void ) noexcept { return reverse_iterator( end() ); }
	reverse_iterator rend( void ) noexcept { return reverse_iterator( begin() ); }
	const_reverse_iterator rbegin( void ) const noexcept { return const_reverse_iterator( end() ); }
	const_reverse_iterator rend( void ) const noexcept { return const_reverse_iterator( begin() ); }
	const_reverse_iterator crbegin( void ) const noexcept { return rbegin(); }
	const_reverse_iterator crend( void ) const noexcept { return rend(); }
	uint32_t size( void ) const noexcept { return m_nSize; }
	bool empty( void ) const noexcept { return m_nSize == 0; }
	bool operator==( const SIRList& rOther ) const { return SIRAlgorithms::equal( begin(), end(), rOther.begin(), rOther.end() ); }
	bool operator!=( const SIRList& rOther ) const { return !( *this == rOther ); }
	bool operator<( const SIRList& rOther ) const { return SIRAlgorithms::lexicographical_compare( begin(), end(), rOther.begin(), rOther.end() ); }
	bool operator>( const SIRList& rOther ) const { return rOther < *this; }
	bool operator<=( const SIRList& rOther ) const { return !( rOther < *this ); }
	bool operator>=( const SIRList& rOther ) const { return !( *this < rOther ); }

	uint32_t max_size( void ) const noexcept { return UINT32_MAX; }
	const SIRContainerAllocator *get_allocator( void ) const noexcept { return m_pAllocator; }
	T& front( void ) noexcept { return *begin(); }
	const T& front( void ) const noexcept { return *begin(); }
	T& back( void ) noexcept { return *rbegin(); }
	const T& back( void ) const noexcept { return *rbegin(); }
	T *try_front( void ) noexcept { return empty() ? nullptr : &front(); }
	T *try_back( void ) noexcept { return empty() ? nullptr : &back(); }
	const T *try_front( void ) const noexcept { return empty() ? nullptr : &front(); }
	const T *try_back( void ) const noexcept { return empty() ? nullptr : &back(); }

	template <typename... Args>
	bool try_emplace( const_iterator position, iterator *pResult, Args&&... args ) noexcept
	{
		if ( m_nSize == UINT32_MAX ) {
			return false;
		}
		void *pMemory = nullptr;
		if ( !SIRRawStorage::tryAllocate( m_pAllocator, sizeof( Node ), alignof( Node ), &pMemory ) ) {
			return false;
		}
		Node *pNode = new ( pMemory ) Node( std::forward<Args>( args )... );
		Link *pPosition = const_cast<Link*>( position.m_pLink );
		link_before( pPosition, pNode, pNode );
		++m_nSize;
		if ( pResult != nullptr ) {
			*pResult = iterator( pNode );
		}
		return true;
	}
	bool try_insert( const_iterator position, const T& rValue, iterator *pResult = nullptr ) noexcept { return try_emplace( position, pResult, rValue ); }
	bool try_insert( const_iterator position, T&& rValue, iterator *pResult = nullptr ) noexcept { return try_emplace( position, pResult, std::move( rValue ) ); }
	bool insert( const_iterator position, const T& rValue ) noexcept { return try_emplace( position, nullptr, rValue ); }
	bool insert( const_iterator position, T&& rValue ) noexcept { return try_emplace( position, nullptr, std::move( rValue ) ); }
	template <typename... Args> bool emplace_back( Args&&... args ) noexcept { return try_emplace( end(), nullptr, std::forward<Args>( args )... ); }
	template <typename... Args> bool emplace_front( Args&&... args ) noexcept { return try_emplace( begin(), nullptr, std::forward<Args>( args )... ); }
	bool push_back( const T& rValue ) noexcept { return emplace_back( rValue ); }
	bool push_back( T&& rValue ) noexcept { return emplace_back( std::move( rValue ) ); }
	bool push_front( const T& rValue ) noexcept { return emplace_front( rValue ); }
	bool push_front( T&& rValue ) noexcept { return emplace_front( std::move( rValue ) ); }

	template <typename I>
	bool insert_range( const_iterator position, I first, I last ) noexcept
	{
		SIRList staged( m_pAllocator );
		for ( ; first != last; ++first ) {
			if ( !staged.emplace_back( *first ) ) {
				return false;
			}
		}
		return splice( position, staged );
	}
	bool insert( const_iterator position, uint32_t nCount, const T& rValue ) noexcept
	{
		SIRList staged( m_pAllocator );
		for ( uint32_t iItem = 0; iItem < nCount; ++iItem ) {
			if ( !staged.push_back( rValue ) ) {
				return false;
			}
		}
		return splice( position, staged );
	}
	bool try_insert( const_iterator position, uint32_t nCount, const T& rValue ) noexcept { return insert( position, nCount, rValue ); }
	bool try_insert( const_iterator position, std::initializer_list<T> values ) noexcept { return insert_range( position, values.begin(), values.end() ); }
	bool assign( std::initializer_list<T> values ) noexcept { return assign( values.begin(), values.end() ); }
	iterator erase( const_iterator position ) noexcept
	{
		Link *pLink = const_cast<Link*>( position.m_pLink );
		if ( pLink == &m_root ) {
			return end();
		}
		Link *pNext = pLink->pNext;
		unlink( pLink, pLink );
		Node *pNode = static_cast<Node*>( pLink );
		pNode->~Node();
		SIRRawStorage::deallocate( m_pAllocator, pNode, sizeof( Node ), alignof( Node ) );
		--m_nSize;
		return iterator( pNext );
	}
	iterator erase( const_iterator first, const_iterator last ) noexcept
	{
		while ( first != last ) {
			first = erase( first );
		}
		return iterator( const_cast<Link*>( last.m_pLink ) );
	}
	bool pop_front( void ) noexcept
	{
		if ( empty() ) { return false; }
		erase( begin() );
		return true;
	}
	bool pop_back( void ) noexcept
	{
		if ( empty() ) { return false; }
		erase( --end() );
		return true;
	}
	void clear( void ) noexcept { erase( begin(), end() ); }
	bool splice( const_iterator position, SIRList& rSource ) noexcept
	{
		if ( this == &rSource || rSource.empty() ) { return true; }
		if ( m_pAllocator != rSource.m_pAllocator || rSource.m_nSize > UINT32_MAX - m_nSize ) { return false; }
		Link *pFirst = rSource.m_root.pNext;
		Link *pLast = rSource.m_root.pPrevious;
		unlink( pFirst, pLast );
		link_before( const_cast<Link*>( position.m_pLink ), pFirst, pLast );
		m_nSize += rSource.m_nSize;
		rSource.m_nSize = 0;
		return true;
	}
	bool splice( const_iterator position, SIRList& rSource, const_iterator item ) noexcept
	{
		const_iterator last = item;
		++last;
		return splice( position, rSource, item, last );
	}
	bool splice( const_iterator position, SIRList& rSource, const_iterator first, const_iterator last ) noexcept
	{
		if ( first == last ) { return true; }
		if ( m_pAllocator != rSource.m_pAllocator ) { return false; }
		uint32_t nCount = 0;
		for ( const_iterator it = first; it != last; ++it ) {
			if ( it == position ) { return this == &rSource; }
			++nCount;
		}
		if ( this != &rSource && nCount > UINT32_MAX - m_nSize ) { return false; }
		if ( position == last ) { return true; }
		Link *pFirst = const_cast<Link*>( first.m_pLink );
		Link *pLast = last.m_pLink->pPrevious;
		unlink( pFirst, pLast );
		link_before( const_cast<Link*>( position.m_pLink ), pFirst, pLast );
		if ( this != &rSource ) {
			m_nSize += nCount;
			rSource.m_nSize -= nCount;
		}
		return true;
	}
	void swap( SIRList& rOther ) noexcept
	{
		if ( this == &rOther ) { return; }
		SIRList temp( std::move( rOther ) );
		rOther = std::move( *this );
		*this = std::move( temp );
	}
	template <typename I, typename std::enable_if<!std::is_integral<I>::value, int>::type = 0> bool assign( I first, I last ) noexcept
	{
		SIRList staged( m_pAllocator );
		if ( !staged.insert_range( staged.end(), first, last ) ) { return false; }
		swap( staged );
		return true;
	}
	bool try_copy_from( const SIRList& rOther ) noexcept { return assign( rOther.begin(), rOther.end() ); }
	bool assign( uint32_t nCount, const T& rValue ) noexcept
	{
		SIRList staged( m_pAllocator );
		if ( !staged.insert( staged.end(), nCount, rValue ) ) { return false; }
		swap( staged );
		return true;
	}
	bool resize( uint32_t nCount, const T& rValue ) noexcept
	{
		if ( nCount > m_nSize ) { return insert( end(), nCount - m_nSize, rValue ); }
		while ( m_nSize > nCount ) { pop_back(); }
		return true;
	}
	bool resize( uint32_t nCount ) noexcept
	{
		if ( nCount <= m_nSize ) {
			while ( m_nSize > nCount ) { pop_back(); }
			return true;
		}
		SIRList staged( m_pAllocator );
		for ( uint32_t iItem = m_nSize; iItem < nCount; ++iItem ) {
			if ( !staged.emplace_back() ) { return false; }
		}
		return splice( end(), staged );
	}
	template <typename P> uint32_t remove_if( P predicate )
	{
		uint32_t nRemoved = 0;
		iterator it = begin();
		while ( it != end() ) {
			if ( predicate( *it ) ) { it = erase( it ); ++nRemoved; }
			else { ++it; }
		}
		return nRemoved;
	}
	uint32_t remove( const T& rValue )
	{
		// Keep an aliased value alive until comparisons are complete.
		SIRList removed( m_pAllocator );
		iterator it = begin();
		while ( it != end() ) {
			iterator current = it++;
			if ( *current == rValue ) { removed.splice( removed.end(), *this, current ); }
		}
		return removed.size();
	}
	template <typename P = std::equal_to<T>> uint32_t unique( P predicate = P{} )
	{
		uint32_t nRemoved = 0;
		if ( empty() ) { return 0; }
		iterator previous = begin();
		iterator it = previous;
		++it;
		while ( it != end() ) {
			if ( predicate( *previous, *it ) ) { it = erase( it ); ++nRemoved; }
			else { previous = it; ++it; }
		}
		return nRemoved;
	}
	void reverse( void ) noexcept
	{
		Link *pLink = &m_root;
		do {
			Link *pNext = pLink->pNext;
			pLink->pNext = pLink->pPrevious;
			pLink->pPrevious = pNext;
			pLink = pNext;
		} while ( pLink != &m_root );
	}
	template <typename C = std::less<T>> bool merge( SIRList& rSource, C compare = C{} )
	{
		if ( this == &rSource ) { return true; }
		if ( m_pAllocator != rSource.m_pAllocator || rSource.size() > UINT32_MAX - size() ) { return false; }
		iterator it = begin();
		while ( !rSource.empty() && it != end() ) {
			if ( compare( rSource.front(), *it ) ) { splice( it, rSource, rSource.begin() ); }
			else { ++it; }
		}
		return splice( end(), rSource );
	}
	template <typename C = std::less<T>> void sort( C compare = C{} )
	{
		if ( m_nSize < 2 ) { return; }
		SIRList right( m_pAllocator );
		iterator middle = begin();
		for ( uint32_t iItem = 0; iItem < m_nSize / 2; ++iItem ) { ++middle; }
		right.splice( right.end(), *this, middle, end() );
		sort( compare );
		right.sort( compare );
		merge( right, compare );
	}
private:
	static void unlink( Link *pFirst, Link *pLast ) noexcept
	{
		pFirst->pPrevious->pNext = pLast->pNext;
		pLast->pNext->pPrevious = pFirst->pPrevious;
	}
	static void link_before( Link *pPosition, Link *pFirst, Link *pLast ) noexcept
	{
		pFirst->pPrevious = pPosition->pPrevious;
		pPosition->pPrevious->pNext = pFirst;
		pLast->pNext = pPosition;
		pPosition->pPrevious = pLast;
	}
	const SIRContainerAllocator *m_pAllocator;
	Link m_root{ &m_root, &m_root };
	uint32_t m_nSize = 0;
};
#endif // __SIR_LIST_H__
