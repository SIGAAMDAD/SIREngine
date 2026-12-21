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

#ifndef __SIR_VECTOR_H__
#define __SIR_VECTOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/Containers/Views/SIRReadOnlyVectorView.h>
#include <iterator>


#include <stddef.h>


#include <Core/Base/SIRAssertCore.h>

#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Containers/Sequences/SIRInlineVector.h>
#include <cstdlib>
#include <Core/Containers/Views/SIRWriteOnlyVectorView.h>
#include <assert.h>
#include <string.h>
#include <type_traits>
#include <utility>
#include <Core/Containers/Detail/SIRContiguousOps.h>
#include <Core/Containers/Detail/SIRLifetimeOps.h>
#include <Core/Containers/Detail/SIRAppendOps.h>

template <typename T>
class SIRStack;

template <typename T>
class SIRRadixTrie;

template <typename T, SIRContainerGrowthPolicy GrowthPolicy = SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_DOUBLE>
class SIRVectorAppendWriter;

template <typename T, SIRContainerGrowthPolicy GrowthPolicy = SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_DOUBLE>
class SIRVector
{
public:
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

	explicit SIRVector( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_pData( nullptr ),
		  m_pEnd( nullptr ),
		  m_pLimit( nullptr ),
		  m_nAllocatorAndBorrow( reinterpret_cast<uintptr_t>( pAllocator ) )
	{
	}

	~SIRVector() noexcept
	{
		clear();
		SIRRawStorage::deallocate( get_allocator(), m_pData, static_cast<size_t>( capacity() * sizeof( T ) ), alignof( T ) );
	}

	static constexpr bool CAN_FALLIBLE_COPY = SIRLifetimeCopyTraits<T>::CAN_COPY && SIRLifetimeOps<T>::CAN_RELOCATE;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRVector, CAN_FALLIBLE_COPY>::Type;

	SIRVector( CopyArgument rOther )
		: SIRVector( rOther.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRVector( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRVector( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRVector& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRVector *pDestination, const SIRVector& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRVector( rSource.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRVector();
		return false;
	}


	SIRVector( SIRVector&& other ) noexcept
		: m_pData( other.m_pData ),
		  m_pEnd( other.m_pEnd ),
		  m_pLimit( other.m_pLimit ),
		  m_nAllocatorAndBorrow( other.m_nAllocatorAndBorrow )
	{
		if ( other.is_append_borrowed() ) {
			SIR_CHECK( false );
		}
		other.m_pData = nullptr;
		other.m_pEnd = nullptr;
		other.m_pLimit = nullptr;
	}

	SIRVector& operator=( SIRVector&& other ) noexcept
	{
		if ( this != &other ) {
			if ( other.is_append_borrowed() ) {
				SIR_CHECK( false );
			}
			clear();
			SIRRawStorage::deallocate( get_allocator(), m_pData, static_cast<size_t>( capacity() * sizeof( T ) ), alignof( T ) );
			m_pData = other.m_pData;
			m_pEnd = other.m_pEnd;
			m_pLimit = other.m_pLimit;
			m_nAllocatorAndBorrow = other.m_nAllocatorAndBorrow;
			other.m_pData = nullptr;
			other.m_pEnd = nullptr;
			other.m_pLimit = nullptr;
		}
		return *this;
	}


	constexpr bool empty() const noexcept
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
		SIR_ASSERT( ( iIndex < size() ) && "SIRVector::operator[]: iIndex < size()" );
		return data()[iIndex];
	}

	T& at( uint32_t iIndex )
	{
		if ( !( iIndex < size() ) ) {
			SIR_ASSERT( iIndex < size() && "SIRVector::at: index out of range" );
			std::abort();
		}
		return ( *this )[iIndex];
	}

	const T& operator[]( uint32_t iIndex ) const
	{
		SIR_ASSERT( ( iIndex < size() ) && "SIRVector::operator[]: iIndex < size()" );
		return data()[iIndex];
	}

	const T& at( uint32_t iIndex ) const
	{
		if ( !( iIndex < size() ) ) {
			SIR_ASSERT( iIndex < size() && "SIRVector::at: index out of range" );
			std::abort();
		}
		return ( *this )[iIndex];
	}

	constexpr bool try_front( T *& rpValue ) noexcept
	{
		rpValue = empty() ? nullptr : begin();
		return rpValue != nullptr;
	}

	constexpr bool try_front( const T *& rpValue ) const noexcept
	{
		rpValue = empty() ? nullptr : begin();
		return rpValue != nullptr;
	}

	constexpr bool try_back( T *& rpValue ) noexcept
	{
		rpValue = empty() ? nullptr : end() - 1;
		return rpValue != nullptr;
	}

	constexpr bool try_back( const T *& rpValue ) const noexcept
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
		SIR_ASSERT( ( !empty() ) && "SIRVector::front: !empty()" );
		return *data();
	}

	T& back( void )
	{
		SIR_ASSERT( ( !empty() ) && "SIRVector::back: !empty()" );
		return data()[size() - 1];
	}

	const T& front( void ) const
	{
		SIR_ASSERT( ( !empty() ) && "SIRVector::front: !empty()" );
		return *data();
	}

	const T& back( void ) const
	{
		SIR_ASSERT( ( !empty() ) && "SIRVector::back: !empty()" );
		return data()[size() - 1];
	}


	constexpr reverse_iterator rbegin( void ) noexcept
	{
		return reverse_iterator( end() );
	}

	constexpr reverse_iterator rend( void ) noexcept
	{
		return reverse_iterator( begin() );
	}

	constexpr const_reverse_iterator rbegin( void ) const noexcept
	{
		return const_reverse_iterator( end() );
	}

	constexpr const_reverse_iterator rend( void ) const noexcept
	{
		return const_reverse_iterator( begin() );
	}

	constexpr const_reverse_iterator crbegin( void ) const noexcept
	{
		return rbegin();
	}

	constexpr const_reverse_iterator crend( void ) const noexcept
	{
		return rend();
	}

	constexpr const T *cbegin( void ) const noexcept
	{
		return begin();
	}

	constexpr const T *cend( void ) const noexcept
	{
		return end();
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

	const SIRContainerAllocator *get_allocator( void ) const noexcept
	{
		return reinterpret_cast<const SIRContainerAllocator *>( m_nAllocatorAndBorrow & ~uintptr_t( 1 ) );
	}

	constexpr T *data( void ) noexcept
	{
		return m_pData;
	}

	constexpr const T *data( void ) const noexcept
	{
		return m_pData;
	}

	constexpr T *end( void ) noexcept
	{
		return m_pEnd;
	}

	constexpr const T *end( void ) const noexcept
	{
		return m_pEnd;
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return { 0, static_cast<uint64_t>( capacity() * sizeof( T ) ), 0, 0, static_cast<uint64_t>( size() * sizeof( T ) ) };
	}

	bool reserve( uint32_t nCapacity )
	{
		SIR_CONTAINER_TRY_REQUIRE( !( is_append_borrowed() ), false );
		if ( nCapacity <= capacity() ) {
			return true;
		}
		return replace_storage( nCapacity );
	}

	// Opt-in to capacity adoption. The descriptor must accept deallocation
	// and resize requests using the adopted extent rather than the original
	// request size. Only whole elements within the reported usable allocation
	// are exposed; allocator metadata and object lifetimes remain unchanged.
	bool try_reserve_rounded( uint32_t nCapacity ) noexcept
	{
		static_assert( std::is_nothrow_destructible<T>::value,
			"try_reserve_rounded: requires nonthrowing element operations" );
		const bool eResult = reserve( nCapacity );
		if ( !eResult || m_pData == nullptr ) {
			return eResult;
		}
		const SIRContainerAllocator *pAllocator = get_allocator();
		size_t nUsableBytes = 0;
		if ( !SIRRawStorage::tryGetUsableSize( pAllocator->pCapabilities, m_pData, size_t( capacity() ) * sizeof( T ), alignof( T ), &nUsableBytes ) ) {
			return eResult;
		}
		const size_t nMaximum = size_t( PTRDIFF_MAX ) / sizeof( T );
		size_t nUsable = nUsableBytes / sizeof( T );
		if ( nUsable > nMaximum ) {
			nUsable = nMaximum;
		}
		if ( nUsable > UINT32_MAX ) {
			nUsable = UINT32_MAX;
		}
		set_capacity( static_cast<uint32_t>( nUsable ) );
		return eResult;
	}

	// The caller supplies a shrink operation belonging to this allocation
	// domain. Success must preserve the prefix and pointer identity and accept
	// the new extent for future deallocation. Failure must leave storage intact.
	bool try_shrink_to_fit_in_place( bool ( *pfnShrink )( void *, void *, size_t, size_t, size_t ) noexcept )
	{
		SIR_CONTAINER_TRY_REQUIRE( !( is_append_borrowed() ), false );
		if ( m_pEnd == m_pLimit || m_pData == m_pEnd || pfnShrink == nullptr ) {
			return shrink_to_fit();
		}
		const uint32_t nSize = size();
		const uint32_t nCapacity = capacity();
		if ( pfnShrink( get_allocator()->pContext, m_pData, size_t( nCapacity ) * sizeof( T ), size_t( nSize ) * sizeof( T ), alignof( T ) ) ) {
			set_capacity( nSize );
			return true;
		}
		return shrink_to_fit();
	}

	// Reclaim reserved domain memory without changing the logical contents.
	// An allocation or copy failure preserves the original storage.
	bool shrink_to_fit( void )
	{
		SIR_CONTAINER_REQUIRE( !( is_append_borrowed() ), false );
		if ( m_pEnd == m_pLimit ) {
			return true;
		}
		if ( m_pEnd == m_pData ) {
			SIRRawStorage::deallocate( get_allocator(), m_pData, static_cast<size_t>( capacity() * sizeof( T ) ), alignof( T ) );
			m_pData = nullptr;
			m_pEnd = nullptr;
			m_pLimit = nullptr;
			return true;
		}
		return replace_storage( size() );
	}

	// Caller owns the vector, has reserved one free slot, and has no active writer.
	template <typename... Args>
	SIR_FORCEINLINE T& emplace_back_reserved( Args&&...args )
	{
		const bool bReady = !is_append_borrowed() && m_pEnd != m_pLimit;
		SIR_ASSERT( ( bReady ) && "SIRVector::emplace_back_reserved: bReady" );
		SIR_ASSUME( bReady );
		return SIRAppendOps::append_cursor( m_pEnd, std::forward<Args>( args )... );
	}

	template <typename... Args>
	SIR_FORCEINLINE bool emplace_back( Args&&...args )
	{
		SIR_CONTAINER_REQUIRE( !( is_append_borrowed() ), false );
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

	// growAndEmplace constructs the copied value before relocating the source,
	// including when the argument is an element of this vector.
	bool push_back( const T& value )
	{
		return emplace_back( value );
	}

	bool push_back( T&& value )
	{
		if constexpr ( std::is_scalar<T>::value ) {
			return emplace_back( std::move( value ) );
		}
		SIR_CONTAINER_REQUIRE( !( is_append_borrowed() ), false );
		return SIRAppendOps::push_aliased( *this, std::move( value ) );
	}

	// Optional allocator in-place expansion, avoiding element relocation.
	// The callback must preserve pointer identity and update allocator accounting.
	bool try_reserve_extended( uint32_t nCapacity, const SIRContainerAllocatorCapabilities *pCapabilities ) noexcept
	{
		static_assert( std::is_nothrow_destructible<T>::value,
			"try_reserve_extended: requires nonthrowing element operations" );
		SIR_CONTAINER_TRY_REQUIRE( !( is_append_borrowed() ), false );
		if ( nCapacity <= capacity() ) {
			return true;
		}
		size_t nNewBytes = 0;
		if ( !SIRArithmeticOps::checkedMultiply( nCapacity, sizeof( T ), &nNewBytes ) ) {
			return false;
		}
		size_t nActual = 0;
		if ( SIRRawStorage::tryExpandInPlace( pCapabilities, m_pData, static_cast<size_t>( capacity() * sizeof( T ) ), nNewBytes, alignof( T ), &nActual ) ) {
			// Never exceed the exact usable size provided by the allocator.
			set_capacity( nCapacity );
			return true;
		}
		return reserve( nCapacity );
	}

	// Opt-in allocator-assisted append. A successful expansion preserves the
	// current storage address and existing objects; fallback uses the ordinary
	// transactional growth path, which constructs before relocating aliases.
	template <typename... Args>
	bool try_emplace_back_extended( const SIRContainerAllocatorCapabilities *pCapabilities, Args&&...args ) noexcept
	{
		static_assert( std::is_nothrow_constructible<T, Args&&...>::value && std::is_nothrow_destructible<T>::value,
			"try_emplace_back_extended: requires nonthrowing element operations" );
		SIR_CONTAINER_TRY_REQUIRE( !( is_append_borrowed() ), false );
		if ( m_pEnd != m_pLimit ) {
			return emplace_back( std::forward<Args>( args )... );
		}

		if ( size() == UINT32_MAX ) {
			return false;
		}

		uint32_t nGrowth = 0;
		bool eResult = SIRRawStorage::calculateGrowthForPolicy( capacity(), size() + 1, GrowthPolicy, &nGrowth );
		if ( !eResult ) {
			return eResult;
		}

		if ( m_pData != nullptr && pCapabilities != nullptr ) {
			const size_t nOldBytes = static_cast<size_t>( capacity() ) * sizeof( T );
			size_t nNewBytes = 0;
			if ( !SIRArithmeticOps::checkedMultiply( nGrowth, sizeof( T ), &nNewBytes ) ) {
				return false;
			}

			size_t nActualBytes = 0;
			if ( SIRRawStorage::tryExpandInPlace( pCapabilities, m_pData, nOldBytes, nNewBytes, alignof( T ), &nActualBytes ) ) {
				set_capacity( nGrowth );
				SIRAppendOps::append_cursor( m_pEnd, std::forward<Args>( args )... );
				return true;
			}
		}

		return grow_and_emplace( std::forward<Args>( args )... );
	}

	bool append_range( const T *pValues, uint32_t nCount )
	{
		SIR_CONTAINER_REQUIRE( !( is_append_borrowed() ), false );
		return SIRAppendOps::append_disjoint<GrowthPolicy, true>( *this, m_pEnd, pValues, nCount );
	}

	// Transactional insertion: the original array remains valid on any copy or
	// allocation failure, including when the source range aliases this vector.
	// Copy-only semantics are explicit; move-only insertion uses emplace.
	SIR_FORCEINLINE bool insert_range( uint32_t iIndex, const T *pValues, uint32_t nCount )
	{
		SIR_CONTAINER_REQUIRE( !( is_append_borrowed() ), false );
		if constexpr ( std::is_trivially_copyable<T>::value && sizeof( T ) <= 64 ) {
			if ( nCount == 1 && m_pEnd != m_pLimit && pValues != nullptr ) {
				SIR_CONTAINER_REQUIRE( !( iIndex > size() ), false );
				T *pEnd = m_pEnd;
				SIRContiguousOps::insert_one( m_pData + iIndex, pEnd, *pValues );
				m_pEnd = pEnd + 1;
				return true;
			}
		}
		if constexpr ( std::is_trivially_copyable<T>::value ) {
			if ( nCount > 1 && pValues != nullptr &&
				 nCount <= static_cast<uint32_t>( ( reinterpret_cast<uintptr_t>( m_pLimit ) - reinterpret_cast<uintptr_t>( m_pEnd ) ) / sizeof( T ) ) ) {
				const uint32_t nSize = size();
				SIR_CONTAINER_REQUIRE( !( iIndex > nSize ), false );
				if ( !SIRContiguousOps::insert( m_pData, nSize, iIndex, pValues, nCount ) ) {
					return false;
				}
				m_pEnd += nCount;
				return true;
			}
		}
		return insert_range_slow( iIndex, pValues, nCount );
	}

	// Move from a caller-owned range. Source elements are left moved-from.
	// An aliased source would be invalidated when the suffix is relocated.
	bool try_insert_move_range( uint32_t iIndex, T *pValues, uint32_t nCount ) noexcept
	{
		static_assert( std::is_nothrow_destructible<T>::value,
			"try_insert_move_range: requires nonthrowing element operations" );
		SIR_CONTAINER_TRY_REQUIRE( !( is_append_borrowed() ), false );
		static_assert( std::is_nothrow_move_constructible<T>::value && std::is_nothrow_move_assignable<T>::value,
			"Move-range insertion requires nonthrowing move operations" );
		SIR_CONTAINER_TRY_REQUIRE( !( iIndex > size() || ( nCount != 0 && pValues == nullptr ) ), false );
		if ( nCount == 0 ) {
			return true;
		}
		if ( nCount > UINT32_MAX - size() ) {
			return false;
		}

		const uintptr_t nSource = reinterpret_cast<uintptr_t>( pValues );
		const uintptr_t nBegin = reinterpret_cast<uintptr_t>( m_pData );
		if ( nSource >= nBegin && nSource - nBegin < static_cast<size_t>( size() ) * sizeof( T ) ) {
			return false;
		}

		const uint32_t nRequired = size() + nCount;
		if ( nRequired > capacity() ) {
			const bool eResult = SIRAppendOps::reserve_for_growth<GrowthPolicy>( *this, nRequired );
			if ( !eResult ) {
				return eResult;
			}
		}

		if constexpr ( std::is_trivially_copyable<T>::value ) {
			const uint32_t nTail = size() - iIndex;
			if ( nTail != 0 ) {
				memmove( m_pData + iIndex + nCount, m_pData + iIndex, static_cast<size_t>( nTail ) * sizeof( T ) );
			}
			memcpy( m_pData + iIndex, pValues, static_cast<size_t>( nCount ) * sizeof( T ) );
			set_size( nRequired );
			return true;
		}

		const uint32_t nOverwrite = SIRLifetimeOps<T>::open_insertion( m_pData + iIndex, m_pEnd, nCount );
		for ( uint32_t i = nOverwrite; i < nCount; ++i ) {
			new ( m_pData + iIndex + i ) T( std::move( pValues[i] ) );
		}
		for ( uint32_t i = 0; i < nOverwrite; ++i ) {
			m_pData[iIndex + i] = std::move( pValues[i] );
		}
		set_size( nRequired );
		return true;
	}

	// Transactional range assignment preserves the former contents on copy
	// failure. The input range may refer to this vector's live elements.
	bool assign( const T *pValues, uint32_t nCount )
	{
		SIR_CONTAINER_TRY_REQUIRE( !( is_append_borrowed() ), false );
		static_assert( std::is_copy_constructible<T>::value, "Range assignment requires copy construction" );
		SIR_CONTAINER_TRY_REQUIRE( !( nCount != 0 && pValues == nullptr ), false );
		if constexpr ( std::is_trivially_copyable<T>::value ) {
			if ( nCount <= capacity() ) {
				if ( nCount != 0 ) {
					memmove( m_pData, pValues, static_cast<size_t>( nCount ) * sizeof( T ) );
				}
				set_size( nCount );
				return true;
			}
		}
		SIRVector<T, GrowthPolicy> replacement( get_allocator() );
		bool eResult = replacement.reserve( nCount );
		if ( !eResult ) {
			return eResult;
		}
		eResult = replacement.append_range( pValues, nCount );
		if ( !eResult ) {
			return eResult;
		}
		*this = std::move( replacement );
		return true;
	}

	// Explicit assignment semantics: reuse live objects when copying is
	// nonthrowing and input is disjoint. Alias and growth use transactional
	// replacement. Unlike tryAssignRange, overlapping live objects are assigned.
	bool try_assign_range_in_place( const T *pValues, uint32_t nCount ) noexcept
	{
		static_assert( std::is_nothrow_destructible<T>::value,
			"try_assign_range_in_place: requires nonthrowing element operations" );
		static_assert( std::is_nothrow_copy_assignable<T>::value && std::is_nothrow_copy_constructible<T>::value,
			"In-place assignment requires nonthrowing copy operations" );
		SIR_CONTAINER_TRY_REQUIRE( !( is_append_borrowed() ), false );
		SIR_CONTAINER_TRY_REQUIRE( !( nCount != 0 && pValues == nullptr ), false );
		if constexpr ( std::is_trivially_copyable<T>::value ) {
			return assign( pValues, nCount );
		}
		const uint32_t nSize = size();
		if ( nCount > capacity() ) {
			return assign( pValues, nCount );
		}
		if ( SIRMemoryOps::rangesOverlap( m_pData, size_t( nSize ) * sizeof( T ), pValues, size_t( nCount ) * sizeof( T ) ) ) {
			return assign( pValues, nCount );
		}
		const uint32_t nCommon = nSize < nCount ? nSize : nCount;
		for ( uint32_t i = 0; i < nCommon; ++i ) {
			m_pData[i] = pValues[i];
		}
		if ( nCount > nSize ) {
			SIRLifetimeOps<T>::copy_construct_range( m_pEnd, pValues + nSize, nCount - nSize );
		} else if ( nCount < nSize ) {
			SIRLifetimeOps<T>::destroy( m_pData + nCount, nSize - nCount );
		}
		set_size( nCount );
		return true;
	}

	// Single-element insertion retains transactional, alias-safe range semantics.
	bool insert_at_iterator( const_iterator position, const T& rValue )
	{
		const uintptr_t nFirst = reinterpret_cast<uintptr_t>( data() );
		const uintptr_t nPosition = reinterpret_cast<uintptr_t>( position );
		const uintptr_t nLast = reinterpret_cast<uintptr_t>( end() );
		if ( nPosition < nFirst || nPosition > nLast || ( nPosition - nFirst ) % sizeof( T ) != 0 ) {
			SIR_ASSERT( false && "SIRVector::insert_at_iterator: invalid position" );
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
			SIR_ASSERT( false && "SIRVector::erase_at_iterator: invalid position" );
			return false;
		}
		return try_erase_ordered( static_cast<uint32_t>( ( nPosition - nFirst ) / sizeof( T ) ) );
	}

	bool insert( uint32_t iIndex, const T& rValue )
	{
		SIR_CONTAINER_REQUIRE( !( is_append_borrowed() ), false );
		if constexpr ( std::is_trivially_copyable<T>::value && std::is_copy_constructible<T>::value && sizeof( T ) <= 64 ) {
			const uint32_t nSize = size();
			SIR_CONTAINER_REQUIRE( !( iIndex > nSize ), false );
			if ( m_pEnd != m_pLimit ) {
				T *pTarget = m_pData + iIndex;
				SIRContiguousOps::insert_one( pTarget, m_pEnd, rValue );
				++m_pEnd;
				return true;
			}
		}
		return insert_range( iIndex, &rValue, 1 );
	}

	bool erase( uint32_t iIndex ) noexcept
	{
		return try_erase_ordered( iIndex );
	}

	bool append( const T *pValues, uint32_t nCount )
	{
		return append_range( pValues, nCount );
	}

	// Explicit copy operation: allocator ownership is never shallow-copied.
	bool try_copy_from( const SIRVector& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Element does not support recoverable copy" );
		if ( is_append_borrowed() || rOther.is_append_borrowed() ) {
			return false;
		}
		if ( this == &rOther ) {
			return true;
		}
		if constexpr ( std::is_trivially_copyable<T>::value && std::is_trivially_copy_constructible<T>::value ) {
			return assign( rOther.data(), rOther.size() );
		} else {
			SIRVector replacement( get_allocator() );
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
	}

	void swap( SIRVector& rOther ) noexcept
	{
		if ( is_append_borrowed() || rOther.is_append_borrowed() ) {
			SIR_CHECK( false );
		}
		using std::swap;
		swap( m_pData, rOther.m_pData );
		swap( m_pEnd, rOther.m_pEnd );
		swap( m_pLimit, rOther.m_pLimit );
		swap( m_nAllocatorAndBorrow, rOther.m_nAllocatorAndBorrow );
	}

	// Batch positions refer to the original sequence; input is disjoint.
	bool try_insert_at_indices( const uint32_t *pIndices, const T *pValues, uint32_t nCount ) noexcept
	{
		SIR_CONTAINER_TRY_REQUIRE( !( is_append_borrowed() ), false );
		const uint32_t nSize = size();
		const SIRSpan<const uint32_t> indices( pIndices, nCount );
		const bool eCheck = SIRContiguousOps::validate_indexed_insert( SIRSpan<const T>( m_pData, capacity() ), nSize, indices, pValues );
		if ( !eCheck || nCount == 0 ) {
			return eCheck;
		}
		if ( nSize + nCount > capacity() ) {
			const SIRAppendOps::GrowthState<T> state{ m_pData, nSize, capacity(), true };
			return SIRAppendOps::publish_growth(
				SIRAppendOps::grow_indexed<T, GrowthPolicy>( state, get_allocator(), indices, pValues ), m_pData, m_pEnd, m_pLimit );
		}
		SIRContiguousOps::insert_indexed( m_pData, nSize, indices, pValues );
		m_pEnd += nCount;
		return true;
	}

	// Simultaneous edits use original-sequence coordinates. Scratch must use
	// this allocator, be exclusively owned, and not alias the edit inputs.
	// On success scratch retains the old sequence; on allocation failure the
	// source is unchanged. No element moves occur until every edit is valid.
	struct Edit
	{
		uint32_t iIndex;
		uint32_t nErase;
		const T *pInsert;
		uint32_t nInsert;
	};

	bool try_apply_edits( const Edit *pEdits, uint32_t nEdits, SIRVector& rScratch ) noexcept
	{
		static_assert( std::is_trivially_copyable<T>::value && std::is_nothrow_copy_constructible<T>::value, "Fused edits require trivial copyable values" );
		if ( is_append_borrowed() || rScratch.is_append_borrowed() ) {
			return false;
		}
		if ( nEdits == 0 ) {
			return true;
		}
		if ( this == &rScratch || get_allocator() != rScratch.get_allocator() || pEdits == nullptr ) {
			return false;
		}
		if ( nEdits > SIZE_MAX / sizeof( Edit ) ) {
			return false;
		}
		const size_t nScratchBytes = size_t( rScratch.capacity() ) * sizeof( T );
		if ( SIRMemoryOps::rangesOverlap( rScratch.data(), nScratchBytes, pEdits, size_t( nEdits ) * sizeof( Edit ) ) ) {
			return false;
		}
		const uint32_t nSize = size();
		uint64_t nFinal = nSize;
		uint32_t iRead = 0;
		for ( uint32_t iEdit = 0; iEdit < nEdits; ++iEdit ) {
			const Edit& rEdit = pEdits[iEdit];
			if ( rEdit.iIndex < iRead || rEdit.iIndex > nSize || rEdit.nErase > nSize - rEdit.iIndex ) {
				return false;
			}
			if ( rEdit.nInsert > SIZE_MAX / sizeof( T ) ) {
				return false;
			}
			if ( rEdit.nInsert != 0 ) {
				if ( rEdit.pInsert == nullptr ||
					 SIRMemoryOps::rangesOverlap( rScratch.data(), nScratchBytes, rEdit.pInsert, size_t( rEdit.nInsert ) * sizeof( T ) ) ) {
					return false;
				}
			}
			nFinal = nFinal - rEdit.nErase + rEdit.nInsert;
			iRead = rEdit.iIndex + rEdit.nErase;
		}
		if ( nFinal > UINT32_MAX || nFinal > uint64_t( PTRDIFF_MAX ) / sizeof( T ) ) {
			return false;
		}
		const bool eReserve = rScratch.reserve( static_cast<uint32_t>( nFinal ) );
		if ( !eReserve ) {
			return eReserve;
		}
		rScratch.clear();
		T *pWrite = rScratch.m_pData;
		iRead = 0;
		for ( uint32_t iEdit = 0; iEdit < nEdits; ++iEdit ) {
			const Edit& rEdit = pEdits[iEdit];
			const uint32_t nCopy = rEdit.iIndex - iRead;
			if ( nCopy != 0 ) {
				SIRLifetimeOps<T>::copy_construct_range( pWrite, m_pData + iRead, nCopy );
				pWrite += nCopy;
			}
			if ( rEdit.nInsert != 0 ) {
				SIRLifetimeOps<T>::copy_construct_range( pWrite, rEdit.pInsert, rEdit.nInsert );
				pWrite += rEdit.nInsert;
			}
			iRead = rEdit.iIndex + rEdit.nErase;
		}
		if ( iRead != nSize ) {
			SIRLifetimeOps<T>::copy_construct_range( pWrite, m_pData + iRead, nSize - iRead );
			pWrite += nSize - iRead;
		}
		rScratch.m_pEnd = pWrite;
		swap( rScratch );
		return true;
	}

	bool try_erase_mask( const uint64_t *pMask, uint32_t nWords ) noexcept
	{
		SIR_CONTAINER_TRY_REQUIRE( !( is_append_borrowed() ), false );
		return SIRLifetimeOps<T>::try_erase_mask( m_pData, m_pEnd, pMask, nWords );
	}

	bool try_erase_indices( const uint32_t *pIndices, uint32_t nCount ) noexcept
	{
		SIR_CONTAINER_TRY_REQUIRE( !( is_append_borrowed() ), false );
		return SIRLifetimeOps<T>::try_erase_indices( m_pData, m_pEnd, pIndices, nCount );
	}

	bool erase_range( uint32_t iFirst, uint32_t nCount ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( is_append_borrowed() ), false );
		return SIRLifetimeOps<T>::erase_range( m_pData, m_pEnd, iFirst, nCount );
	}

	bool resize( uint32_t nSize )
	{
		SIR_CONTAINER_REQUIRE( !( is_append_borrowed() ), false );
		return SIRAppendOps::resize<GrowthPolicy>( *this, m_pEnd, nSize );
	}

	bool try_erase_swap( uint32_t iIndex ) noexcept
	{
		SIR_CONTAINER_TRY_REQUIRE( !( is_append_borrowed() ), false );
		return SIRLifetimeOps<T>::try_erase_swap( m_pData, m_pEnd, iIndex );
	}

	bool try_erase_ordered( uint32_t iIndex ) noexcept
	{
		SIR_CONTAINER_TRY_REQUIRE( !( is_append_borrowed() ), false );
		return SIRLifetimeOps<T>::try_erase_ordered( m_pData, m_pEnd, iIndex );
	}

	bool pop_back( void ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( is_append_borrowed() ), false );
		return SIRAppendOps::try_pop_cursor( m_pData, m_pEnd );
	}

	uint32_t pop_back_range( uint32_t nCount )
	{
		if ( is_append_borrowed() ) {
			SIR_CHECK( false );
		}
		const uint32_t nSize = size();
		const uint32_t nRemoved = nCount < nSize ? nCount : nSize;
		if ( nRemoved != 0 ) {
			T *pEnd = m_pEnd - nRemoved;
			SIRLifetimeOps<T>::destroy( pEnd, nRemoved );
			m_pEnd = pEnd;
		}
		return nRemoved;
	}

	void clear( void )
	{
		if ( is_append_borrowed() ) {
			SIR_CHECK( false );
		}
		SIRLifetimeOps<T>::destroy( m_pData, size() );
		set_size( 0 );
	}

private:
#if defined( __GNUC__ ) || defined( __clang__ )
	__attribute__( ( noinline ) )
#elif defined( _MSC_VER )
	__declspec( noinline )
#endif
	bool
	insert_range_slow( uint32_t iIndex, const T *pValues, uint32_t nCount )
	{
		static_assert( std::is_copy_constructible<T>::value, "Range insertion requires copy construction" );
		SIR_CONTAINER_REQUIRE( !( iIndex > size() || ( nCount != 0 && pValues == nullptr ) ), false );
		if ( nCount == 0 ) {
			return true;
		}
		if ( nCount > UINT32_MAX - size() ) {
			return false;
		}
		const uint32_t nRequired = size() + nCount;

		if constexpr ( !std::is_trivially_copyable<T>::value ) {
			if ( nRequired <= capacity() && iIndex == size() ) {
				// Publish only after all copies complete; unwind a partial tail on exceptions.
				struct PendingTail
				{
					T *pBegin;
					T *pEnd;

					PendingTail( T *pInBegin, T *pInEnd ) noexcept
						: pBegin( pInBegin ), pEnd( pInEnd )
					{
					}
					PendingTail( const PendingTail& ) = delete;
					PendingTail( PendingTail&& ) = delete;
					PendingTail& operator=( const PendingTail& ) = delete;
					PendingTail& operator=( PendingTail&& ) = delete;

					~PendingTail() noexcept
					{
						SIRLifetimeOps<T>::destroy( pBegin, static_cast<uint32_t>( pEnd - pBegin ) );
					}
				} pending{ m_pEnd, m_pEnd };

				for ( uint32_t i = 0; i < nCount; ++i ) {
					SIRAppendOps::append_cursor( pending.pEnd, pValues[i] );
				}
				m_pEnd = pending.pEnd;
				pending.pBegin = pending.pEnd;
				return true;
			}
			if constexpr ( std::is_nothrow_copy_constructible<T>::value && std::is_nothrow_copy_assignable<T>::value ) {
				if ( nRequired <= capacity() &&
					 !SIRMemoryOps::rangesOverlap( m_pData, size_t( size() ) * sizeof( T ), pValues, size_t( nCount ) * sizeof( T ) ) ) {
					const uint32_t nOverwrite = SIRLifetimeOps<T>::open_insertion( m_pData + iIndex, m_pEnd, nCount );
					for ( uint32_t i = nOverwrite; i < nCount; ++i ) {
						new ( m_pData + iIndex + i ) T( pValues[i] );
					}
					for ( uint32_t i = 0; i < nOverwrite; ++i ) {
						m_pData[iIndex + i] = pValues[i];
					}
					set_size( nRequired );
					return true;
				}
			}
		}

		// Stage aliases or potentially throwing copies before touching live elements.
		// A bounded inline staging area handles small ranges without allocation.
		if constexpr ( !std::is_trivially_copyable<T>::value ) {
			constexpr bool MOVE_GAP = std::is_nothrow_move_constructible<T>::value && std::is_nothrow_move_assignable<T>::value;
			constexpr bool COPY_GAP = std::is_nothrow_copy_constructible<T>::value && std::is_nothrow_copy_assignable<T>::value;
			if constexpr ( MOVE_GAP || COPY_GAP ) {
				if ( nRequired <= capacity() ) {
					using Staging = std::
						conditional_t<( sizeof( T ) <= 256 ), SIRInlineVector<T, ( sizeof( T ) <= 256 ? 256 / sizeof( T ) : 1 )>, SIRVector<T, GrowthPolicy>>;
					Staging staged( get_allocator() );
					bool eResult = staged.reserve( nCount );
					if ( !eResult ) {
						return eResult;
					}
					for ( uint32_t i = 0; i < nCount; ++i ) {
						eResult = staged.emplace_back( pValues[i] );
						if ( !eResult ) {
							return eResult;
						}
					}
					const uint32_t nOverwrite = SIRLifetimeOps<T>::open_insertion( m_pData + iIndex, m_pEnd, nCount );
					for ( uint32_t i = nOverwrite; i < nCount; ++i ) {
						if constexpr ( MOVE_GAP ) {
							new ( m_pData + iIndex + i ) T( std::move( staged[i] ) );
						} else {
							new ( m_pData + iIndex + i ) T( staged[i] );
						}
					}
					for ( uint32_t i = 0; i < nOverwrite; ++i ) {
						if constexpr ( MOVE_GAP ) {
							m_pData[iIndex + i] = std::move( staged[i] );
						} else {
							m_pData[iIndex + i] = staged[i];
						}
					}
					set_size( nRequired );
					return true;
				}
			}
		}

		if constexpr ( std::is_trivially_copyable<T>::value ) {
			if ( nRequired > capacity() && get_allocator() != nullptr && get_allocator()->pCapabilities != nullptr ) {
				const uintptr_t nSource = reinterpret_cast<uintptr_t>( pValues );
				const uintptr_t nBegin = reinterpret_cast<uintptr_t>( m_pData );
				if ( nSource >= nBegin && nSource - nBegin < size_t( size() ) * sizeof( T ) ) {
					const size_t nOffset = nSource - nBegin;
					if ( nOffset % sizeof( T ) != 0 || nCount > size() - nOffset / sizeof( T ) ) {
						return false;
					}
				}
				uint32_t nGrowth = 0;
				const bool eGrowth = SIRRawStorage::calculateGrowthForPolicy( capacity(), nRequired, GrowthPolicy, &nGrowth );
				if ( !eGrowth ) {
					return eGrowth;
				}
				if ( SIRAppendOps::try_expand_storage( get_allocator(), m_pData, capacity(), nGrowth ) ) {
					set_capacity( nGrowth );
				}
			}
		}

		// Trivial values admit a nonthrowing insertion without replacing the storage.
		// Account for sources within this vector before moving the trailing values.
		if constexpr ( std::is_trivially_copyable<T>::value ) {
			if ( nRequired <= capacity() ) {
				if ( !SIRContiguousOps::insert( m_pData, size(), iIndex, pValues, nCount ) ) {
					return false;
				}

				set_size( nRequired );
				return true;
			}
		}

		uint32_t nTarget = capacity();
		if ( nRequired > nTarget ) {
			const bool eResult = SIRRawStorage::calculateGrowthForPolicy( nTarget, nRequired, GrowthPolicy, &nTarget );
			if ( !eResult ) {
				return eResult;
			}
		}
		if constexpr ( std::is_trivially_copyable<T>::value ) {
			// Transactional growth: the old storage stays valid for aliased input.
			// Construct the replacement in three contiguous, nonoverlapping runs.
			if ( m_pData != nullptr ) {
				const uintptr_t nSource = reinterpret_cast<uintptr_t>( pValues );
				const uintptr_t nBegin = reinterpret_cast<uintptr_t>( m_pData );
				if ( nSource >= nBegin && nSource - nBegin < static_cast<size_t>( size() ) * sizeof( T ) ) {
					const size_t nOffset = nSource - nBegin;
					if ( nOffset % sizeof( T ) != 0 || nCount > size() - nOffset / sizeof( T ) ) {
						return false;
					}
				}
			}

			size_t nBytes = 0;
			if ( !SIRArithmeticOps::checkedMultiply( nTarget, sizeof( T ), &nBytes ) ) {
				return false;
			}

			void *pStorage = nullptr;
			const bool eAllocation = SIRRawStorage::tryAllocate( get_allocator(), nBytes, alignof( T ), &pStorage );
			if ( !eAllocation ) {
				return eAllocation;
			}

			T *pNew = static_cast<T *>( pStorage );
			const uint32_t nTail = size() - iIndex;
			if ( iIndex != 0 ) {
				memcpy( pNew, m_pData, static_cast<size_t>( iIndex ) * sizeof( T ) );
			}
			memcpy( pNew + iIndex, pValues, static_cast<size_t>( nCount ) * sizeof( T ) );
			if ( nTail != 0 ) {
				memcpy( pNew + iIndex + nCount, m_pData + iIndex, static_cast<size_t>( nTail ) * sizeof( T ) );
			}

			SIRRawStorage::deallocate( get_allocator(), m_pData, static_cast<size_t>( capacity() ) * sizeof( T ), alignof( T ) );
			m_pData = pNew;
			set_size( nRequired );
			set_capacity( nTarget );
			return true;
		}

		SIRVector<T, GrowthPolicy> replacement( get_allocator() );
		bool eResult = replacement.reserve( nTarget );
		if ( !eResult ) {
			return eResult;
		}
		if constexpr ( std::is_nothrow_copy_constructible<T>::value ) {
			if ( iIndex != 0 ) {
				SIRLifetimeOps<T>::copy_construct_range( replacement.m_pData, m_pData, iIndex );
			}
			SIRLifetimeOps<T>::copy_construct_range( replacement.m_pData + iIndex, pValues, nCount );
			const uint32_t nTail = size() - iIndex;
			if ( nTail != 0 ) {
				SIRLifetimeOps<T>::copy_construct_range( replacement.m_pData + iIndex + nCount, m_pData + iIndex, nTail );
			}
			replacement.set_size( nRequired );
			*this = std::move( replacement );
			return true;
		}

		for ( uint32_t i = 0; i < iIndex; ++i ) {
			eResult = replacement.emplace_back( m_pData[i] );
			if ( !eResult ) {
				return eResult;
			}
		}
		for ( uint32_t i = 0; i < nCount; ++i ) {
			eResult = replacement.emplace_back( pValues[i] );
			if ( !eResult ) {
				return eResult;
			}
		}
		for ( uint32_t i = iIndex; i < size(); ++i ) {
			eResult = replacement.emplace_back( m_pData[i] );
			if ( !eResult ) {
				return eResult;
			}
		}
		*this = std::move( replacement );
		return true;
	}
	friend class SIRVectorAppendWriter<T, GrowthPolicy>;
	friend class SIRStack<T>;
	template <typename>
	friend class SIRRadixTrie;

	// Only the trie may rebind a descriptor after transferring its entire pool.
	void rebind_transferred_pool( const SIRContainerAllocator *pPrevious, const SIRContainerAllocator *pReplacement ) noexcept
	{
		SIR_CHECK( get_allocator() == pPrevious && !is_append_borrowed() );
		m_nAllocatorAndBorrow = reinterpret_cast<uintptr_t>( pReplacement );
	}
	template <typename, uint32_t>
	friend class SIRWindowVector;

	bool pop_into( T *pOutput ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( is_append_borrowed() ), false );
		SIR_CONTAINER_REQUIRE( !( m_pEnd == m_pData ), false );
		*pOutput = std::move( *( m_pEnd - 1 ) );
		SIRAppendOps::pop_cursor( m_pEnd );
		return true;
	}

	T *m_pData;
	T *m_pEnd;
	T *m_pLimit;
	static_assert( alignof( SIRContainerAllocator ) >= 2, "Tagged allocator descriptor requires alignment" );
	uintptr_t m_nAllocatorAndBorrow;

	constexpr bool is_append_borrowed( void ) const noexcept
	{
		return ( m_nAllocatorAndBorrow & uintptr_t( 1 ) ) != 0;
	}

	constexpr void set_append_borrowed( bool bBorrowed ) noexcept
	{
		m_nAllocatorAndBorrow = ( m_nAllocatorAndBorrow & ~uintptr_t( 1 ) ) | uintptr_t( bBorrowed );
	}

	constexpr void set_size( uint32_t nSize ) noexcept
	{
		m_pEnd = nSize == 0 ? m_pData : m_pData + nSize;
	}

	constexpr void set_capacity( uint32_t nCapacity ) noexcept
	{
		m_pLimit = nCapacity == 0 ? m_pData : m_pData + nCapacity;
	}

	bool replace_storage( uint32_t nCapacity )
	{
		const SIRAppendOps::GrowthState<T> state{ m_pData, size(), capacity(), true };
		return SIRAppendOps::publish_growth( SIRAppendOps::relocate_storage( state, get_allocator(), nCapacity ), m_pData, m_pEnd, m_pLimit );
	}

	// Keep the scalar value in the calling convention's argument register.
	SIR_NOINLINE bool grow_scalar( T value )
	{
		const SIRAppendOps::GrowthState<T> state{ m_pData, size(), capacity(), true };
		const SIRAppendOps::GrowthResult<T> result = SIRAppendOps::grow<T, GrowthPolicy>( state, get_allocator(), value );
		return SIRAppendOps::publish_growth( result, m_pData, m_pEnd, m_pLimit );
	}

	template <typename... Args>
	SIR_NOINLINE bool grow_and_emplace( Args&&...args )
	{
		const SIRAppendOps::GrowthState<T> state{ m_pData, size(), capacity(), true };
		const SIRAppendOps::GrowthResult<T> result = SIRAppendOps::grow<T, GrowthPolicy>( state, get_allocator(), std::forward<Args>( args )... );
		return SIRAppendOps::publish_growth( result, m_pData, m_pEnd, m_pLimit );
	}
};

// Throughput and space variants share one vector implementation and layout.
template <typename T>
using SIRFastVector = SIRVector<T>;

template <typename T>
using SIRCompactVector = SIRVector<T, SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_ONE_AND_HALF>;

// Opt-in contiguous window for trivial elements. Both ends may move;
// mutations can invalidate pointers before the insertion or erasure point.
template <typename T, uint32_t WINDOW_THRESHOLD = 0>
class SIRWindowVector
{
	static_assert( std::is_trivially_copyable<T>::value && std::is_trivially_default_constructible<T>::value, "Window storage requires trivial values" );
	static_assert( std::is_nothrow_copy_assignable<T>::value, "Window storage requires nothrow assignment" );

public:
	using value_type = T;
	using size_type = uint32_t;
	using difference_type = ptrdiff_t;
	using reference = T&;
	using const_reference = const T&;
	using pointer = T *;
	using const_pointer = const T *;
	using iterator = T *;
	using const_iterator = const T *;
	using reverse_iterator = std::reverse_iterator<iterator>;
	using const_reverse_iterator = std::reverse_iterator<const_iterator>;

	explicit SIRWindowVector( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_storage( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = SIRLifetimeCopyTraits<T>::CAN_COPY;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRWindowVector, CAN_FALLIBLE_COPY>::Type;

	SIRWindowVector( CopyArgument rOther )
		: SIRWindowVector( rOther.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRWindowVector( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRWindowVector( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRWindowVector& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRWindowVector *pDestination, const SIRWindowVector& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRWindowVector( rSource.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRWindowVector();
		return false;
	}

	~SIRWindowVector( void ) noexcept = default;

	bool try_copy_from( const SIRWindowVector& rOther ) noexcept
	{
		if ( this == &rOther ) {
			return true;
		}
		SIRVector<T> replacement( get_allocator() );
		if ( !replacement.assign( rOther.data(), rOther.size() ) ) {
			return false;
		}
		*this = std::move( replacement );
		return true;
	}

	SIRWindowVector( SIRWindowVector&& rOther ) noexcept
		: m_storage( std::move( rOther.m_storage ) ),
		  m_pBegin( rOther.m_pBegin ),
		  m_pEnd( rOther.m_pEnd )
	{
		rOther.m_pBegin = nullptr;
		rOther.m_pEnd = nullptr;
	}

	SIRWindowVector& operator=( SIRWindowVector&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_storage = std::move( rOther.m_storage );
			m_pBegin = rOther.m_pBegin;
			m_pEnd = rOther.m_pEnd;
			rOther.m_pBegin = nullptr;
			rOther.m_pEnd = nullptr;
		}
		return *this;
	}

	SIRWindowVector& operator=( SIRVector<T>&& rOther ) noexcept
	{
		m_storage = std::move( rOther );
		m_pBegin = m_storage.data();
		m_pEnd = m_storage.end();
		return *this;
	}

	uint32_t size( void ) const noexcept
	{
		return distance( m_pBegin, m_pEnd );
	}

	constexpr bool empty( void ) const noexcept
	{
		return m_pBegin == m_pEnd;
	}

	constexpr T *data( void ) noexcept
	{
		return m_pBegin;
	}

	constexpr const T *data( void ) const noexcept
	{
		return m_pBegin;
	}

	T& operator[]( uint32_t iIndex ) noexcept
	{
		return m_pBegin[iIndex];
	}

	T& at( uint32_t iIndex )
	{
		if ( !( iIndex < size() ) ) {
			SIR_ASSERT( iIndex < size() && "SIRWindowVector::at: index out of range" );
			std::abort();
		}
		return ( *this )[iIndex];
	}

	const T& operator[]( uint32_t iIndex ) const noexcept
	{
		return m_pBegin[iIndex];
	}

	const T& at( uint32_t iIndex ) const
	{
		if ( !( iIndex < size() ) ) {
			SIR_ASSERT( iIndex < size() && "SIRWindowVector::at: index out of range" );
			std::abort();
		}
		return ( *this )[iIndex];
	}

	bool try_at( uint32_t iIndex, T *& rpValue ) noexcept
	{
		rpValue = iIndex < size() ? m_pBegin + iIndex : nullptr;
		return rpValue != nullptr;
	}

	bool try_at( uint32_t iIndex, const T *& rpValue ) const noexcept
	{
		rpValue = iIndex < size() ? m_pBegin + iIndex : nullptr;
		return rpValue != nullptr;
	}

	const SIRContainerAllocator *get_allocator( void ) const noexcept
	{
		return m_storage.get_allocator();
	}

	uint32_t capacity( void ) const noexcept
	{
		return distance( m_pBegin, m_storage.end() );
	}

	uint32_t backing_capacity( void ) const noexcept
	{
		return m_storage.capacity();
	}

	constexpr T *begin( void ) noexcept
	{
		return m_pBegin;
	}

	constexpr const T *begin( void ) const noexcept
	{
		return m_pBegin;
	}

	constexpr T *end( void ) noexcept
	{
		return m_pEnd;
	}

	constexpr const T *end( void ) const noexcept
	{
		return m_pEnd;
	}

	constexpr reverse_iterator rbegin( void ) noexcept
	{
		return reverse_iterator( end() );
	}

	constexpr reverse_iterator rend( void ) noexcept
	{
		return reverse_iterator( begin() );
	}

	constexpr const_reverse_iterator rbegin( void ) const noexcept
	{
		return const_reverse_iterator( end() );
	}

	constexpr const_reverse_iterator rend( void ) const noexcept
	{
		return const_reverse_iterator( begin() );
	}

	constexpr const_iterator cbegin( void ) const noexcept
	{
		return begin();
	}

	constexpr const_iterator cend( void ) const noexcept
	{
		return end();
	}

	constexpr const_reverse_iterator crbegin( void ) const noexcept
	{
		return rbegin();
	}

	constexpr const_reverse_iterator crend( void ) const noexcept
	{
		return rend();
	}

	bool reserve( uint32_t nCapacity )
	{
		if ( nCapacity <= distance( m_pBegin, m_storage.end() ) ) {
			return true;
		}
		uint32_t nExtent = m_storage.size();
		if ( nExtent < nCapacity ) {
			nExtent = nCapacity;
			if ( nCapacity > WINDOW_THRESHOLD && nCapacity <= UINT32_MAX - nCapacity / 2 ) {
				nExtent += nCapacity / 2;
			}
		}
		const bool eResult = relocate_window( nExtent, ( nExtent - nCapacity ) / 2 );
		if ( !eResult && nExtent > nCapacity ) {
			return relocate_window( nCapacity, 0 );
		}
		return eResult;
	}

	template <typename... Args>
	bool emplace_back( Args&&...args )
	{
		const T staged( std::forward<Args>( args )... );
		if ( m_pEnd == m_storage.end() ) {
			const bool eResult = make_room( 1, false );
			if ( !eResult ) {
				return eResult;
			}
		}
		*m_pEnd++ = staged;
		return true;
	}

	bool push_back( const T& value )
	{
		return emplace_back( value );
	}

	bool insert( uint32_t iIndex, const T& value )
	{
		const uint32_t nLive = size();
		if ( iIndex > nLive ) {
			return false;
		}
		const T staged = value;
		const uint32_t nTail = nLive - iIndex;
		bool bFront = nLive >= WINDOW_THRESHOLD && iIndex < nTail;
		if ( bFront ? m_pBegin == m_storage.data() : m_pEnd == m_storage.end() ) {
			const bool eResult = make_room_for_insert( iIndex, nTail, 1, bFront );
			if ( !eResult ) {
				return eResult;
			}
		}
		if ( bFront ) {
			if ( iIndex != 0 ) {
				memmove( m_pBegin - 1, m_pBegin, size_t( iIndex ) * sizeof( T ) );
			}
			--m_pBegin;
		} else {
			if ( nTail != 0 ) {
				memmove( m_pBegin + iIndex + 1, m_pBegin + iIndex, size_t( nTail ) * sizeof( T ) );
			}
			++m_pEnd;
		}
		m_pBegin[iIndex] = staged;
		return true;
	}

	bool insert_range( uint32_t iIndex, const T *pValues, uint32_t nCount )
	{
		const uint32_t nLive = size();
		if ( iIndex > nLive ) {
			return false;
		}
		if ( nCount == 0 ) {
			return true;
		}
		if ( pValues == nullptr ) {
			return false;
		}
		if ( nCount == 1 ) {
			return insert( iIndex, *pValues );
		}
		if ( nCount > UINT32_MAX - nLive || nCount > SIZE_MAX / sizeof( T ) ) {
			return false;
		}
		const uintptr_t nBegin = reinterpret_cast<uintptr_t>( m_storage.data() );
		const uintptr_t nSource = reinterpret_cast<uintptr_t>( pValues );
		const size_t nBytes = size_t( nCount ) * sizeof( T );
		// Multi-element borrowed ranges must be disjoint from window storage.
		if ( m_storage.data() != nullptr ) {
			const bool bOverlap = nSource >= nBegin ? nSource - nBegin < size_t( m_storage.size() ) * sizeof( T ) : nBegin - nSource < nBytes;
			if ( bOverlap ) {
				return false;
			}
		}
		const uint32_t nTail = nLive - iIndex;
		bool bFront = nLive >= WINDOW_THRESHOLD && iIndex < nTail;
		const uint32_t nFree = bFront ? distance( m_storage.data(), m_pBegin ) : distance( m_pEnd, m_storage.end() );
		if ( nCount > nFree ) {
			const bool eResult = make_room_for_insert( iIndex, nTail, nCount, bFront );
			if ( !eResult ) {
				return eResult;
			}
		}
		if ( bFront ) {
			if ( iIndex != 0 ) {
				memmove( m_pBegin - nCount, m_pBegin, size_t( iIndex ) * sizeof( T ) );
			}
			m_pBegin -= nCount;
		} else {
			if ( nTail != 0 ) {
				memmove( m_pBegin + iIndex + nCount, m_pBegin + iIndex, size_t( nTail ) * sizeof( T ) );
			}
			m_pEnd += nCount;
		}
		memcpy( m_pBegin + iIndex, pValues, nBytes );
		return true;
	}

	bool try_erase_ordered( uint32_t iIndex ) noexcept
	{
		return erase_range( iIndex, 1 );
	}

	bool erase_range( uint32_t iIndex, uint32_t nCount ) noexcept
	{
		const uint32_t nLive = size();
		if ( iIndex > nLive || nCount > nLive - iIndex ) {
			return false;
		}
		if ( nCount == 0 ) {
			return true;
		}
		const uint32_t nTail = nLive - iIndex - nCount;
		if ( nLive >= WINDOW_THRESHOLD && iIndex < nTail ) {
			if ( iIndex != 0 ) {
				memmove( m_pBegin + nCount, m_pBegin, size_t( iIndex ) * sizeof( T ) );
			}
			m_pBegin += nCount;
		} else {
			if ( nTail != 0 ) {
				memmove( m_pBegin + iIndex, m_pBegin + iIndex + nCount, size_t( nTail ) * sizeof( T ) );
			}
			m_pEnd -= nCount;
		}
		return true;
	}

	bool append_range( const T *pValues, uint32_t nCount )
	{
		return insert_range( size(), pValues, nCount );
	}

	void clear( void ) noexcept
	{
		m_pBegin = m_storage.data();
		m_pEnd = m_pBegin;
	}

private:
	template <typename, typename, bool>
	friend class SIRSortedVectorSet;

	// The sorted set validates ordering and uniqueness before this call.
	// If the incoming range aliases backing storage, use its staged merge.
	bool can_merge_disjoint( const T *pValues, uint32_t nCount ) const noexcept
	{
		return !SIRMemoryOps::rangesOverlap( m_storage.data(), size_t( m_storage.size() ) * sizeof( T ), pValues, size_t( nCount ) * sizeof( T ) );
	}

	bool merge_disjoint( const T *pValues, uint32_t nCount )
	{
		const uint32_t nOld = size();
		const uint32_t nTotal = nOld + nCount;
		const bool eResult = reserve( nTotal );
		if ( !eResult ) {
			return eResult;
		}
		uint32_t iOld = nOld;
		uint32_t iNew = nCount;
		uint32_t iWrite = nTotal;
		if ( nCount <= nOld / 8 ) {
			// Sparse incoming runs: locate the next boundary, then move the
			// entire surviving suffix instead of assigning each element.
			while ( iNew != 0 && iOld != 0 ) {
				const T nKey = pValues[--iNew];
				uint32_t iFirst = 0;
				uint32_t iLast = iOld;
				while ( iFirst < iLast ) {
					const uint32_t iMiddle = iFirst + ( iLast - iFirst ) / 2;
					if ( m_pBegin[iMiddle] < nKey ) {
						iFirst = iMiddle + 1;
					} else {
						iLast = iMiddle;
					}
				}
				const uint32_t nMove = iOld - iFirst;
				iWrite -= nMove;
				if ( nMove != 0 ) {
					memmove( m_pBegin + iWrite, m_pBegin + iFirst, size_t( nMove ) * sizeof( T ) );
				}
				m_pBegin[--iWrite] = nKey;
				iOld = iFirst;
			}
		} else {
			while ( iNew != 0 && iOld != 0 ) {
				if ( pValues[iNew - 1] < m_pBegin[iOld - 1] ) {
					m_pBegin[--iWrite] = m_pBegin[--iOld];
				} else {
					m_pBegin[--iWrite] = pValues[--iNew];
				}
			}
		}
		if ( iNew != 0 ) {
			memcpy( m_pBegin, pValues, size_t( iNew ) * sizeof( T ) );
		}
		m_pEnd = m_pBegin + nTotal;
		return true;
	}

	static uint32_t distance( const T *pFirst, const T *pLast ) noexcept
	{
		return static_cast<uint32_t>( ( reinterpret_cast<uintptr_t>( pLast ) - reinterpret_cast<uintptr_t>( pFirst ) ) / sizeof( T ) );
	}

	// Called only when the preferred side lacks slack. Avoid charging every
	// successful short-side insertion for checks of the opposite boundary.
	SIR_NOINLINE bool make_room_for_insert( uint32_t nPrefix, uint32_t nTail, uint32_t nCount, bool& rbFront )
	{
		const uint32_t nLive = nPrefix + nTail;
		const uint32_t nShort = rbFront ? nPrefix : nTail;
		if ( nLive >= WINDOW_THRESHOLD && nShort != 0 && nShort >= nLive - nLive / 2 - nLive / 16 ) {
			const uint32_t nOtherFree = rbFront ? distance( m_pEnd, m_storage.end() ) : distance( m_storage.data(), m_pBegin );
			if ( nOtherFree >= nCount ) {
				rbFront = !rbFront;
				return true;
			}
		}
		return make_room( nCount, rbFront );
	}

	SIR_NOINLINE bool relocate_window( uint32_t nExtent, uint32_t iNew )
	{
		const uint32_t nLive = size();
		if ( nExtent > m_storage.size() ) {
			const uint32_t nOldExtent = m_storage.size();
			if ( nExtent <= m_storage.capacity() || SIRAppendOps::try_expand_storage( get_allocator(), m_storage.data(), m_storage.capacity(), nExtent ) ) {
				if ( nExtent > m_storage.capacity() ) {
					m_storage.set_capacity( nExtent );
				}
				SIRLifetimeOps<T>::default_construct_range( m_storage.data() + nOldExtent, nExtent - nOldExtent );
				m_storage.set_size( nExtent );
				if ( nLive != 0 ) {
					memmove( m_storage.data() + iNew, data(), size_t( nLive ) * sizeof( T ) );
				}
				m_pBegin = m_storage.data() + iNew;
				m_pEnd = m_pBegin + nLive;
				return true;
			}
			SIRVector<T> replacement( get_allocator() );
			bool eResult = replacement.reserve( nExtent );
			if ( !eResult ) {
				return eResult;
			}
			SIRLifetimeOps<T>::default_construct_range( replacement.data(), nExtent );
			replacement.set_size( nExtent );
			if ( nLive != 0 ) {
				memcpy( replacement.data() + iNew, data(), size_t( nLive ) * sizeof( T ) );
			}
			m_storage = std::move( replacement );
		} else if ( nLive != 0 ) {
			memmove( m_storage.data() + iNew, data(), size_t( nLive ) * sizeof( T ) );
		}
		m_pBegin = m_storage.data() + iNew;
		m_pEnd = m_pBegin + nLive;
		return true;
	}

	// Recenter only if at least one quarter of the extent is slack. Otherwise grow.
	SIR_NOINLINE bool make_room( uint32_t nCount, bool bFront )
	{
		const uint32_t nLive = size();
		if ( nCount > UINT32_MAX - nLive ) {
			return false;
		}
		const uint32_t nRequired = nLive + nCount;
		uint32_t nExtent = m_storage.size();
		if ( nExtent < nRequired || ( nRequired > WINDOW_THRESHOLD && nExtent - nRequired < nExtent / 4 && nExtent != UINT32_MAX ) ) {
			const SIRContainerGrowthPolicy ePolicy = nRequired <= WINDOW_THRESHOLD ? SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_DOUBLE
																				   : SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_ONE_AND_HALF;
			const bool eGrowth = SIRRawStorage::calculateGrowthForPolicy( nExtent, nRequired, ePolicy, &nExtent );
			if ( !eGrowth ) {
				if ( m_storage.size() < nRequired ) {
					return eGrowth;
				}
				nExtent = m_storage.size();
			}
		}
		const uint32_t iNew = nRequired <= WINDOW_THRESHOLD ? 0 : ( nExtent - nRequired ) / 2 + ( bFront ? nCount : 0 );
		const bool eResult = relocate_window( nExtent, iNew );
		if ( !eResult && nRequired <= m_storage.size() ) {
			const uint32_t iFallback = ( m_storage.size() - nRequired ) / 2 + ( bFront ? nCount : 0 );
			return relocate_window( m_storage.size(), iFallback );
		}
		return eResult;
	}

	SIRVector<T> m_storage;
	T *m_pBegin = nullptr;
	T *m_pEnd = nullptr;
};

template <typename T>
using SIRSortedWindowStorage = SIRWindowVector<T, 512>;

#endif // __SIR_VECTOR_H__
