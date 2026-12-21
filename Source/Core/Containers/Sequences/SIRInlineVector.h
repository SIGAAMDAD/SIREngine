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

#ifndef __SIR_INLINEVECTOR_H__
#define __SIR_INLINEVECTOR_H__

#include <Core/SIRPCH.h>


// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdlib>

#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/Containers/Views/SIRReadOnlyVectorView.h>
#include <iterator>


#include <Core/Base/SIRIndexViewOps.h>
#include <stddef.h>


#include <Core/Base/SIRAssertCore.h>

#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Containers/Views/SIRWriteOnlyVectorView.h>

#include <assert.h>
#include <string.h>
#include <type_traits>
#include <utility>
#include <Core/Containers/Detail/SIRContiguousOps.h>
#include <Core/Containers/Detail/SIRLifetimeOps.h>
#include <Core/Containers/Detail/SIRAppendOps.h>

template <typename T, auto nExtent>
class SIRInlineVectorAppendWriter;

template <typename T, auto nExtent>
class SIRInlineVector
{
	static constexpr uint32_t N = SIRTemplateExtent<nExtent>::template as<uint32_t>();

public:
	constexpr const SIRContainerAllocator *get_allocator( void ) const noexcept
	{
		return m_pAllocator;
	}

	using size_type = uint32_t;
	using value_type = T;
	using difference_type = ptrdiff_t;
	using const_reference = const T&;
	using const_pointer = const T *;
	using const_iterator = const T *;
	using reference = T&;
	using pointer = T *;
	using iterator = pointer;

	using reverse_iterator = std::reverse_iterator<T *>;
	using const_reverse_iterator = std::reverse_iterator<const T *>;

	explicit SIRInlineVector( void ) noexcept
		: SIRInlineVector( getDefaultAllocator() )
	{
	}

	explicit SIRInlineVector( const SIRContainerAllocator *pAllocator ) noexcept
		: m_pData( inline_data() ),
		  m_pEnd( m_pData ),
		  m_pLimit( m_pData + N ),
		  m_pAllocator( pAllocator )
	{
	}

	~SIRInlineVector() noexcept
	{
		clear();
		if ( !is_inline() ) {
			SIRRawStorage::deallocate( m_pAllocator, m_pData, static_cast<size_t>( capacity() * sizeof( T ) ), alignof( T ) );
		}
	}

	static constexpr bool CAN_FALLIBLE_COPY = SIRLifetimeCopyTraits<T>::CAN_COPY && SIRLifetimeOps<T>::CAN_RELOCATE;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRInlineVector, CAN_FALLIBLE_COPY>::Type;

