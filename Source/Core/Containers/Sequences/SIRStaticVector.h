// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_STATICVECTOR_H__
#define __SIR_STATICVECTOR_H__

#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/Containers/Detail/SIRSequenceOps.h>
#include <Core/Containers/Detail/SIRSequenceAccess.h>

#include <Core/SIRPCH.h>
#include <Core/Containers/Detail/SIRIndexViewOps.h>
#include <iterator>
#include <stddef.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Containers/Views/SIRReadOnlyVectorView.h>
#include <Core/Containers/Views/SIRWriteOnlyVectorView.h>
#include <assert.h>
#include <utility>

template <typename T, auto nExtent>
class SIRStaticVector : public SIRVectorAccess<SIRStaticVector<T, nExtent>, T>
{
	static constexpr uint32_t N = SIRTemplateExtent<nExtent>::template as<uint32_t>();
	static constexpr bool COMPACT_END = N <= 32 && std::is_trivially_copyable<T>::value;

public:
	using Access = SIRVectorAccess<SIRStaticVector<T, nExtent>, T>;
	using Access::begin;
	using Access::empty;

	using Access::try_at;
	using Access::try_back;
	using Access::try_front;
	using typename Access::size_type;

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

	explicit SIRStaticVector( void ) noexcept = default;

	~SIRStaticVector() noexcept
	{
		clear();
	}

	SIRStaticVector( const SIRStaticVector& ) = delete;
	SIRStaticVector& operator=( const SIRStaticVector& ) = delete;
	SIRStaticVector( SIRStaticVector&& ) = delete;
	SIRStaticVector& operator=( SIRStaticVector&& ) = delete;

	SIRWriteOnlyVectorView<T> write_only_view( void ) noexcept
	{
		return { data(), size() };
	}

	uint32_t size( void ) const noexcept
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

	bool reserve( uint32_t nCapacity ) noexcept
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
	bool try_insert_at_indices( const uint32_t *pIndices, const T *pValues, uint32_t nCount )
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
	static_assert( N > 0, "Fixed container requires positive capacity" );
	alignas( T ) unsigned char m_szStorage[sizeof( T ) * N];
	using EndState = typename std::conditional<( COMPACT_END ), uint8_t, T *>::type;
	EndState m_end = initial_end();

	EndState initial_end( void ) noexcept
	{
		if constexpr ( COMPACT_END ) {
			return 0;
		} else {
			return slot( 0 );
		}
	}

	T *end_cursor( void ) noexcept
	{
		if constexpr ( COMPACT_END ) {
			return slot( m_end );
		} else {
			return m_end;
		}
	}

	const T *end_cursor( void ) const noexcept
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
