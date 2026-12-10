// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIR_FORWARD_LIST_H__
#define __SIR_FORWARD_LIST_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Algorithms/SIRAlgorithms.h>

// Owning singly linked list. Node transfer requires identical allocator descriptors.
template <typename T>
class SIRForwardList
{
	struct Link { Link *pNext = nullptr; };
	struct Node : Link
	{
		template <typename... Args> explicit Node( Args&&... args ) noexcept : value( std::forward<Args>( args )... )
		{
			static_assert( std::is_nothrow_constructible<T, Args...>::value, "Node construction must not throw" );
		}
		T value;
	};
public:
	using value_type = T;
	using size_type = uint32_t;
	template <bool bConst>
	class Iterator
	{
		friend class SIRForwardList;
		template <bool> friend class Iterator;
		using LinkType = typename std::conditional<bConst, const Link, Link>::type;
		using NodeType = typename std::conditional<bConst, const Node, Node>::type;
		explicit Iterator( LinkType *pLink ) noexcept : m_pLink( pLink ) {}
	public:
		using iterator_category = std::forward_iterator_tag;
		using value_type = T;
		using difference_type = ptrdiff_t;
		using reference = typename std::conditional<bConst, const T&, T&>::type;
		using pointer = typename std::conditional<bConst, const T*, T*>::type;
		Iterator( void ) noexcept = default;
		template <bool bOther, typename std::enable_if<bConst && !bOther, int>::type = 0>
		Iterator( const Iterator<bOther>& rOther ) noexcept : m_pLink( rOther.m_pLink ) {}
		reference operator*( void ) const noexcept { return static_cast<NodeType*>( m_pLink )->value; }
		pointer operator->( void ) const noexcept { return &operator*(); }
		Iterator& operator++( void ) noexcept { m_pLink = m_pLink->pNext; return *this; }
		Iterator operator++( int ) noexcept { Iterator previous( *this ); ++*this; return previous; }
		template <bool bOther> bool operator==( const Iterator<bOther>& rOther ) const noexcept { return m_pLink == rOther.m_pLink; }
		template <bool bOther> bool operator!=( const Iterator<bOther>& rOther ) const noexcept { return !( *this == rOther ); }
	private:
		LinkType *m_pLink = nullptr;
	};
	using iterator = Iterator<false>;
	using const_iterator = Iterator<true>;
	explicit SIRForwardList( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept : m_pAllocator( pAllocator ) {}
	~SIRForwardList( void ) noexcept { clear(); }
	SIRForwardList( const SIRForwardList& ) = delete;
	SIRForwardList& operator=( const SIRForwardList& ) = delete;
	SIRForwardList( SIRForwardList&& rOther ) noexcept : m_pAllocator( rOther.m_pAllocator ), m_root( rOther.m_root ) { rOther.m_root.pNext = nullptr; }
	SIRForwardList& operator=( SIRForwardList&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			clear();
			m_pAllocator = rOther.m_pAllocator;
			m_root = rOther.m_root;
			rOther.m_root.pNext = nullptr;
		}
		return *this;
	}
	iterator before_begin( void ) noexcept { return iterator( &m_root ); }
	const_iterator before_begin( void ) const noexcept { return const_iterator( &m_root ); }
	const_iterator cbefore_begin( void ) const noexcept { return before_begin(); }
	iterator begin( void ) noexcept { return iterator( m_root.pNext ); }
	iterator end( void ) noexcept { return iterator(); }
	const_iterator begin( void ) const noexcept { return const_iterator( m_root.pNext ); }
	const_iterator end( void ) const noexcept { return const_iterator(); }
	const_iterator cbegin( void ) const noexcept { return begin(); }
	const_iterator cend( void ) const noexcept { return end(); }
	bool empty( void ) const noexcept { return m_root.pNext == nullptr; }
	T& front( void ) noexcept { return *begin(); }
	const T& front( void ) const noexcept { return *begin(); }
	T *try_front( void ) noexcept { return empty() ? nullptr : &front(); }
	const T *try_front( void ) const noexcept { return empty() ? nullptr : &front(); }
	const SIRContainerAllocator *get_allocator( void ) const noexcept { return m_pAllocator; }
	bool operator==( const SIRForwardList& rOther ) const { return SIRAlgorithms::equal( begin(), end(), rOther.begin(), rOther.end() ); }
	bool operator!=( const SIRForwardList& rOther ) const { return !( *this == rOther ); }
	bool operator<( const SIRForwardList& rOther ) const { return SIRAlgorithms::lexicographical_compare( begin(), end(), rOther.begin(), rOther.end() ); }
	bool operator>( const SIRForwardList& rOther ) const { return rOther < *this; }
	bool operator<=( const SIRForwardList& rOther ) const { return !( rOther < *this ); }
	bool operator>=( const SIRForwardList& rOther ) const { return !( *this < rOther ); }

