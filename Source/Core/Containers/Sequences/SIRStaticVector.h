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

#ifndef __SIR_STATICVECTOR_H__
#define __SIR_STATICVECTOR_H__

#include <Core/SIRPCH.h>


// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdlib>
#include <Core/Base/SIRAssertCore.h>

#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/Containers/Views/SIRReadOnlyVectorView.h>
#include <iterator>


#include <Core/Base/SIRIndexViewOps.h>
#include <stddef.h>


#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Containers/Views/SIRWriteOnlyVectorView.h>
#include <assert.h>
#include <utility>
#include <Core/Containers/Detail/SIRContiguousOps.h>
#include <Core/Containers/Detail/SIRLifetimeOps.h>
#include <Core/Containers/Detail/SIRAppendOps.h>

template <typename T, auto nExtent>
class SIRStaticVector
{
	static constexpr uint32_t N = SIRTemplateExtent<nExtent>::template as<uint32_t>();
	static constexpr bool COMPACT_END = N <= 32 && std::is_trivially_copyable<T>::value;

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

	explicit SIRStaticVector( void ) noexcept = default;

	~SIRStaticVector() noexcept
	{
		clear();
	}

	static constexpr bool CAN_FALLIBLE_COPY = SIRLifetimeCopyTraits<T>::CAN_COPY && SIRLifetimeOps<T>::CAN_RELOCATE;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRStaticVector, CAN_FALLIBLE_COPY>::Type;

