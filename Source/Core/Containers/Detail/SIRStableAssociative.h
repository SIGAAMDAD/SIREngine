// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIR_STABLE_ASSOCIATIVE_H__
#define __SIR_STABLE_ASSOCIATIVE_H__
#include <Core/Iterators/SIRIterators.h>
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Hashing/SIRTypedHash.h>
#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/Utilities/SIROptional.h>

// Stable-node associative storage. Ordered instances use an AVL tree and a
// circular in-order chain. Hashed instances use separately chained buckets and
// a global iteration chain; equivalent keys are adjacent in the global chain.
// All node and bucket allocations go through the caller's descriptor.
template <typename K, typename V, bool bMap, bool bMulti, bool bOrdered, typename Policy, typename Equal>
class SIRStableAssociative;

template <typename K, typename V, bool bMap, bool bOrdered>
class SIRAssociativeNodeStorage
{
public:
	using value_type = typename std::conditional<bMap, std::pair<const K, V>, K>::type;
	struct Link
	{
		Link *pNext = nullptr;
		Link *pPrevious = nullptr;
	};
	struct Node;
	struct OrderedLinks
	{
		Node *pLeft = nullptr;
		Node *pRight = nullptr;
		Node *pParent = nullptr;
		int32_t nHeight = 1;
	};
	struct Group
	{
		Node *pFirst = nullptr;
		Node *pLast = nullptr;
		uint32_t nCount = 0;
	};
	struct HashedLinks
	{
		Node *pBucketNext = nullptr;
		Node **ppBucketPrevious = nullptr;
		Group *pGroup = nullptr;
		size_t nHash = 0;
	};
	using IndexLinks = typename std::conditional<bOrdered, OrderedLinks, HashedLinks>::type;
	struct Node : Link, IndexLinks
	{
		template <typename... Args> explicit Node( Args&&... args ) noexcept : value( std::forward<Args>( args )... ) {}
		value_type value;
	};
	static const K& key( const value_type& rValue ) noexcept
	{
		if constexpr ( bMap ) { return rValue.first; }
		else { return rValue; }
	}
	static void destroy_node( const SIRContainerAllocator *pAllocator, Node *pNode ) noexcept
	{
		pNode->~Node();
		SIRRawStorage::deallocate( pAllocator, pNode, sizeof( Node ), alignof( Node ) );
	}
	// Key staging keeps the const key of an attached map node genuinely const.
	// Requesting mutable key access allows replacement on successful insertion.
	// Rekeying reconstructs the value at the same address; existing references
	// to the rekeyed object's subobjects must be reacquired after reinsertion.
	class node_type
	{
		template <typename, typename, bool, bool, bool, typename, typename> friend class SIRStableAssociative;
		node_type( const SIRContainerAllocator *pAllocator, Node *pNode ) noexcept : m_pAllocator( pAllocator ), m_pNode( pNode ) {}
	public:
		node_type( void ) noexcept = default;
		~node_type( void ) noexcept { reset(); }
		node_type( const node_type& ) = delete;
		node_type& operator=( const node_type& ) = delete;
		node_type( node_type&& rOther ) noexcept
			: m_pAllocator( rOther.m_pAllocator ), m_pNode( rOther.m_pNode ), m_stagedKey( std::move( rOther.m_stagedKey ) )
		{
			rOther.m_pNode = nullptr;
			rOther.m_stagedKey.reset();
		}
		node_type& operator=( node_type&& rOther ) noexcept
		{
			if ( this != &rOther ) {
				reset();
				m_pAllocator = rOther.m_pAllocator;
				m_pNode = rOther.m_pNode;
				if ( rOther.m_stagedKey ) {
					m_stagedKey.emplace( std::move( *rOther.m_stagedKey ) );
				}
				rOther.m_pNode = nullptr;
				rOther.m_stagedKey.reset();
			}
			return *this;
		}
		bool empty( void ) const noexcept { return m_pNode == nullptr; }
		explicit operator bool( void ) const noexcept { return !empty(); }
		const K& key( void ) const noexcept
		{
			return m_stagedKey ? *m_stagedKey : SIRAssociativeNodeStorage::key( m_pNode->value );
		}
		K& key( void ) noexcept
		{
			if constexpr ( bMap ) {
				if ( !m_stagedKey ) {
					m_stagedKey.emplace( m_pNode->value.first );
				}
				return *m_stagedKey;
			} else {
				return m_pNode->value;
			}
		}
		template <bool bEnabled = !bMap, typename std::enable_if<bEnabled, int>::type = 0>
		K& value( void ) noexcept { return m_pNode->value; }
		template <bool bEnabled = !bMap, typename std::enable_if<bEnabled, int>::type = 0>
		const K& value( void ) const noexcept { return m_pNode->value; }
		template <bool bEnabled = bMap, typename std::enable_if<bEnabled, int>::type = 0>
		V& mapped( void ) noexcept { return m_pNode->value.second; }
		template <bool bEnabled = bMap, typename std::enable_if<bEnabled, int>::type = 0>
		const V& mapped( void ) const noexcept { return m_pNode->value.second; }
		const SIRContainerAllocator *get_allocator( void ) const noexcept { return m_pAllocator; }
		void reset( void ) noexcept
		{
			if ( m_pNode != nullptr ) {
				destroy_node( m_pAllocator, m_pNode );
				m_pNode = nullptr;
			}
			m_stagedKey.reset();
		}
		void swap( node_type& rOther ) noexcept
		{
			if ( this != &rOther ) {
				node_type staged( std::move( rOther ) );
				rOther = std::move( *this );
				*this = std::move( staged );
			}
		}
	private:
		void commit_key( void ) noexcept
		{
			if constexpr ( bMap ) {
				if ( m_stagedKey ) {
					static_assert( std::is_nothrow_move_constructible<K>::value, "Rekeying requires nonthrowing key movement" );
					static_assert( std::is_nothrow_move_constructible<V>::value, "Rekeying requires nonthrowing mapped movement" );
					V mapped( std::move( m_pNode->value.second ) );
					value_type *pValue = &m_pNode->value;
					pValue->~value_type();
					new ( pValue ) value_type( std::piecewise_construct, std::forward_as_tuple( std::move( *m_stagedKey ) ), std::forward_as_tuple( std::move( mapped ) ) );
					m_stagedKey.reset();
				}
			}
		}
		const SIRContainerAllocator *m_pAllocator = nullptr;
		Node *m_pNode = nullptr;
		SIROptional<K> m_stagedKey;
	};
};

template <typename T, typename = void>
struct SIRHasTransparentComparator : std::false_type {};

template <typename T>
struct SIRHasTransparentComparator<T, std::void_t<typename T::is_transparent>> : std::true_type {};