	SIRInlineVector( CopyArgument rOther )
		: SIRInlineVector( rOther.m_pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRInlineVector( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRInlineVector( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRInlineVector& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRInlineVector *pDestination, const SIRInlineVector& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRInlineVector( rSource.m_pAllocator );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRInlineVector();
		return false;
	}

	SIRInlineVector( SIRInlineVector&& rOther ) noexcept
		: SIRInlineVector( rOther.m_pAllocator )
	{
		move_from( rOther );
	}

	SIRInlineVector& operator=( SIRInlineVector&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			clear();
			if ( !is_inline() ) {
				SIRRawStorage::deallocate( m_pAllocator, m_pData, size_t( capacity() ) * sizeof( T ), alignof( T ) );
			}
			m_pData = inline_data();
			set_size( 0 );
			set_capacity( N );
			m_pAllocator = rOther.m_pAllocator;
			move_from( rOther );
		}
		return *this;
	}

	bool try_copy_from( const SIRInlineVector& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Element does not support recoverable copy" );
		if ( this == &rOther ) {
			return true;
		}
		SIRInlineVector replacement( m_pAllocator );
		if ( !replacement.reserve( rOther.size() ) ) {
			return false;
		}
		for ( uint32_t i = 0; i < rOther.size(); ++i ) {
			if ( !SIRLifetimeCopyTraits<T>::try_construct( replacement.m_pEnd, rOther[i] ) ) {
				return false;
			}
			++replacement.m_pEnd;
		}
		*this = std::move( replacement );
		return true;
	}



	bool empty() const noexcept
	{
		return begin() == end();
	}

	constexpr T *begin() noexcept
	{
		return data();
	}

	constexpr const T *begin() const noexcept
	{
		return data();
	}

	bool try_at( uint32_t iIndex, T *& rpValue ) noexcept
	{
		rpValue = iIndex < size() ? data() + iIndex : nullptr;
		return rpValue != nullptr;
	}

	bool try_at( uint32_t iIndex, const T *& rpValue ) const noexcept
	{
		rpValue = iIndex < size() ? data() + iIndex : nullptr;
		return rpValue != nullptr;
	}

	T& operator[]( uint32_t iIndex )
	{
		SIR_ASSERT( ( iIndex < size() ) && "SIRInlineVector::operator[]: iIndex < size()" );
		return data()[iIndex];
	}

	T& at( uint32_t iIndex )
	{
		if ( !( iIndex < size() ) ) {
			SIR_ASSERT( iIndex < size() && "SIRInlineVector::at: index out of range" );
			std::abort();
		}
		return ( *this )[iIndex];
	}

	const T& operator[]( uint32_t iIndex ) const
	{
		SIR_ASSERT( ( iIndex < size() ) && "SIRInlineVector::operator[]: iIndex < size()" );
		return data()[iIndex];
	}

	const T& at( uint32_t iIndex ) const
	{
		if ( !( iIndex < size() ) ) {
			SIR_ASSERT( iIndex < size() && "SIRInlineVector::at: index out of range" );
			std::abort();
		}
		return ( *this )[iIndex];
	}

	bool try_front( T *& rpValue ) noexcept
	{
		rpValue = empty() ? nullptr : begin();
		return rpValue != nullptr;
	}

	bool try_front( const T *& rpValue ) const noexcept
	{
		rpValue = empty() ? nullptr : begin();
		return rpValue != nullptr;
	}

	bool try_back( T *& rpValue ) noexcept
	{
		rpValue = empty() ? nullptr : end() - 1;
		return rpValue != nullptr;
	}

	bool try_back( const T *& rpValue ) const noexcept
	{
		rpValue = empty() ? nullptr : end() - 1;
		return rpValue != nullptr;
	}

	SIRReadOnlyVectorView<T> read_only_view() const noexcept
	{
		return { data(), size() };
	}

	T& front( void )
	{
		SIR_ASSERT( ( !empty() ) && "SIRInlineVector::front: !empty()" );
		return *data();
	}

	T& back( void )
	{
		SIR_ASSERT( ( !empty() ) && "SIRInlineVector::back: !empty()" );
		return data()[size() - 1];
	}

	const T& front( void ) const
	{
		SIR_ASSERT( ( !empty() ) && "SIRInlineVector::front: !empty()" );
		return *data();
	}

	const T& back( void ) const
	{
		SIR_ASSERT( ( !empty() ) && "SIRInlineVector::back: !empty()" );
		return data()[size() - 1];
	}


	reverse_iterator rbegin( void ) noexcept
	{
		return reverse_iterator( end() );
	}

	reverse_iterator rend( void ) noexcept
	{
		return reverse_iterator( begin() );
	}

	const_reverse_iterator rbegin( void ) const noexcept
	{
		return const_reverse_iterator( end() );
	}

	const_reverse_iterator rend( void ) const noexcept
	{
		return const_reverse_iterator( begin() );
	}

	const_reverse_iterator crbegin( void ) const noexcept
	{
		return rbegin();
	}

	const_reverse_iterator crend( void ) const noexcept
	{
		return rend();
	}

	constexpr const T *cbegin( void ) const noexcept
	{
		return begin();
	}

	const T *cend( void ) const noexcept
	{
		return end();
	}

	T *end( void ) noexcept
	{
		return data() == nullptr ? nullptr : data() + size();
	}

	const T *end( void ) const noexcept
	{
		return data() == nullptr ? nullptr : data() + size();
	}

	SIRWriteOnlyVectorView<T> write_only_view( void ) noexcept
	{
		return { m_pData, size() };
	}

	uint32_t size( void ) const noexcept
	{
		return static_cast<uint32_t>( ( reinterpret_cast<uintptr_t>( m_pEnd ) - reinterpret_cast<uintptr_t>( m_pData ) ) / sizeof( T ) );
	}

	uint32_t capacity( void ) const noexcept
	{
		return static_cast<uint32_t>( ( reinterpret_cast<uintptr_t>( m_pLimit ) - reinterpret_cast<uintptr_t>( m_pData ) ) / sizeof( T ) );
	}

	bool uses_inline_storage( void ) const noexcept
	{
		return is_inline();
	}

	constexpr T *data( void ) noexcept
	{
		return m_pData;
	}

	constexpr const T *data( void ) const noexcept
	{
		return m_pData;
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return { static_cast<uint64_t>( N * sizeof( T ) ),
			is_inline() ? 0u : static_cast<uint64_t>( capacity() * sizeof( T ) ),
			0,
			0,
			static_cast<uint64_t>( size() * sizeof( T ) ) };
	}

	bool reserve( uint32_t nCapacity )
	{
		if ( nCapacity <= capacity() ) {
			return true;
		}
		return replace_storage( nCapacity );
	}

	// On small sizes, return to inline storage and release the domain allocation.
	bool shrink_to_fit( void )
	{
		if ( is_inline() || m_pLimit == m_pEnd ) {
			return true;
		}
		static_assert( SIRLifetimeOps<T>::CAN_RELOCATE, "Shrinking requires copy or nothrow move construction" );
		if ( size() <= N ) {
			SIRLifetimeOps<T>::relocate( inline_data(), m_pData, size() );
			SIRLifetimeOps<T>::destroy_source_after_relocate( m_pData, size() );
			const uint32_t nOldSize = size();
			SIRRawStorage::deallocate( m_pAllocator, m_pData, static_cast<size_t>( capacity() * sizeof( T ) ), alignof( T ) );
			m_pData = inline_data();
			set_size( nOldSize );
			set_capacity( N );
			return true;
		}
		return replace_storage( size() );
	}

	// Optional heap-backend expansion. Inline-to-heap growth follows the
	// normal safe relocation path.
	bool try_reserve_extended( uint32_t nCapacity, const SIRContainerAllocatorCapabilities *pCapabilities ) noexcept
	{
		static_assert( std::is_nothrow_destructible<T>::value,
			"try_reserve_extended: requires nonthrowing element operations" );
		if ( nCapacity <= capacity() ) {
			return true;
		}
		size_t nBytes = 0;
		if ( !SIRArithmeticOps::checkedMultiply( nCapacity, sizeof( T ), &nBytes ) ) {
			return false;
		}
		size_t nActualBytes = 0;
		if ( !is_inline() &&
			 SIRRawStorage::tryExpandInPlace( pCapabilities, m_pData, static_cast<size_t>( capacity() * sizeof( T ) ), nBytes, alignof( T ), &nActualBytes ) ) {
			set_capacity( nCapacity );
			return true;
		}
		return reserve( nCapacity );
	}

	bool append_range( const T *pValues, uint32_t nCount )
	{
		return SIRAppendOps::append_disjoint<SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_DOUBLE, false>( *this, m_pEnd, pValues, nCount );
	}

	bool erase( uint32_t iIndex ) noexcept
	{
		return erase_range( iIndex, 1 );
	}

	bool append( const T *pValues, uint32_t nCount )
	{
		return append_range( pValues, nCount );
	}

	// Batch positions refer to the original sequence; input is disjoint.
	bool try_insert_at_indices( const uint32_t *pIndices, const T *pValues, uint32_t nCount ) noexcept
	{
		const uint32_t nSize = size();
		const SIRSpan<const uint32_t> indices( pIndices, nCount );
		const bool eCheck = SIRContiguousOps::validate_indexed_insert( SIRSpan<const T>( m_pData, capacity() ), nSize, indices, pValues );
		if ( !eCheck || nCount == 0 ) {
			return eCheck;
		}
		if ( nSize + nCount > capacity() ) {
			const SIRAppendOps::GrowthState<T> state{ m_pData, nSize, capacity(), !is_inline() };
			return SIRAppendOps::publish_growth(
				SIRAppendOps::grow_indexed<T, SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_DOUBLE>( state, m_pAllocator, indices, pValues ),
				m_pData,
				m_pEnd,
				m_pLimit );
		}
		SIRContiguousOps::insert_indexed( m_pData, nSize, indices, pValues );
		m_pEnd += nCount;
		return true;
	}

	bool try_erase_mask( const uint64_t *pMask, uint32_t nWords ) noexcept
	{
		return SIRLifetimeOps<T>::try_erase_mask( m_pData, m_pEnd, pMask, nWords );
	}

	bool try_erase_indices( const uint32_t *pIndices, uint32_t nCount ) noexcept
	{
		return SIRLifetimeOps<T>::try_erase_indices( m_pData, m_pEnd, pIndices, nCount );
	}

	bool erase_range( uint32_t iFirst, uint32_t nCount ) noexcept
	{
		return SIRLifetimeOps<T>::erase_range( m_pData, m_pEnd, iFirst, nCount );
	}

	// Caller has one free slot and no outstanding structural borrow; no growth.
	template <typename... Args>
	SIR_FORCEINLINE T& emplace_back_reserved( Args&&...args )
	{
		const bool bReady = m_pEnd != m_pLimit;
		SIR_ASSERT( ( bReady ) && "SIRInlineVector::emplace_back_reserved: bReady" );
		SIR_ASSUME( bReady );
		return SIRAppendOps::append_cursor( m_pEnd, std::forward<Args>( args )... );
	}

	template <typename... Args>
	SIR_FORCEINLINE bool emplace_back( Args&&...args )
	{
		if ( m_pEnd != m_pLimit ) {
			SIRAppendOps::append_cursor( m_pEnd, std::forward<Args>( args )... );
			return true;
		}
		if constexpr ( std::is_scalar<T>::value && sizeof...( Args ) == 1 &&
					   ( std::is_same<T, std::remove_cv_t<std::remove_reference_t<Args>>>::value && ... ) ) {
			return grow_scalar( std::forward<Args>( args )... );
		}
		return grow_and_emplace( std::forward<Args>( args )... );
	}

	bool push_back( const T& value )
	{
		// Shared growth constructs the new value before moving aliased storage.
		return emplace_back( value );
	}

	bool push_back( T&& value )
	{
		return SIRAppendOps::push_aliased( *this, std::move( value ) );
	}

	bool resize( uint32_t nSize )
	{
		return SIRAppendOps::resize<SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_DOUBLE>( *this, m_pEnd, nSize );
	}

	// Extend storage for byte-wise overwrite without zero-initializing the new range.
	// The caller must initialize all new elements before reading them.
	bool try_resize_for_overwrite( uint32_t nSize ) noexcept
	{
		static_assert( std::is_trivially_default_constructible<T>::value && std::is_trivially_destructible<T>::value,
			"Uninitialized growth is restricted to trivial element types" );
		if ( nSize <= size() ) {
			set_size( nSize );
			return true;
		}
		if ( nSize > capacity() ) {
			const bool eResult = SIRAppendOps::reserve_for_growth<>( *this, nSize );
			if ( !eResult ) {
				return eResult;
			}
		}
		SIRLifetimeOps<T>::default_construct_range( m_pEnd, nSize - size() );
		set_size( nSize );
		return true;
	}

	bool try_erase_swap( uint32_t iIndex ) noexcept
	{
		return SIRLifetimeOps<T>::try_erase_swap( m_pData, m_pEnd, iIndex );
	}

	bool insert_at_iterator( const_iterator position, const T& rValue )
	{
		const uintptr_t nFirst = reinterpret_cast<uintptr_t>( data() );
		const uintptr_t nPosition = reinterpret_cast<uintptr_t>( position );
		const uintptr_t nLast = reinterpret_cast<uintptr_t>( end() );
		if ( nPosition < nFirst || nPosition > nLast || ( nPosition - nFirst ) % sizeof( T ) != 0 ) {
			SIR_ASSERT( false && "SIRInlineVector::insert_at_iterator: invalid position" );
			return false;
		}
		return insert( static_cast<uint32_t>( ( nPosition - nFirst ) / sizeof( T ) ), rValue );
	}

	bool erase_at_iterator( const_iterator position )
	{
		const uintptr_t nFirst = reinterpret_cast<uintptr_t>( data() );
		const uintptr_t nPosition = reinterpret_cast<uintptr_t>( position );
		const uintptr_t nLast = reinterpret_cast<uintptr_t>( end() );
		if ( nPosition < nFirst || nPosition >= nLast || ( nPosition - nFirst ) % sizeof( T ) != 0 ) {
			SIR_ASSERT( false && "SIRInlineVector::erase_at_iterator: invalid position" );
			return false;
		}
		return try_erase_ordered( static_cast<uint32_t>( ( nPosition - nFirst ) / sizeof( T ) ) );
	}

	bool insert( uint32_t iIndex, const T& rValue )
	{
		static_assert( std::is_trivially_copyable<T>::value, "Single insertion requires trivial values" );
		SIR_CONTAINER_REQUIRE( !( iIndex > size() ), false );
		if constexpr ( sizeof( T ) <= 64 ) {
			if ( m_pEnd != m_pLimit ) {
				SIRContiguousOps::insert_one( m_pData + iIndex, m_pEnd, rValue );
				++m_pEnd;
				return true;
			}
		}
		return insert_range( iIndex, &rValue, 1 );
	}

	// One relocation of the suffix for the complete inserted batch.
	template <typename U = T>
	bool insert_range( uint32_t iIndex, const U *pValues, uint32_t nCount )
	{
		static_assert( std::is_same<T, U>::value && std::is_trivially_copyable<T>::value, "Inline batch insertion currently supports trivial T" );
		SIR_CONTAINER_REQUIRE( !( iIndex > size() || ( nCount != 0 && pValues == nullptr ) ), false );
		if ( nCount == 0 ) {
			return true;
		}
		if ( nCount > UINT32_MAX - size() ) {
			return false;
		}

		if constexpr ( sizeof( T ) <= 64 ) {
			if ( nCount == 1 && m_pEnd != m_pLimit ) {
				T *pEnd = m_pEnd;
				SIRContiguousOps::insert_one( m_pData + iIndex, pEnd, *pValues );
				m_pEnd = pEnd + 1;
				return true;
			}
		}

		const uintptr_t nSource = reinterpret_cast<uintptr_t>( pValues );
		const uintptr_t nBegin = reinterpret_cast<uintptr_t>( m_pData );
		const bool bAliased = nSource >= nBegin && nSource - nBegin < static_cast<size_t>( size() ) * sizeof( T );
		const uint32_t nRequired = size() + nCount;
		if ( nRequired > capacity() ) {
			uint32_t iSource = 0;
			if ( bAliased ) {
				const size_t nOffset = nSource - nBegin;
				if ( nOffset % sizeof( T ) != 0 || nCount > size() - nOffset / sizeof( T ) ) {
					return false;
				}
				iSource = static_cast<uint32_t>( nOffset / sizeof( T ) );
			}
			const bool eResult = SIRAppendOps::reserve_for_growth<>( *this, nRequired );
			if ( !eResult ) {
				return eResult;
			}
			if ( bAliased ) {
				pValues = m_pData + iSource;
			}
		}

		if ( !SIRContiguousOps::insert( m_pData, size(), iIndex, pValues, nCount ) ) {
			return false;
		}
		set_size( nRequired );
		return true;
	}

	bool try_erase_ordered( uint32_t iIndex ) noexcept
	{
		return SIRLifetimeOps<T>::try_erase_ordered( m_pData, m_pEnd, iIndex );
	}

	bool pop_back( void ) noexcept
	{
		return SIRAppendOps::try_pop_cursor( m_pData, m_pEnd );
	}

	void clear( void ) noexcept
	{
		SIRLifetimeOps<T>::destroy( m_pData, size() );
		set_size( 0 );
	}

private:
	friend class SIRInlineVectorAppendWriter<T, nExtent>;
	static_assert( N > 0, "Inline capacity must be positive" );
	alignas( T ) unsigned char m_szInlineStorage[sizeof( T ) * N];
	T *m_pData;
	T *m_pEnd;
	T *m_pLimit;
	const SIRContainerAllocator *m_pAllocator;

	void set_size( uint32_t nSize ) noexcept
	{
		m_pEnd = nSize == 0 ? m_pData : m_pData + nSize;
	}

	void set_capacity( uint32_t nCapacity ) noexcept
	{
		m_pLimit = nCapacity == 0 ? m_pData : m_pData + nCapacity;
	}

	T *inline_data( void ) noexcept
	{
		return reinterpret_cast<T *>( m_szInlineStorage );
	}

	const T *inline_data( void ) const noexcept
	{
		return reinterpret_cast<const T *>( m_szInlineStorage );
	}

	bool is_inline( void ) const noexcept
	{
		return m_pData == inline_data();
	}

	void move_from( SIRInlineVector& rOther ) noexcept
	{
		static_assert( SIRLifetimeOps<T>::CAN_RELOCATE, "Inline move requires non-failing relocation" );
		if ( rOther.is_inline() ) {
			const uint32_t nSize = rOther.size();
			SIRLifetimeOps<T>::relocate( m_pData, rOther.m_pData, nSize );
			SIRLifetimeOps<T>::destroy_source_after_relocate( rOther.m_pData, nSize );
			set_size( nSize );
		} else {
			m_pData = rOther.m_pData;
			m_pEnd = rOther.m_pEnd;
			m_pLimit = rOther.m_pLimit;
		}
		rOther.m_pData = rOther.inline_data();
		rOther.set_size( 0 );
		rOther.set_capacity( N );
	}

	bool replace_storage( uint32_t nCapacity )
	{
		const SIRAppendOps::GrowthState<T> state{ m_pData, size(), capacity(), !is_inline() };
		return SIRAppendOps::publish_growth( SIRAppendOps::relocate_storage( state, m_pAllocator, nCapacity ), m_pData, m_pEnd, m_pLimit );
	}

	// Keep the scalar value in the calling convention's argument register.
	SIR_NOINLINE bool grow_scalar( T value )
	{
		const SIRAppendOps::GrowthState<T> state{ m_pData, size(), capacity(), !is_inline() };
		const SIRAppendOps::GrowthResult<T> result = SIRAppendOps::grow<T, SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_DOUBLE>( state, m_pAllocator, value );
		return SIRAppendOps::publish_growth( result, m_pData, m_pEnd, m_pLimit );
	}

	template <typename... Args>
	SIR_NOINLINE bool grow_and_emplace( Args&&...args )
	{
		const SIRAppendOps::GrowthState<T> state{ m_pData, size(), capacity(), !is_inline() };
		const SIRAppendOps::GrowthResult<T> result =
			SIRAppendOps::grow<T, SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_DOUBLE>( state, m_pAllocator, std::forward<Args>( args )... );
		return SIRAppendOps::publish_growth( result, m_pData, m_pEnd, m_pLimit );
	}
};

#endif // __SIR_INLINEVECTOR_H__