	uint32_t max_size( void ) const noexcept { return UINT32_MAX; }
	template <typename... Args> bool try_emplace_after( const_iterator position, iterator *pResult, Args&&... args ) noexcept
	{
		if ( position == end() ) { return false; }
		void *pMemory = nullptr;
		if ( !SIRRawStorage::tryAllocate( m_pAllocator, sizeof( Node ), alignof( Node ), &pMemory ) ) { return false; }
		Node *pNode = new ( pMemory ) Node( std::forward<Args>( args )... );
		Link *pPosition = const_cast<Link*>( position.m_pLink );
		pNode->pNext = pPosition->pNext;
		pPosition->pNext = pNode;
		if ( pResult != nullptr ) { *pResult = iterator( pNode ); }
		return true;
	}
	bool insert_after( const_iterator position, const T& rValue ) noexcept { return try_emplace_after( position, nullptr, rValue ); }
	bool insert_after( const_iterator position, T&& rValue ) noexcept { return try_emplace_after( position, nullptr, std::move( rValue ) ); }
	template <typename... Args> bool emplace_front( Args&&... args ) noexcept { return try_emplace_after( before_begin(), nullptr, std::forward<Args>( args )... ); }
	bool push_front( const T& rValue ) noexcept { return emplace_front( rValue ); }
	bool push_front( T&& rValue ) noexcept { return emplace_front( std::move( rValue ) ); }
	iterator erase_after( const_iterator position ) noexcept
	{
		Link *pPosition = const_cast<Link*>( position.m_pLink );
		if ( pPosition == nullptr || pPosition->pNext == nullptr ) { return end(); }
		Node *pNode = static_cast<Node*>( pPosition->pNext );
		pPosition->pNext = pNode->pNext;
		pNode->~Node();
		SIRRawStorage::deallocate( m_pAllocator, pNode, sizeof( Node ), alignof( Node ) );
		return iterator( pPosition->pNext );
	}
	iterator erase_after( const_iterator first, const_iterator last ) noexcept
	{
		while ( first.m_pLink->pNext != last.m_pLink ) { erase_after( first ); }
		return iterator( const_cast<Link*>( last.m_pLink ) );
	}
	bool pop_front( void ) noexcept
	{
		if ( empty() ) { return false; }
		erase_after( before_begin() );
		return true;
	}
	void clear( void ) noexcept { erase_after( before_begin(), end() ); }
	void swap( SIRForwardList& rOther ) noexcept
	{
		std::swap( m_root.pNext, rOther.m_root.pNext );
		std::swap( m_pAllocator, rOther.m_pAllocator );
	}
	bool splice_after( const_iterator position, SIRForwardList& rSource ) noexcept
	{
		if ( this == &rSource ) { return true; }
		return splice_after( position, rSource, rSource.before_begin(), rSource.end() );
	}
	bool splice_after( const_iterator position, SIRForwardList& rSource, const_iterator before ) noexcept
	{
		if ( before == rSource.end() || before.m_pLink->pNext == nullptr ) { return false; }
		const_iterator last( before.m_pLink->pNext->pNext );
		return splice_after( position, rSource, before, last );
	}
	bool splice_after( const_iterator position, SIRForwardList& rSource, const_iterator before, const_iterator last ) noexcept
	{
		if ( m_pAllocator != rSource.m_pAllocator || position == end() || before == rSource.end() ) { return false; }
		if ( before == position || before.m_pLink->pNext == last.m_pLink ) { return true; }
		Link *pBefore = const_cast<Link*>( before.m_pLink );
		Link *pPosition = const_cast<Link*>( position.m_pLink );
		Link *pFirst = pBefore->pNext;
		Link *pTail = pFirst;
		for ( ; pTail->pNext != last.m_pLink; pTail = pTail->pNext ) {
			if ( pTail == pPosition ) { return this == &rSource; }
		}
		if ( pTail == pPosition ) { return this == &rSource; }
		pBefore->pNext = pTail->pNext;
		pTail->pNext = pPosition->pNext;
		pPosition->pNext = pFirst;
		return true;
	}
	template <typename I> bool insert_range_after( const_iterator position, I first, I last ) noexcept
	{
		SIRForwardList staged( m_pAllocator );
		iterator tail = staged.before_begin();
		for ( ; first != last; ++first ) {
			if ( !staged.try_emplace_after( tail, &tail, *first ) ) { return false; }
		}
		return splice_after( position, staged );
	}
	template <typename I, typename std::enable_if<!std::is_integral<I>::value, int>::type = 0> bool assign( I first, I last ) noexcept
	{
		SIRForwardList staged( m_pAllocator );
		if ( !staged.insert_range_after( staged.before_begin(), first, last ) ) { return false; }
		swap( staged );
		return true;
	}
	bool try_copy_from( const SIRForwardList& rOther ) noexcept { return assign( rOther.begin(), rOther.end() ); }
	bool assign( uint32_t nCount, const T& rValue ) noexcept
	{
		SIRForwardList staged( m_pAllocator );
		for ( uint32_t iItem = 0; iItem < nCount; ++iItem ) {
			if ( !staged.push_front( rValue ) ) { return false; }
		}
		swap( staged );
		return true;
	}
	bool insert_after( const_iterator position, uint32_t nCount, const T& rValue ) noexcept
	{
		SIRForwardList staged( m_pAllocator );
		for ( uint32_t iItem = 0; iItem < nCount; ++iItem ) {
			if ( !staged.push_front( rValue ) ) { return false; }
		}
		return splice_after( position, staged );
	}
	bool insert_after( const_iterator position, std::initializer_list<T> values ) noexcept { return insert_range_after( position, values.begin(), values.end() ); }
	bool assign( std::initializer_list<T> values ) noexcept { return assign( values.begin(), values.end() ); }
	bool resize( uint32_t nCount, const T& rValue ) noexcept
	{
		iterator previous = before_begin();
		iterator current = begin();
		uint32_t nExisting = 0;
		for ( ; current != end() && nExisting < nCount; ++current, ++nExisting ) { ++previous; }
		if ( nExisting == nCount ) { erase_after( previous, end() ); return true; }
		return insert_after( previous, nCount - nExisting, rValue );
	}
	bool resize( uint32_t nCount ) noexcept
	{
		iterator previous = before_begin();
		iterator current = begin();
		uint32_t nExisting = 0;
		for ( ; current != end() && nExisting < nCount; ++current, ++nExisting ) { ++previous; }
		if ( nExisting == nCount ) { erase_after( previous, end() ); return true; }
		SIRForwardList staged( m_pAllocator );
		for ( ; nExisting < nCount; ++nExisting ) {
			if ( !staged.emplace_front() ) { return false; }
		}
		return splice_after( previous, staged );
	}
	template <typename P> uint32_t remove_if( P predicate )
	{
		uint32_t nRemoved = 0;
		iterator previous = before_begin();
		iterator current = begin();
		while ( current != end() ) {
			if ( predicate( *current ) ) { current = erase_after( previous ); ++nRemoved; }
			else { previous = current; ++current; }
		}
		return nRemoved;
	}
	uint32_t remove( const T& rValue )
	{
		uint32_t nRemoved = 0;
		SIRForwardList removed( m_pAllocator );
		iterator previous = before_begin();
		iterator current = begin();
		while ( current != end() ) {
			if ( *current == rValue ) {
				removed.splice_after( removed.before_begin(), *this, previous );
				current = previous;
				++current;
				++nRemoved;
			} else { previous = current; ++current; }
		}
		return nRemoved;
	}
	template <typename P = std::equal_to<T>> uint32_t unique( P predicate = P{} )
	{
		if ( empty() ) { return 0; }
		uint32_t nRemoved = 0;
		iterator previous = begin();
		iterator current = previous;
		++current;
		while ( current != end() ) {
			if ( predicate( *previous, *current ) ) { current = erase_after( previous ); ++nRemoved; }
			else { previous = current; ++current; }
		}
		return nRemoved;
	}
	void reverse( void ) noexcept
	{
		Link *pPrevious = nullptr;
		Link *pCurrent = m_root.pNext;
		while ( pCurrent != nullptr ) {
			Link *pNext = pCurrent->pNext;
			pCurrent->pNext = pPrevious;
			pPrevious = pCurrent;
			pCurrent = pNext;
		}
		m_root.pNext = pPrevious;
	}
	template <typename C = std::less<T>> bool merge( SIRForwardList& rSource, C compare = C{} )
	{
		if ( this == &rSource ) { return true; }
		if ( m_pAllocator != rSource.m_pAllocator ) { return false; }
		iterator previous = before_begin();
		iterator current = begin();
		while ( !rSource.empty() && current != end() ) {
			if ( compare( rSource.front(), *current ) ) { splice_after( previous, rSource, rSource.before_begin() ); }
			else { ++current; }
			++previous;
		}
		return splice_after( previous, rSource );
	}
	template <typename C = std::less<T>> void sort( C compare = C{} )
	{
		if ( empty() || m_root.pNext->pNext == nullptr ) { return; }
		Link *pSlow = m_root.pNext;
		Link *pFast = pSlow->pNext;
		while ( pFast != nullptr && pFast->pNext != nullptr ) {
			pSlow = pSlow->pNext;
			pFast = pFast->pNext->pNext;
		}
		SIRForwardList right( m_pAllocator );
		right.m_root.pNext = pSlow->pNext;
		pSlow->pNext = nullptr;
		sort( compare );
		right.sort( compare );
		merge( right, compare );
	}
private:
	const SIRContainerAllocator *m_pAllocator;
	Link m_root;
};
#endif // __SIR_FORWARD_LIST_H__