template <typename K, typename V, bool bMap, bool bMulti, bool bOrdered, typename Policy, typename Equal = std::equal_to<K>>
class SIRStableAssociative
{
	using Storage = SIRAssociativeNodeStorage<K, V, bMap, bOrdered>;
	template <typename, typename, bool, bool, bool, typename, typename> friend class SIRStableAssociative;
public:
	using key_type = K;
	using mapped_type = V;
	using value_type = typename Storage::value_type;
	using size_type = uint32_t;
	using difference_type = ptrdiff_t;
	using reference = typename std::conditional<bMap, value_type&, const value_type&>::type;
	using const_reference = const value_type&;
	using pointer = typename std::conditional<bMap, value_type*, const value_type*>::type;
	using const_pointer = const value_type*;
	using node_type = typename Storage::node_type;
private:
	using Link = typename Storage::Link;
	using Node = typename Storage::Node;
	using OrderedLinks = typename Storage::OrderedLinks;
	using HashedLinks = typename Storage::HashedLinks;
	using Group = typename Storage::Group;
	static const K& key( const value_type& rValue ) noexcept { return Storage::key( rValue ); }
	static void destroy_node( const SIRContainerAllocator *pAllocator, Node *pNode ) noexcept { Storage::destroy_node( pAllocator, pNode ); }
	static void link_before( Link *pPosition, Link *pNode ) noexcept
	{
		pNode->pPrevious = pPosition->pPrevious;
		pNode->pNext = pPosition;
		pPosition->pPrevious->pNext = pNode;
		pPosition->pPrevious = pNode;
	}
	static void unlink( Link *pNode ) noexcept
	{
		pNode->pPrevious->pNext = pNode->pNext;
		pNode->pNext->pPrevious = pNode->pPrevious;
		pNode->pNext = nullptr;
		pNode->pPrevious = nullptr;
	}
public:
	template <bool bConst, bool bLocal = false>
	class Iterator
	{
		friend class SIRStableAssociative;
		template <bool, bool> friend class Iterator;
		using LinkType = typename std::conditional<bConst, const Link, Link>::type;
		using NodeType = typename std::conditional<bConst || !bMap, const Node, Node>::type;
		explicit Iterator( LinkType *pLink ) noexcept : m_pLink( pLink ) {}
	public:
		using value_type = typename SIRStableAssociative::value_type;
		using difference_type = ptrdiff_t;
		using iterator_category = typename std::conditional<bOrdered && !bLocal, std::bidirectional_iterator_tag, std::forward_iterator_tag>::type;
		using reference = typename std::conditional<bConst || !bMap, const value_type&, value_type&>::type;
		using pointer = typename std::conditional<bConst || !bMap, const value_type*, value_type*>::type;
		Iterator( void ) noexcept = default;
		template <bool bOther, typename std::enable_if<bConst && !bOther, int>::type = 0>
		Iterator( const Iterator<bOther, bLocal>& rOther ) noexcept : m_pLink( rOther.m_pLink ) {}
		reference operator*( void ) const noexcept { return static_cast<NodeType*>( m_pLink )->value; }
		pointer operator->( void ) const noexcept { return &operator*(); }
		Iterator& operator++( void ) noexcept
		{
			if constexpr ( bLocal ) { m_pLink = static_cast<NodeType*>( m_pLink )->pBucketNext; }
			else { m_pLink = m_pLink->pNext; }
			return *this;
		}
		Iterator operator++( int ) noexcept { Iterator previous( *this ); ++*this; return previous; }
		template <bool bEnabled = bOrdered, typename std::enable_if<bEnabled && !bLocal, int>::type = 0>
		Iterator& operator--( void ) noexcept { m_pLink = m_pLink->pPrevious; return *this; }
		template <bool bEnabled = bOrdered, typename std::enable_if<bEnabled && !bLocal, int>::type = 0>
		Iterator operator--( int ) noexcept { Iterator previous( *this ); --*this; return previous; }
		template <bool bOther> bool operator==( const Iterator<bOther, bLocal>& rOther ) const noexcept { return m_pLink == rOther.m_pLink; }
		template <bool bOther> bool operator!=( const Iterator<bOther, bLocal>& rOther ) const noexcept { return !( *this == rOther ); }
	private:
		LinkType *m_pLink = nullptr;
	};
	using iterator = Iterator<false>;
	using const_iterator = Iterator<true>;
	using local_iterator = Iterator<false, true>;
	using const_local_iterator = Iterator<true, true>;
	using reverse_iterator = SIRReverseIterator<iterator>;
	using const_reverse_iterator = SIRReverseIterator<const_iterator>;