	SIRStaticVector( CopyArgument rOther )
		: SIRStaticVector()
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRStaticVector& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRStaticVector *pDestination, const SIRStaticVector& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRStaticVector();
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRStaticVector();
		return false;
	}

	SIRStaticVector( SIRStaticVector&& rOther ) noexcept
	{
		move_from( rOther );
	}

	SIRStaticVector& operator=( SIRStaticVector&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			clear();
			move_from( rOther );
		}
		return *this;
	}

	bool try_copy_from( const SIRStaticVector& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Element does not support recoverable copy" );
		if ( this == &rOther ) {
			return true;
		}
		SIRStaticVector replacement;
		for ( uint32_t i = 0; i < rOther.size(); ++i ) {
			T *pEnd = replacement.end_cursor();
			if ( !SIRLifetimeCopyTraits<T>::try_construct( pEnd, rOther[i] ) ) {
				return false;
			}
			replacement.set_end( pEnd + 1 );
		}
		*this = std::move( replacement );
		return true;
	}



	bool empty() const noexcept
	{
		return begin() == end();
	}

	T *begin() noexcept
	{
		return data();
	}

	const T *begin() const noexcept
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
		SIR_ASSERT( ( iIndex < size() ) && "SIRStaticVector::operator[]: iIndex < size()" );
		return data()[iIndex];
	}

	T& at( uint32_t iIndex )
	{
		if ( !( iIndex < size() ) ) {
			SIR_ASSERT( iIndex < size() && "SIRStaticVector::at: index out of range" );
			std::abort();
		}
		return ( *this )[iIndex];
	}

	const T& operator[]( uint32_t iIndex ) const
	{
		SIR_ASSERT( ( iIndex < size() ) && "SIRStaticVector::operator[]: iIndex < size()" );
		return data()[iIndex];
	}

	const T& at( uint32_t iIndex ) const
	{
		if ( !( iIndex < size() ) ) {
			SIR_ASSERT( iIndex < size() && "SIRStaticVector::at: index out of range" );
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
		SIR_ASSERT( ( !empty() ) && "SIRStaticVector::front: !empty()" );
		return *data();
	}

	T& back( void )
	{
		SIR_ASSERT( ( !empty() ) && "SIRStaticVector::back: !empty()" );
		return data()[size() - 1];
	}

	const T& front( void ) const
	{
		SIR_ASSERT( ( !empty() ) && "SIRStaticVector::front: !empty()" );
		return *data();
	}

	const T& back( void ) const
	{
		SIR_ASSERT( ( !empty() ) && "SIRStaticVector::back: !empty()" );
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

	const T *cbegin( void ) const noexcept
	{
		return begin();
	}

	const T *cend( void ) const noexcept
	{
		return end();
	}

	T *end( void ) noexcept
	{
		return end_cursor();
	}

	const T *end( void ) const noexcept
	{
		return end_cursor();
	}

	bool resize( uint32_t nSize )
	{
		if ( nSize > N ) {
			return false;
		}
		T *pEnd = end_cursor();
		SIRLifetimeOps<T>::resize_within_capacity( data(), pEnd, size(), nSize );
		set_end( pEnd );
		return true;
	}

	SIRWriteOnlyVectorView<T> write_only_view( void ) noexcept
	{
		return { data(), size() };
	}

	constexpr uint32_t size( void ) const noexcept
	{
		if constexpr ( COMPACT_END ) {
			return m_end;
		} else {
			return static_cast<uint32_t>( ( reinterpret_cast<uintptr_t>( m_end ) - reinterpret_cast<uintptr_t>( m_szStorage ) ) / sizeof( T ) );
		}
	}

	constexpr uint32_t capacity( void ) const noexcept
	{
		return N;
	}

	T *data( void ) noexcept
	{
		return slot( 0 );
	}

	const T *data( void ) const noexcept
	{
		return slot( 0 );
	}

	constexpr bool reserve( uint32_t nCapacity ) noexcept
	{
		return nCapacity <= N ? true : false;
	}

	template <typename... Args>
	SIR_FORCEINLINE bool emplace_back( Args&&...args )
	{
		if constexpr ( COMPACT_END ) {
			SIR_CONTAINER_REQUIRE( !( m_end == N ), false );
			T *pEnd = slot( m_end );
			SIRAppendOps::append_cursor( pEnd, std::forward<Args>( args )... );
			++m_end;
		} else {
			SIR_CONTAINER_REQUIRE( !( m_end == slot( N ) ), false );
			SIRAppendOps::append_cursor( m_end, std::forward<Args>( args )... );
		}
		return true;
	}

	bool push_back( const T& value )
	{
		return emplace_back( value );
	}

	bool push_back( T&& value )
	{
		return emplace_back( std::move( value ) );
	}

	bool append_range( const T *pValues, uint32_t nCount )
	{
		SIR_CONTAINER_REQUIRE( !( nCount != 0 && pValues == nullptr ), false );
		if ( nCount > N - size() ) {
			return false;
		}
		if ( nCount == 0 ) {
			return true;
		}
		if constexpr ( std::is_trivially_copyable<T>::value && std::is_trivially_copy_constructible<T>::value ) {
			SIRMemoryOps::moveBytes( end_cursor(), pValues, static_cast<size_t>( nCount ) * sizeof( T ) );
		} else {
			SIRLifetimeOps<T>::construct_copy_range( end_cursor(), pValues, nCount );
		}
		set_end( end_cursor() + nCount );

		return true;
	}

	bool insert_at_iterator( const_iterator position, const T& rValue )
	{
		const uintptr_t nFirst = reinterpret_cast<uintptr_t>( data() );
		const uintptr_t nPosition = reinterpret_cast<uintptr_t>( position );
		const uintptr_t nLast = reinterpret_cast<uintptr_t>( end() );
		if ( nPosition < nFirst || nPosition > nLast || ( nPosition - nFirst ) % sizeof( T ) != 0 ) {
			SIR_ASSERT( false && "SIRStaticVector::insert_at_iterator: invalid position" );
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
			SIR_ASSERT( false && "SIRStaticVector::erase_at_iterator: invalid position" );
			return false;
		}
		return try_erase_ordered( static_cast<uint32_t>( ( nPosition - nFirst ) / sizeof( T ) ) );
	}

	bool insert( uint32_t iIndex, const T& rValue )
	{
		static_assert( std::is_trivially_copyable<T>::value, "Single insertion requires trivial values" );
		SIR_CONTAINER_REQUIRE( !( iIndex > size() ), false );
		if constexpr ( sizeof( T ) <= 64 ) {
			T *pEnd = end_cursor();
			if ( pEnd != slot( N ) ) {
				SIRContiguousOps::insert_one( slot( iIndex ), pEnd, rValue );
				set_end( pEnd + 1 );
				return true;
			}
		}
		return insert_range( iIndex, &rValue, 1 );
	}

	// Fixed-storage batch insertion with one suffix shift.
	template <typename U = T>
	bool insert_range( uint32_t iIndex, const U *pValues, uint32_t nCount ) noexcept
	{
		static_assert( std::is_same<T, U>::value && std::is_trivially_copyable<T>::value, "Static batch insertion currently supports trivial T" );
		SIR_CONTAINER_REQUIRE( !( iIndex > size() || ( nCount != 0 && pValues == nullptr ) ), false );
		if ( nCount > N - size() ) {
			return false;
		}
		if ( nCount == 0 ) {
			return true;
		}
		if constexpr ( sizeof( T ) <= 64 ) {
			if ( nCount == 1 ) {
				T *pEnd = end_cursor();
				SIRContiguousOps::insert_one( slot( iIndex ), pEnd, *pValues );
				set_end( pEnd + 1 );
				return true;
			}
		}
		if ( !SIRContiguousOps::insert( data(), size(), iIndex, pValues, nCount ) ) {
			return false;
		}
		set_end( end_cursor() + nCount );
		return true;
	}

	// Erase a contiguous interval with one suffix move.
	// Batch positions refer to the original sequence; input is disjoint.
	bool try_insert_at_indices( const uint32_t *pIndices, const T *pValues, uint32_t nCount ) noexcept
	{
		const uint32_t nSize = size();
		const SIRSpan<const uint32_t> indices( pIndices, nCount );
		const bool eCheck = SIRContiguousOps::validate_indexed_insert( SIRSpan<const T>( data(), capacity() ), nSize, indices, pValues );
		if ( !eCheck || nCount == 0 ) {
			return eCheck;
		}
		if ( nCount > capacity() - nSize ) {
			return false;
		}
		SIRContiguousOps::insert_indexed( data(), nSize, indices, pValues );
		set_end( end_cursor() + nCount );
		return true;
	}

	bool try_erase_mask( const uint64_t *pMask, uint32_t nWords ) noexcept
	{
		T *pEnd = end_cursor();
		const bool eResult = SIRLifetimeOps<T>::template try_erase_mask<true>( data(), pEnd, pMask, nWords );
		set_end( pEnd );
		return eResult;
	}

	bool try_erase_indices( const uint32_t *pIndices, uint32_t nCount ) noexcept
	{
		T *pEnd = end_cursor();
		const bool eResult = SIRLifetimeOps<T>::template try_erase_indices<true>( data(), pEnd, pIndices, nCount );
		set_end( pEnd );
		return eResult;
	}

	bool erase_range( uint32_t iFirst, uint32_t nCount ) noexcept
	{
		T *pEnd = end_cursor();
		const bool eResult = SIRLifetimeOps<T>::template erase_range<true>( data(), pEnd, iFirst, nCount );
		set_end( pEnd );
		return eResult;
	}

	bool try_erase_ordered( uint32_t iIndex ) noexcept
	{
		T *pEnd = end_cursor();
		const bool eResult = SIRLifetimeOps<T>::try_erase_ordered( data(), pEnd, iIndex );
		set_end( pEnd );
		return eResult;
	}

	bool try_erase_swap( uint32_t iIndex ) noexcept
	{
		T *pEnd = end_cursor();
		const bool eResult = SIRLifetimeOps<T>::try_erase_swap( data(), pEnd, iIndex );
		set_end( pEnd );
		return eResult;
	}

	bool pop_back( void ) noexcept
	{
		T *pEnd = end_cursor();
		const bool eResult = SIRAppendOps::try_pop_cursor( data(), pEnd );
		set_end( pEnd );
		return eResult;
	}

	void clear( void ) noexcept
	{
		if constexpr ( !std::is_trivially_destructible<T>::value ) {
			T *pEnd = end_cursor();
			while ( pEnd != slot( 0 ) ) {
				--pEnd;
				set_end( pEnd );
				SIRLifetimeOps<T>::destroy_one( pEnd );
			}
		}
		set_end( slot( 0 ) );
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return { static_cast<uint64_t>( N * sizeof( T ) ), 0, 0, 0, static_cast<uint64_t>( size() * sizeof( T ) ) };
	}

private:
	alignas( T ) unsigned char m_szStorage[sizeof( T ) * ( N ? N : 1 )];

	void move_from( SIRStaticVector& rOther ) noexcept
	{
		static_assert( SIRLifetimeOps<T>::CAN_RELOCATE, "Fixed move requires non-failing relocation" );
		const uint32_t nSize = rOther.size();
		SIRLifetimeOps<T>::relocate( slot( 0 ), rOther.slot( 0 ), nSize );
		SIRLifetimeOps<T>::destroy_source_after_relocate( rOther.slot( 0 ), nSize );
		set_end( slot( nSize ) );
		rOther.set_end( rOther.slot( 0 ) );
	}
	using EndState = typename std::conditional<( COMPACT_END ), uint8_t, T *>::type;
	EndState m_end = initial_end();

	constexpr EndState initial_end( void ) noexcept
	{
		if constexpr ( COMPACT_END ) {
			return 0;
		} else {
			return slot( 0 );
		}
	}

	constexpr T *end_cursor( void ) noexcept
	{
		if constexpr ( COMPACT_END ) {
			return slot( m_end );
		} else {
			return m_end;
		}
	}

	constexpr const T *end_cursor( void ) const noexcept
	{
		if constexpr ( COMPACT_END ) {
			return slot( m_end );
		} else {
			return m_end;
		}
	}

	void set_end( T *pEnd ) noexcept
	{
		if constexpr ( COMPACT_END ) {
			m_end = static_cast<uint8_t>( ( reinterpret_cast<uintptr_t>( pEnd ) - reinterpret_cast<uintptr_t>( m_szStorage ) ) / sizeof( T ) );
		} else {
			m_end = pEnd;
		}
	}

	T *slot( uint32_t iIndex ) noexcept
	{
		return ( T * )( m_szStorage + static_cast<size_t>( iIndex * sizeof( T ) ) );
	}

	const T *slot( uint32_t iIndex ) const noexcept
	{
		return ( const T * )( m_szStorage + static_cast<size_t>( iIndex * sizeof( T ) ) );
	}
};

#endif // __SIR_STATICVECTOR_H__
