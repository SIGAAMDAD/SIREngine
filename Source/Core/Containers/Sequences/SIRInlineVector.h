// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_INLINEVECTOR_H__
#define __SIR_INLINEVECTOR_H__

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

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Containers/Views/SIRReadOnlyVectorView.h>
#include <Core/Containers/Views/SIRWriteOnlyVectorView.h>

#include <assert.h>
#include <string.h>
#include <type_traits>
#include <utility>

template <typename T, auto nExtent>
class SIRInlineVectorAppendWriter;

template <typename T, auto nExtent>
class SIRInlineVector : public SIRVectorAccess<SIRInlineVector<T, nExtent>, T>
{
	static constexpr uint32_t N = SIRTemplateExtent<nExtent>::template as<uint32_t>();

public:
	using Access = SIRVectorAccess<SIRInlineVector<T, nExtent>, T>;
	using Access::begin;
	using Access::empty;

	using Access::try_at;
	using Access::try_back;
	using Access::try_front;
	using typename Access::size_type;

	T *end( void ) noexcept
	{
		return data() == nullptr ? nullptr : data() + size();
	}

	const T *end( void ) const noexcept
	{
		return data() == nullptr ? nullptr : data() + size();
	}

	explicit SIRInlineVector( void ) noexcept
		: SIRInlineVector( nullptr )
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

	SIRInlineVector( const SIRInlineVector& ) = delete;
	SIRInlineVector& operator=( const SIRInlineVector& ) = delete;
	SIRInlineVector( SIRInlineVector&& ) = delete;
	SIRInlineVector& operator=( SIRInlineVector&& ) = delete;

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

	T *data( void ) noexcept
	{
		return m_pData;
	}

	const T *data( void ) const noexcept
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
	bool try_reserve_extended( uint32_t nCapacity, const SIRContainerAllocatorCapabilities *pCapabilities )
	{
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
	bool try_insert_at_indices( const uint32_t *pIndices, const T *pValues, uint32_t nCount )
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
				m_pLimit
			);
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
		SIR_ASSERT( bReady );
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
	bool try_resize_for_overwrite( uint32_t nSize )
	{
		static_assert(
			std::is_trivially_default_constructible<T>::value && std::is_trivially_destructible<T>::value,
			"Uninitialized growth is restricted to trivial element types"
		);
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