	explicit SIRStableAssociative( const SIRContainerAllocator *pAllocator = getDefaultAllocator(), const Policy& rPolicy = Policy{}, const Equal& rEqual = Equal{} ) noexcept
		: m_pAllocator( pAllocator ), m_policy( rPolicy ), m_equal( rEqual )
	{
		static_assert( std::is_nothrow_copy_constructible<Policy>::value && std::is_nothrow_copy_constructible<Equal>::value, "Policies must not throw" );
		if constexpr ( !bOrdered ) {
			m_nGrowThreshold = 0;
		}
	}
	~SIRStableAssociative( void ) noexcept { clear(); release_buckets(); }
	SIRStableAssociative( const SIRStableAssociative& ) = delete;
	SIRStableAssociative& operator=( const SIRStableAssociative& ) = delete;
	SIRStableAssociative( SIRStableAssociative&& rOther ) noexcept : SIRStableAssociative( rOther.m_pAllocator, rOther.m_policy, rOther.m_equal ) { take( rOther ); }
	SIRStableAssociative& operator=( SIRStableAssociative&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			clear();
			release_buckets();
			m_pAllocator = rOther.m_pAllocator;
			m_policy = rOther.m_policy;
			m_equal = rOther.m_equal;
			take( rOther );
		}
		return *this;
	}
	iterator begin( void ) noexcept { return iterator( m_chain.pNext ); }
	iterator end( void ) noexcept { return iterator( &m_chain ); }
	const_iterator begin( void ) const noexcept { return const_iterator( m_chain.pNext ); }
	const_iterator end( void ) const noexcept { return const_iterator( &m_chain ); }
	const_iterator cbegin( void ) const noexcept { return begin(); }
	const_iterator cend( void ) const noexcept { return end(); }
	reverse_iterator rbegin( void ) noexcept { static_assert( bOrdered, "Ordered containers only" ); return reverse_iterator( end() ); }
	reverse_iterator rend( void ) noexcept { static_assert( bOrdered, "Ordered containers only" ); return reverse_iterator( begin() ); }
	const_reverse_iterator rbegin( void ) const noexcept { static_assert( bOrdered, "Ordered containers only" ); return const_reverse_iterator( end() ); }
	const_reverse_iterator rend( void ) const noexcept { static_assert( bOrdered, "Ordered containers only" ); return const_reverse_iterator( begin() ); }
	const_reverse_iterator crbegin( void ) const noexcept { return rbegin(); }
	const_reverse_iterator crend( void ) const noexcept { return rend(); }
	bool empty( void ) const noexcept { return m_nSize == 0; }
	uint32_t size( void ) const noexcept { return m_nSize; }
	uint32_t max_size( void ) const noexcept { return UINT32_MAX; }
	const SIRContainerAllocator *get_allocator( void ) const noexcept { return m_pAllocator; }
	Policy key_comp( void ) const noexcept { static_assert( bOrdered, "Ordered containers only" ); return m_policy; }
	Policy hash_function( void ) const noexcept { static_assert( !bOrdered, "Hashed containers only" ); return m_policy; }
	Equal key_eq( void ) const noexcept { static_assert( !bOrdered, "Hashed containers only" ); return m_equal; }

	class value_compare
	{
	public:
		explicit value_compare( const Policy& rPolicy ) noexcept : m_policy( rPolicy ) {}
		bool operator()( const value_type& rLeft, const value_type& rRight ) const noexcept
		{
			return m_policy( key( rLeft ), key( rRight ) );
		}
	private:
		Policy m_policy;
	};
	value_compare value_comp( void ) const noexcept
	{
		static_assert( bOrdered, "Ordered containers only" );
		return value_compare( m_policy );
	}

	bool operator==( const SIRStableAssociative& rOther ) const
	{
		if ( size() != rOther.size() ) {
			return false;
		}
		if constexpr ( bOrdered ) {
			return SIRAlgorithms::equal( begin(), end(), rOther.begin() );
		} else {
			const_iterator first = begin();
			while ( first != end() ) {
				const K& rKey = key( *first );
				const std::pair<const_iterator, const_iterator> ours = equal_range( rKey );
				const std::pair<const_iterator, const_iterator> theirs = rOther.equal_range( rKey );
				if ( !SIRAlgorithms::is_permutation( ours.first, ours.second, theirs.first, theirs.second ) ) {
					return false;
				}
				first = ours.second;
			}
			return true;
		}
	}
	bool operator!=( const SIRStableAssociative& rOther ) const { return !( *this == rOther ); }
	bool operator<( const SIRStableAssociative& rOther ) const
	{
		static_assert( bOrdered, "Ordered containers only" );
		return SIRAlgorithms::lexicographical_compare( begin(), end(), rOther.begin(), rOther.end() );
	}
	bool operator>( const SIRStableAssociative& rOther ) const { return rOther < *this; }
	bool operator<=( const SIRStableAssociative& rOther ) const { return !( rOther < *this ); }
	bool operator>=( const SIRStableAssociative& rOther ) const { return !( *this < rOther ); }

	iterator find( const K& rKey ) noexcept { return iterator( find_link( rKey ) ); }
	const_iterator find( const K& rKey ) const noexcept { return const_iterator( find_link( rKey ) ); }
	bool contains( const K& rKey ) const noexcept { return find( rKey ) != end(); }
	iterator lower_bound( const K& rKey ) noexcept { static_assert( bOrdered, "Ordered containers only" ); return iterator( ordered_bound( rKey, false ) ); }
	const_iterator lower_bound( const K& rKey ) const noexcept { static_assert( bOrdered, "Ordered containers only" ); return const_iterator( ordered_bound( rKey, false ) ); }
	iterator upper_bound( const K& rKey ) noexcept { static_assert( bOrdered, "Ordered containers only" ); return iterator( ordered_bound( rKey, true ) ); }
	const_iterator upper_bound( const K& rKey ) const noexcept { static_assert( bOrdered, "Ordered containers only" ); return const_iterator( ordered_bound( rKey, true ) ); }
	std::pair<iterator, iterator> equal_range( const K& rKey ) noexcept
	{
		const std::pair<const_iterator, const_iterator> result = static_cast<const SIRStableAssociative&>( *this ).equal_range( rKey );
		return { iterator( const_cast<Link*>( result.first.m_pLink ) ), iterator( const_cast<Link*>( result.second.m_pLink ) ) };
	}
	std::pair<const_iterator, const_iterator> equal_range( const K& rKey ) const noexcept
	{
		if constexpr ( bOrdered ) { return { lower_bound( rKey ), upper_bound( rKey ) }; }
		else {
			const_iterator first = find( rKey );
			if ( first == end() ) { return { first, first }; }
			if constexpr ( bMulti ) {
				const Node *pNode = static_cast<const Node*>( first.m_pLink );
				return { first, const_iterator( pNode->pGroup->pLast->pNext ) };
			} else {
				const_iterator last = first;
				++last;
				return { first, last };
			}
		}
	}
	uint32_t count( const K& rKey ) const noexcept
	{
		if constexpr ( !bMulti ) {
			return contains( rKey ) ? 1u : 0u;
		}
		if constexpr ( bMulti && !bOrdered ) {
			const Link *pLink = find_link( rKey );
			return pLink == &m_chain ? 0 : static_cast<const Node*>( pLink )->pGroup->nCount;
		} else {
			const std::pair<const_iterator, const_iterator> range = equal_range( rKey );
			uint32_t nCount = 0;
			for ( const_iterator it = range.first; it != range.second; ++it ) { ++nCount; }
			return nCount;
		}
	}
	// C++17 transparent ordered lookup does not construct a key or allocate.
	// Hashed heterogeneous lookup belongs to the later C++20 contract.
	template <typename Q, bool bEnabled = bOrdered && SIRHasTransparentComparator<Policy>::value, typename std::enable_if<bEnabled, int>::type = 0>
	iterator find( const Q& rKey ) noexcept { return iterator( find_link( rKey ) ); }
	template <typename Q, bool bEnabled = bOrdered && SIRHasTransparentComparator<Policy>::value, typename std::enable_if<bEnabled, int>::type = 0>
	const_iterator find( const Q& rKey ) const noexcept { return const_iterator( find_link( rKey ) ); }
	template <typename Q, bool bEnabled = bOrdered && SIRHasTransparentComparator<Policy>::value, typename std::enable_if<bEnabled, int>::type = 0>
	iterator lower_bound( const Q& rKey ) noexcept { return iterator( ordered_bound( rKey, false ) ); }
	template <typename Q, bool bEnabled = bOrdered && SIRHasTransparentComparator<Policy>::value, typename std::enable_if<bEnabled, int>::type = 0>
	const_iterator lower_bound( const Q& rKey ) const noexcept { return const_iterator( ordered_bound( rKey, false ) ); }
	template <typename Q, bool bEnabled = bOrdered && SIRHasTransparentComparator<Policy>::value, typename std::enable_if<bEnabled, int>::type = 0>
	iterator upper_bound( const Q& rKey ) noexcept { return iterator( ordered_bound( rKey, true ) ); }
	template <typename Q, bool bEnabled = bOrdered && SIRHasTransparentComparator<Policy>::value, typename std::enable_if<bEnabled, int>::type = 0>
	const_iterator upper_bound( const Q& rKey ) const noexcept { return const_iterator( ordered_bound( rKey, true ) ); }
	template <typename Q, bool bEnabled = bOrdered && SIRHasTransparentComparator<Policy>::value, typename std::enable_if<bEnabled, int>::type = 0>
	std::pair<iterator, iterator> equal_range( const Q& rKey ) noexcept { return { lower_bound( rKey ), upper_bound( rKey ) }; }
	template <typename Q, bool bEnabled = bOrdered && SIRHasTransparentComparator<Policy>::value, typename std::enable_if<bEnabled, int>::type = 0>
	std::pair<const_iterator, const_iterator> equal_range( const Q& rKey ) const noexcept { return { lower_bound( rKey ), upper_bound( rKey ) }; }
	template <typename Q, bool bEnabled = bOrdered && SIRHasTransparentComparator<Policy>::value, typename std::enable_if<bEnabled, int>::type = 0>
	uint32_t count( const Q& rKey ) const noexcept
	{
		const std::pair<const_iterator, const_iterator> range = equal_range( rKey );
		uint32_t nCount = 0;
		for ( const_iterator it = range.first; it != range.second; ++it ) {
			++nCount;
		}
		return nCount;
	}
	template <typename Q, bool bEnabled = bOrdered && SIRHasTransparentComparator<Policy>::value, typename std::enable_if<bEnabled, int>::type = 0>
	bool contains( const Q& rKey ) const noexcept { return find( rKey ) != end(); }

	template <bool bEnabled = bMap, typename std::enable_if<bEnabled, int>::type = 0>
	V *try_at( const K& rKey ) noexcept { iterator it = find( rKey ); return it == end() ? nullptr : &it->second; }
	template <bool bEnabled = bMap, typename std::enable_if<bEnabled, int>::type = 0>
	const V *try_at( const K& rKey ) const noexcept { const_iterator it = find( rKey ); return it == end() ? nullptr : &it->second; }

	bool try_insert( const value_type& rValue, iterator *pPosition = nullptr, bool *pInserted = nullptr ) noexcept
	{
		return insert_value( rValue, pPosition, pInserted );
	}
	bool try_insert( value_type&& rValue, iterator *pPosition = nullptr, bool *pInserted = nullptr ) noexcept
	{
		return insert_value( std::move( rValue ), pPosition, pInserted );
	}
	bool insert( const value_type& rValue ) noexcept { return try_insert( rValue ); }
	bool insert( value_type&& rValue ) noexcept { return try_insert( std::move( rValue ) ); }
	template <typename... Args> bool try_emplace_value( iterator *pPosition, bool *pInserted, Args&&... args ) noexcept
	{
		value_type staged( std::forward<Args>( args )... );
		return try_insert( std::move( staged ), pPosition, pInserted );
	}
	template <typename... Args> bool emplace( Args&&... args ) noexcept { return try_emplace_value( nullptr, nullptr, std::forward<Args>( args )... ); }
	template <typename... Args, bool bEnabled = bMap && !bMulti, typename std::enable_if<bEnabled, int>::type = 0>
	bool try_emplace( const K& rKey, iterator *pPosition, bool *pInserted, Args&&... args ) noexcept
	{
		static_assert( std::is_nothrow_copy_constructible<K>::value, "Key copy must not throw" );
		static_assert( std::is_nothrow_constructible<V, Args...>::value, "Mapped construction must not throw" );
		InsertLocation location;
		Link *pExisting = locate_insert( rKey, location );
		if ( pExisting != &m_chain ) {
			set_result( iterator( pExisting ), false, pPosition, pInserted );
			return true;
		}
		Node *pNode = construct_at_location( location, std::piecewise_construct, std::forward_as_tuple( rKey ), std::forward_as_tuple( std::forward<Args>( args )... ) );
		if ( pNode == nullptr ) {
			return false;
		}
		set_result( iterator( pNode ), true, pPosition, pInserted );
		return true;
	}
	template <typename... Args, bool bEnabled = bMap && !bMulti, typename std::enable_if<bEnabled, int>::type = 0>
	bool try_emplace( K&& rKey, iterator *pPosition, bool *pInserted, Args&&... args ) noexcept
	{
		static_assert( std::is_nothrow_move_constructible<K>::value, "Key movement must not throw" );
		static_assert( std::is_nothrow_constructible<V, Args...>::value, "Mapped construction must not throw" );
		InsertLocation location;
		Link *pExisting = locate_insert( rKey, location );
		if ( pExisting != &m_chain ) {
			set_result( iterator( pExisting ), false, pPosition, pInserted );
			return true;
		}
		Node *pNode = construct_at_location( location, std::piecewise_construct, std::forward_as_tuple( std::move( rKey ) ), std::forward_as_tuple( std::forward<Args>( args )... ) );
		if ( pNode == nullptr ) {
			return false;
		}
		set_result( iterator( pNode ), true, pPosition, pInserted );
		return true;
	}
	template <typename M, bool bEnabled = bMap && !bMulti, typename std::enable_if<bEnabled, int>::type = 0>
	bool insert_or_assign( const K& rKey, M&& rValue, iterator *pPosition = nullptr, bool *pInserted = nullptr ) noexcept
	{
		static_assert( std::is_nothrow_assignable<V&, M>::value, "Mapped assignment must not throw" );
		static_assert( std::is_nothrow_constructible<V, M&&>::value, "Mapped construction must not throw" );
		static_assert( std::is_nothrow_constructible<K, const K&>::value, "Key construction must not throw" );
		InsertLocation location;
		Link *pExisting = locate_insert( rKey, location );
		if ( pExisting != &m_chain ) {
			iterator existing( pExisting );
			existing->second = std::forward<M>( rValue );
			set_result( existing, false, pPosition, pInserted );
			return true;
		}
		Node *pNode = construct_at_location( location, std::piecewise_construct, std::forward_as_tuple( rKey ), std::forward_as_tuple( std::forward<M>( rValue ) ) );
		if ( pNode == nullptr ) {
			return false;
		}
		set_result( iterator( pNode ), true, pPosition, pInserted );
		return true;
	}
	template <typename M, bool bEnabled = bMap && !bMulti, typename std::enable_if<bEnabled, int>::type = 0>
	bool insert_or_assign( K&& rKey, M&& rValue, iterator *pPosition = nullptr, bool *pInserted = nullptr ) noexcept
	{
		static_assert( std::is_nothrow_assignable<V&, M>::value, "Mapped assignment must not throw" );
		static_assert( std::is_nothrow_constructible<V, M&&>::value, "Mapped construction must not throw" );
		static_assert( std::is_nothrow_constructible<K, K&&>::value, "Key construction must not throw" );
		InsertLocation location;
		Link *pExisting = locate_insert( rKey, location );
		if ( pExisting != &m_chain ) {
			iterator existing( pExisting );
			existing->second = std::forward<M>( rValue );
			set_result( existing, false, pPosition, pInserted );
			return true;
		}
		Node *pNode = construct_at_location( location, std::piecewise_construct, std::forward_as_tuple( std::move( rKey ) ), std::forward_as_tuple( std::forward<M>( rValue ) ) );
		if ( pNode == nullptr ) {
			return false;
		}
		set_result( iterator( pNode ), true, pPosition, pInserted );
		return true;
	}
	template <bool bEnabled = bMap && !bMulti, typename std::enable_if<bEnabled, int>::type = 0>
	V *try_get_or_insert( const K& rKey ) noexcept
	{
		iterator position;
		return try_emplace( rKey, &position, nullptr ) ? &position->second : nullptr;
	}
	template <bool bEnabled = bMap && !bMulti, typename std::enable_if<bEnabled, int>::type = 0>
	V *try_get_or_insert( K&& rKey ) noexcept
	{
		iterator position;
		return try_emplace( std::move( rKey ), &position, nullptr ) ? &position->second : nullptr;
	}
	template <typename I> bool try_insert_range_streaming( I first, I last ) noexcept
	{
		// Explicit streaming insertion: completed insertions survive later OOM.
		for ( ; first != last; ++first ) { if ( !try_insert( *first ) ) { return false; } }
		return true;
	}
	bool try_insert( const_iterator, const value_type& rValue, iterator *pResult = nullptr ) noexcept
	{
		return try_insert( rValue, pResult );
	}
	bool try_insert( const_iterator, value_type&& rValue, iterator *pResult = nullptr ) noexcept
	{
		return try_insert( std::move( rValue ), pResult );
	}
	template <typename... Args>
	bool try_emplace_hint( const_iterator, iterator *pResult, Args&&... args ) noexcept
	{
		return try_emplace_value( pResult, nullptr, std::forward<Args>( args )... );
	}
	bool insert( std::initializer_list<value_type> values ) noexcept
	{
		return try_insert_range_streaming( values.begin(), values.end() );
	}
	template <typename Input>
	bool try_assign_range( Input first, Input last ) noexcept
	{
		SIRStableAssociative staged( m_pAllocator, m_policy, m_equal );
		if constexpr ( !bOrdered ) {
			staged.m_fMaxLoad = m_fMaxLoad;
		}
		if ( !staged.try_insert_range_streaming( first, last ) ) {
			return false;
		}
		*this = std::move( staged );
		return true;
	}

	bool try_copy_from( const SIRStableAssociative& rOther ) noexcept
	{
		SIRStableAssociative staged( m_pAllocator, rOther.m_policy, rOther.m_equal );
		if constexpr ( !bOrdered ) { staged.m_fMaxLoad = rOther.m_fMaxLoad; }
		if ( !staged.try_insert_range_streaming( rOther.begin(), rOther.end() ) ) { return false; }
		*this = std::move( staged );
		return true;
	}
	bool try_insert( node_type& rNode, iterator *pPosition = nullptr, bool *pInserted = nullptr ) noexcept
	{
		if ( rNode.empty() || m_pAllocator != rNode.m_pAllocator ) { return false; }
		InsertLocation location;
		Link *pExisting = locate_insert( static_cast<const node_type&>( rNode ).key(), location );
		if ( pExisting != &m_chain ) {
			set_result( iterator( pExisting ), false, pPosition, pInserted );
			return true;
		}
		if ( !prepare_group( location ) ) { return false; }
		if ( !prepare_insert() ) {
			discard_empty_group( location );
			return false;
		}
		rNode.commit_key();
		Node *pNode = rNode.m_pNode;
		rNode.m_pNode = nullptr;
		attach( pNode, location );
		set_result( iterator( pNode ), true, pPosition, pInserted );
		return true;
	}
	bool try_insert( node_type&& rNode, iterator *pPosition = nullptr, bool *pInserted = nullptr ) noexcept
	{
		return try_insert( rNode, pPosition, pInserted );
	}
	bool try_insert( const_iterator, node_type&& rNode, iterator *pResult = nullptr ) noexcept
	{
		return try_insert( rNode, pResult );
	}
	bool try_insert( const_iterator, node_type& rNode, iterator *pResult = nullptr ) noexcept
	{
		return try_insert( rNode, pResult );
	}

	node_type extract( const_iterator position ) noexcept
	{
		if ( position == end() ) { return {}; }
		Node *pNode = static_cast<Node*>( const_cast<Link*>( position.m_pLink ) );
		detach( pNode );
		return node_type( m_pAllocator, pNode );
	}
	node_type extract( const K& rKey ) noexcept { return extract( find( rKey ) ); }
	iterator erase( const_iterator position ) noexcept
	{
		if ( position == end() ) { return end(); }
		iterator next( const_cast<Link*>( position.m_pLink->pNext ) );
		node_type removed = extract( position );
		return next;
	}
	iterator erase( const_iterator first, const_iterator last ) noexcept
	{
		while ( first != last ) { first = erase( first ); }
		return iterator( const_cast<Link*>( last.m_pLink ) );
	}
	uint32_t erase( const K& rKey ) noexcept
	{
		if constexpr ( !bMulti ) {
			iterator position = find( rKey );
			if ( position == end() ) {
				return 0;
			}
			erase( position );
			return 1;
		}
		const std::pair<iterator, iterator> range = equal_range( rKey );
		iterator it = range.first;
		uint32_t nCount = 0;
		while ( it != range.second ) { it = erase( it ); ++nCount; }
		return nCount;
	}
	template <bool bSourceMulti, typename SourcePolicy, typename SourceEqual>
	bool merge( SIRStableAssociative<K, V, bMap, bSourceMulti, bOrdered, SourcePolicy, SourceEqual>& rSource ) noexcept
	{
		if ( static_cast<const void*>( this ) == static_cast<const void*>( &rSource ) ) {
			return true;
		}
		if ( m_pAllocator != rSource.m_pAllocator ) {
			return false;
		}
		if ( rSource.size() > UINT32_MAX - size() ) {
			return false;
		}
		if constexpr ( !bOrdered ) {
			if ( !reserve( size() + rSource.size() ) ) {
				return false;
			}
		}
		Link *pCurrent = rSource.m_chain.pNext;
		while ( pCurrent != &rSource.m_chain ) {
			Node *pNode = static_cast<Node*>( pCurrent );
			pCurrent = pCurrent->pNext;
			InsertLocation location;
			if ( locate_insert( key( pNode->value ), location ) != &m_chain ) {
				continue;
			}
			if ( !prepare_group( location ) ) { return false; }
			rSource.detach( pNode );
			attach( pNode, location );
		}
		return true;
	}

	void clear( void ) noexcept
	{
		Link *pLink = m_chain.pNext;
		while ( pLink != &m_chain ) {
			Link *pNext = pLink->pNext;
			Node *pNode = static_cast<Node*>( pLink );
			if constexpr ( bMulti && !bOrdered ) {
				if ( --pNode->pGroup->nCount == 0 ) { release_group( pNode->pGroup ); }
			}
			destroy_node( m_pAllocator, pNode );
			pLink = pNext;
		}
		m_chain = { &m_chain, &m_chain };
		m_nSize = 0;
		if constexpr ( bOrdered ) {
			m_pRoot = nullptr;
		} else if ( m_nBuckets != 0 ) {
			memset( m_ppBuckets, 0, sizeof( Node* ) * m_nBuckets );
		}
	}
	void swap( SIRStableAssociative& rOther ) noexcept
	{
		if ( this == &rOther ) { return; }
		SIRStableAssociative staged( std::move( rOther ) );
		rOther = std::move( *this );
		*this = std::move( staged );
	}

	uint32_t bucket_count( void ) const noexcept { static_assert( !bOrdered, "Hashed containers only" ); return m_nBuckets; }
	uint32_t max_bucket_count( void ) const noexcept { static_assert( !bOrdered, "Hashed containers only" ); return static_cast<uint32_t>( SIZE_MAX / sizeof( Node* ) < UINT32_MAX ? SIZE_MAX / sizeof( Node* ) : UINT32_MAX ); }
	uint32_t bucket( const K& rKey ) const noexcept { static_assert( !bOrdered, "Hashed containers only" ); return m_nBuckets == 0 ? 0 : bucket_index( m_policy( rKey ), m_nBuckets ); }
	uint32_t bucket_size( uint32_t iBucket ) const noexcept
	{
		static_assert( !bOrdered, "Hashed containers only" );
		uint32_t nCount = 0;
		for ( const_local_iterator it = begin( iBucket ); it != end( iBucket ); ++it ) { ++nCount; }
		return nCount;
	}
	local_iterator begin( uint32_t iBucket ) noexcept { static_assert( !bOrdered, "Hashed containers only" ); return local_iterator( iBucket < m_nBuckets ? m_ppBuckets[iBucket] : nullptr ); }
	local_iterator end( uint32_t ) noexcept { return local_iterator(); }
	const_local_iterator begin( uint32_t iBucket ) const noexcept { static_assert( !bOrdered, "Hashed containers only" ); return const_local_iterator( iBucket < m_nBuckets ? m_ppBuckets[iBucket] : nullptr ); }
	const_local_iterator end( uint32_t ) const noexcept { return const_local_iterator(); }
	const_local_iterator cbegin( uint32_t iBucket ) const noexcept { return begin( iBucket ); }
	const_local_iterator cend( uint32_t iBucket ) const noexcept { return end( iBucket ); }
	float load_factor( void ) const noexcept { static_assert( !bOrdered, "Hashed containers only" ); return m_nBuckets == 0 ? 0.0f : static_cast<float>( m_nSize ) / m_nBuckets; }
	float max_load_factor( void ) const noexcept { static_assert( !bOrdered, "Hashed containers only" ); return m_fMaxLoad; }
	bool max_load_factor( float fLoad ) noexcept
	{
		static_assert( !bOrdered, "Hashed containers only" );
		if ( !std::isfinite( fLoad ) || fLoad <= 0.0f ) { return false; }
		const float fPrevious = m_fMaxLoad;
		m_fMaxLoad = fLoad;
		if ( !reserve( size() ) ) {
			m_fMaxLoad = fPrevious;
			return false;
		}
		update_grow_threshold();
		return true;
	}
	bool reserve( uint32_t nElements ) noexcept
	{
		static_assert( !bOrdered, "Hashed containers only" );
		const double fRequired = std::ceil( static_cast<double>( nElements ) / m_fMaxLoad );
		if ( fRequired > max_bucket_count() ) { return false; }
		const uint32_t nRequired = static_cast<uint32_t>( fRequired );
		return nRequired <= m_nBuckets || rehash( nRequired );
	}
	bool rehash( uint32_t nBuckets ) noexcept
	{
		static_assert( !bOrdered, "Hashed containers only" );
		const double fRequired = std::ceil( static_cast<double>( m_nSize ) / m_fMaxLoad );
		if ( fRequired > max_bucket_count() || nBuckets > max_bucket_count() ) { return false; }
		const uint32_t nRequired = static_cast<uint32_t>( fRequired );
		if ( nBuckets < nRequired ) { nBuckets = nRequired; }
		if ( nBuckets == m_nBuckets ) { return true; }
		void *pMemory = nullptr;
		if ( !SIRRawStorage::tryAllocate( m_pAllocator, sizeof( Node* ) * nBuckets, alignof( Node* ), &pMemory ) ) { return false; }
		Node **ppBuckets = static_cast<Node**>( pMemory );
		for ( uint32_t iBucket = 0; iBucket < nBuckets; ++iBucket ) { new ( ppBuckets + iBucket ) Node*( nullptr ); }
		for ( Link *pLink = bMulti ? m_chain.pPrevious : m_chain.pNext; pLink != &m_chain; pLink = bMulti ? pLink->pPrevious : pLink->pNext ) {
			Node *pNode = static_cast<Node*>( pLink );
			const uint32_t iBucket = bucket_index( pNode->nHash, nBuckets );
			pNode->pBucketNext = ppBuckets[iBucket];
			pNode->ppBucketPrevious = &ppBuckets[iBucket];
			if ( pNode->pBucketNext != nullptr ) { pNode->pBucketNext->ppBucketPrevious = &pNode->pBucketNext; }
			ppBuckets[iBucket] = pNode;
		}
		release_buckets();
		m_ppBuckets = ppBuckets;
		m_nBuckets = nBuckets;
		update_grow_threshold();
		return true;
	}
private:
	struct InsertLocation
	{
		Node **ppSlot = nullptr;
		Node *pParent = nullptr;
		Link *pNext = nullptr;
		size_t nHash = 0;
		Group *pGroup = nullptr;
	};
	Link *locate_insert( const K& rKey, InsertLocation& rLocation ) noexcept
	{
		if constexpr ( bOrdered ) {
			rLocation.ppSlot = &m_pRoot;
			rLocation.pNext = &m_chain;
			while ( *rLocation.ppSlot != nullptr ) {
				Node *pNode = *rLocation.ppSlot;
				rLocation.pParent = pNode;
				const K& rNodeKey = key( pNode->value );
				const bool bLeft = bMulti ? m_policy( rKey, rNodeKey ) : !m_policy( rNodeKey, rKey );
				if ( bLeft ) {
					rLocation.ppSlot = &pNode->pLeft;
					rLocation.pNext = pNode;
				} else {
					rLocation.ppSlot = &pNode->pRight;
				}
			}
			if constexpr ( !bMulti ) {
				if ( rLocation.pNext != &m_chain && !m_policy( rKey, key( static_cast<Node*>( rLocation.pNext )->value ) ) ) {
					return rLocation.pNext;
				}
			}
		} else {
			rLocation.nHash = m_policy( rKey );
			Link *pExisting = find_hashed( rKey, rLocation.nHash );
			if constexpr ( !bMulti ) {
				return pExisting;
			} else if ( pExisting != &m_chain ) {
				rLocation.pGroup = static_cast<Node*>( pExisting )->pGroup;
			}
		}
		return &m_chain;
	}
	static uint32_t bucket_index( size_t nHash, uint32_t nBuckets ) noexcept
	{
		const uint32_t nMask = nBuckets - 1;
		return ( nBuckets & nMask ) == 0 ? static_cast<uint32_t>( nHash ) & nMask : static_cast<uint32_t>( nHash % nBuckets );
	}
	template <typename Q>
	Link *find_hashed( const Q& rKey, size_t nHash ) const noexcept
	{
		if ( m_nBuckets != 0 ) {
			Node *pNode = m_ppBuckets[bucket_index( nHash, m_nBuckets )];
			while ( pNode != nullptr ) {
				if ( pNode->nHash == nHash && m_equal( key( pNode->value ), rKey ) ) {
					return pNode;
				}
				if constexpr ( bMulti ) { pNode = pNode->pGroup->pLast->pBucketNext; }
				else { pNode = pNode->pBucketNext; }
			}
		}
		return const_cast<Link*>( &m_chain );
	}
	void release_group( Group *pGroup ) noexcept
	{
		pGroup->~Group();
		SIRRawStorage::deallocate( m_pAllocator, pGroup, sizeof( Group ), alignof( Group ) );
	}
	bool prepare_group( InsertLocation& rLocation ) noexcept
	{
		if constexpr ( bMulti && !bOrdered ) {
			if ( rLocation.pGroup == nullptr ) {
				void *pMemory = nullptr;
				if ( !SIRRawStorage::tryAllocate( m_pAllocator, sizeof( Group ), alignof( Group ), &pMemory ) ) { return false; }
				rLocation.pGroup = new ( pMemory ) Group{};
			}
		}
		return true;
	}
	void discard_empty_group( InsertLocation& rLocation ) noexcept
	{
		if constexpr ( bMulti && !bOrdered ) {
			if ( rLocation.pGroup != nullptr && rLocation.pGroup->nCount == 0 ) {
				release_group( rLocation.pGroup );
				rLocation.pGroup = nullptr;
			}
		}
	}
	template <typename... Args>
	Node *construct_at_location( InsertLocation& rLocation, Args&&... args ) noexcept
	{
		void *pMemory = nullptr;
		if ( !SIRRawStorage::tryAllocate( m_pAllocator, sizeof( Node ), alignof( Node ), &pMemory ) ) {
			return nullptr;
		}
		if ( !prepare_group( rLocation ) || !prepare_insert() ) {
			discard_empty_group( rLocation );
			SIRRawStorage::deallocate( m_pAllocator, pMemory, sizeof( Node ), alignof( Node ) );
			return nullptr;
		}
		Node *pNode = new ( pMemory ) Node( std::forward<Args>( args )... );
		attach( pNode, rLocation );
		return pNode;
	}
	static void set_result( iterator position, bool bInserted, iterator *pPosition, bool *pInserted ) noexcept
	{
		if ( pPosition != nullptr ) { *pPosition = position; }
		if ( pInserted != nullptr ) { *pInserted = bInserted; }
	}
	template <typename T> bool insert_value( T&& rValue, iterator *pPosition, bool *pInserted ) noexcept
	{
		if constexpr ( bMap ) {
			static_assert( std::is_nothrow_copy_constructible<K>::value, "Key construction must not throw" );
			static_assert( std::is_nothrow_constructible<V, decltype( ( std::forward<T>( rValue ).second ) )>::value, "Mapped construction must not throw" );
		} else {
			static_assert( std::is_nothrow_constructible<K, T&&>::value, "Key construction must not throw" );
		}
		InsertLocation location;
		Link *pExisting = locate_insert( key( rValue ), location );
		if ( pExisting != &m_chain ) {
			set_result( iterator( pExisting ), false, pPosition, pInserted );
			return true;
		}
		Node *pNode = construct_at_location( location, std::forward<T>( rValue ) );
		if ( pNode == nullptr ) {
			return false;
		}
		set_result( iterator( pNode ), true, pPosition, pInserted );
		return true;
	}
	void update_grow_threshold( void ) noexcept
	{
		const double fCapacity = static_cast<double>( m_nBuckets ) * m_fMaxLoad;
		uint32_t nThreshold = fCapacity >= UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>( fCapacity );
		// Retain the previous ceil(size / max_load_factor) rounding contract.
		if ( nThreshold != 0 && std::ceil( static_cast<double>( nThreshold ) / m_fMaxLoad ) > m_nBuckets ) {
			--nThreshold;
		} else if ( nThreshold != UINT32_MAX && std::ceil( static_cast<double>( nThreshold + 1 ) / m_fMaxLoad ) <= m_nBuckets ) {
			++nThreshold;
		}
		m_nGrowThreshold = nThreshold;
	}
	bool prepare_insert( void ) noexcept
	{
		if ( m_nSize == UINT32_MAX ) { return false; }
		if constexpr ( !bOrdered ) {
			if ( m_nSize < m_nGrowThreshold ) {
				return true;
			}
			const double fRequired = std::ceil( static_cast<double>( m_nSize + 1 ) / m_fMaxLoad );
			if ( fRequired > max_bucket_count() ) { return false; }
			if ( fRequired > m_nBuckets ) {
				const uint64_t nGrowth = m_nBuckets < 8 ? 8 : static_cast<uint64_t>( m_nBuckets ) * 2;
				const uint32_t nCapacity = nGrowth > max_bucket_count() ? max_bucket_count() : static_cast<uint32_t>( nGrowth );
				const uint32_t nRequired = static_cast<uint32_t>( fRequired );
				return rehash( nCapacity < nRequired ? nRequired : nCapacity );
			}
		}
		return true;
	}
	template <typename Q>
	Link *find_link( const Q& rKey ) const noexcept
	{
		if constexpr ( bOrdered ) {
			Link *pLink = ordered_bound( rKey, false );
			if ( pLink != &m_chain && !m_policy( rKey, key( static_cast<Node*>( pLink )->value ) ) ) { return pLink; }
		} else {
			if ( m_nBuckets != 0 ) {
				return find_hashed( rKey, m_policy( rKey ) );
			}
		}
		return const_cast<Link*>( &m_chain );
	}
	template <typename Q>
	Link *ordered_bound( const Q& rKey, bool bUpper ) const noexcept
	{
		Node *pNode = m_pRoot;
		Link *pResult = const_cast<Link*>( &m_chain );
		while ( pNode != nullptr ) {
			const K& rNodeKey = key( pNode->value );
			const bool bLeft = bUpper ? m_policy( rKey, rNodeKey ) : !m_policy( rNodeKey, rKey );
			if ( bLeft ) { pResult = pNode; pNode = pNode->pLeft; }
			else { pNode = pNode->pRight; }
		}
		return pResult;
	}
	void attach( Node *pNode, const InsertLocation& rLocation ) noexcept
	{
		if constexpr ( bOrdered ) {
			static_cast<OrderedLinks&>( *pNode ) = {};
			*rLocation.ppSlot = pNode;
			pNode->pParent = rLocation.pParent;
			link_before( rLocation.pNext, pNode );
			rebalance( rLocation.pParent );
		} else {
			pNode->nHash = rLocation.nHash;
			const uint32_t iBucket = bucket_index( pNode->nHash, m_nBuckets );
			Node **ppSlot = &m_ppBuckets[iBucket];
			Link *pNext = &m_chain;
			if constexpr ( bMulti ) {
				Group *pGroup = rLocation.pGroup;
				if ( pGroup->nCount != 0 ) {
					ppSlot = &pGroup->pLast->pBucketNext;
					pNext = pGroup->pLast->pNext;
				} else {
					pGroup->pFirst = pNode;
				}
				pGroup->pLast = pNode;
				++pGroup->nCount;
				pNode->pGroup = pGroup;
			}
			pNode->pBucketNext = *ppSlot;
			pNode->ppBucketPrevious = ppSlot;
			if ( pNode->pBucketNext != nullptr ) { pNode->pBucketNext->ppBucketPrevious = &pNode->pBucketNext; }
			*ppSlot = pNode;
			link_before( pNext, pNode );
		}
		++m_nSize;
	}

	void detach( Node *pNode ) noexcept
	{
		if constexpr ( bMulti && !bOrdered ) {
			Group *pGroup = pNode->pGroup;
			if ( --pGroup->nCount == 0 ) { release_group( pGroup ); }
			else {
				if ( pGroup->pFirst == pNode ) { pGroup->pFirst = static_cast<Node*>( pNode->pNext ); }
				if ( pGroup->pLast == pNode ) { pGroup->pLast = static_cast<Node*>( pNode->pPrevious ); }
			}
			pNode->pGroup = nullptr;
		}
		unlink( pNode );
		if constexpr ( bOrdered ) {
			// Transplant the successor rather than moving const-key values.
			Node *pRepair = pNode->pParent;
			if ( pNode->pLeft == nullptr || pNode->pRight == nullptr ) {
				replace_child( pNode, pNode->pLeft != nullptr ? pNode->pLeft : pNode->pRight );
			} else {
				Node *pSuccessor = pNode->pRight;
				while ( pSuccessor->pLeft != nullptr ) { pSuccessor = pSuccessor->pLeft; }
				if ( pSuccessor->pParent != pNode ) {
					pRepair = pSuccessor->pParent;
					replace_child( pSuccessor, pSuccessor->pRight );
					pSuccessor->pRight = pNode->pRight;
					pSuccessor->pRight->pParent = pSuccessor;
				} else { pRepair = pSuccessor; }
				replace_child( pNode, pSuccessor );
				pSuccessor->pLeft = pNode->pLeft;
				pSuccessor->pLeft->pParent = pSuccessor;
				pSuccessor->nHeight = pNode->nHeight;
			}
			static_cast<OrderedLinks&>( *pNode ) = {};
			rebalance( pRepair );
		} else {
			*pNode->ppBucketPrevious = pNode->pBucketNext;
			if ( pNode->pBucketNext != nullptr ) { pNode->pBucketNext->ppBucketPrevious = pNode->ppBucketPrevious; }
			pNode->ppBucketPrevious = nullptr;
			pNode->pBucketNext = nullptr;
		}
		--m_nSize;
	}
	static int32_t height( const Node *pNode ) noexcept { return pNode == nullptr ? 0 : pNode->nHeight; }
	static void update_height( Node *pNode ) noexcept
	{
		const int32_t nLeft = height( pNode->pLeft );
		const int32_t nRight = height( pNode->pRight );
		pNode->nHeight = 1 + ( nLeft > nRight ? nLeft : nRight );
	}
	static int32_t balance( const Node *pNode ) noexcept { return height( pNode->pLeft ) - height( pNode->pRight ); }
	void replace_child( Node *pNode, Node *pReplacement ) noexcept
	{
		Node *pParent = pNode->pParent;
		if ( pParent == nullptr ) { m_pRoot = pReplacement; }
		else if ( pParent->pLeft == pNode ) { pParent->pLeft = pReplacement; }
		else { pParent->pRight = pReplacement; }
		if ( pReplacement != nullptr ) { pReplacement->pParent = pParent; }
	}
	Node *rotate_left( Node *pNode ) noexcept
	{
		Node *pRight = pNode->pRight;
		pNode->pRight = pRight->pLeft;
		if ( pNode->pRight != nullptr ) { pNode->pRight->pParent = pNode; }
		replace_child( pNode, pRight );
		pRight->pLeft = pNode;
		pNode->pParent = pRight;
		update_height( pNode );
		update_height( pRight );
		return pRight;
	}
	Node *rotate_right( Node *pNode ) noexcept
	{
		Node *pLeft = pNode->pLeft;
		pNode->pLeft = pLeft->pRight;
		if ( pNode->pLeft != nullptr ) { pNode->pLeft->pParent = pNode; }
		replace_child( pNode, pLeft );
		pLeft->pRight = pNode;
		pNode->pParent = pLeft;
		update_height( pNode );
		update_height( pLeft );
		return pLeft;
	}
	void rebalance( Node *pNode ) noexcept
	{
		while ( pNode != nullptr ) {
			const int32_t nPreviousHeight = pNode->nHeight;
			const int32_t nLeft = height( pNode->pLeft );
			const int32_t nRight = height( pNode->pRight );
			pNode->nHeight = 1 + ( nLeft > nRight ? nLeft : nRight );
			const int32_t nBalance = nLeft - nRight;
			if ( nBalance > 1 ) {
				if ( balance( pNode->pLeft ) < 0 ) { rotate_left( pNode->pLeft ); }
				pNode = rotate_right( pNode );
			} else if ( nBalance < -1 ) {
				if ( balance( pNode->pRight ) > 0 ) { rotate_right( pNode->pRight ); }
				pNode = rotate_left( pNode );
			}
			if ( pNode->nHeight == nPreviousHeight ) {
				break;
			}
			pNode = pNode->pParent;
		}
	}
	void release_buckets( void ) noexcept
	{
		if constexpr ( !bOrdered ) {
			SIRRawStorage::deallocate( m_pAllocator, m_ppBuckets, sizeof( Node* ) * m_nBuckets, alignof( Node* ) );
			m_ppBuckets = nullptr;
			m_nBuckets = 0;
			m_nGrowThreshold = 0;
		}
	}
	void take( SIRStableAssociative& rOther ) noexcept
	{
		m_nSize = rOther.m_nSize;
		if constexpr ( bOrdered ) {
			m_pRoot = rOther.m_pRoot;
			rOther.m_pRoot = nullptr;
		} else {
			m_nGrowThreshold = rOther.m_nGrowThreshold;
			rOther.m_nGrowThreshold = 0;
		}
		m_ppBuckets = rOther.m_ppBuckets;
		m_nBuckets = rOther.m_nBuckets;
		m_fMaxLoad = rOther.m_fMaxLoad;
		if ( !rOther.empty() ) {
			m_chain = rOther.m_chain;
			m_chain.pNext->pPrevious = &m_chain;
			m_chain.pPrevious->pNext = &m_chain;
		}
		rOther.m_chain = { &rOther.m_chain, &rOther.m_chain };
		rOther.m_nSize = 0;
		rOther.m_ppBuckets = nullptr;
		rOther.m_nBuckets = 0;
	}
	const SIRContainerAllocator *m_pAllocator;
	Policy m_policy;
	Equal m_equal;
	Link m_chain{ &m_chain, &m_chain };
	uint32_t m_nSize = 0;
	// Ordered and hashed storage are mutually exclusive. Retain the original
	// pointer-sized index state; hashed containers use it for the grow limit.
	union
	{
		Node *m_pRoot = nullptr;
		uint32_t m_nGrowThreshold;
	};
	Node **m_ppBuckets = nullptr;
	uint32_t m_nBuckets = 0;
	float m_fMaxLoad = 1.0f;
};
#endif // __SIR_STABLE_ASSOCIATIVE_H__
