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

#ifndef __SIR_PAGEDARRAY_H__
#define __SIR_PAGEDARRAY_H__

#include <Core/SIRPCH.h>


// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdlib>

#include <Core/Containers/Detail/SIRContainerValidation.h>


#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Base/SIRIndexViewOps.h>
#include <Core/Containers/Views/SIRIndexedContainerIterator.h>
#include <iterator>


#include <Core/Base/SIRAssertCore.h>

#include <Core/Containers/Sequences/SIRInlineVector.h>
#include <Core/Containers/Views/SIRReadOnlyVectorView.h>
#include <utility>
#include <Core/Containers/Detail/SIRLifetimeOps.h>
#include <Core/Containers/Detail/SIRSegmentedOps.h>

// Pages never relocate; an append may grow the pointer directory.
template <typename T, auto nPageElements = 256>
class SIRPagedArray
{
	static constexpr uint32_t PAGE_ELEMENTS = SIRTemplateExtent<nPageElements>::template as<uint32_t>();

public:
	using size_type = uint32_t;

	constexpr bool empty( void ) const noexcept
	{
		return size() == 0;
	}

	using value_type = T;
	using difference_type = ptrdiff_t;
	using reference = T&;
	using const_reference = const T&;
	using pointer = T *;
	using const_pointer = const T *;
	using iterator = SIRIndexedContainerIterator<SIRPagedArray<T, nPageElements>, false>;
	using const_iterator = SIRIndexedContainerIterator<SIRPagedArray<T, nPageElements>, true>;

	using reverse_iterator = std::reverse_iterator<iterator>;
	using const_reverse_iterator = std::reverse_iterator<const_iterator>;

	explicit SIRPagedArray( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_pages( pAllocator ),
		  m_pAllocator( pAllocator )
	{
	}

	~SIRPagedArray() noexcept
	{
		clear_and_release();
	}

	static constexpr bool CAN_FALLIBLE_COPY = SIRLifetimeCopyTraits<T>::CAN_COPY;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRPagedArray, CAN_FALLIBLE_COPY>::Type;

	SIRPagedArray( CopyArgument rOther )
		: SIRPagedArray( rOther.m_pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRPagedArray( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRPagedArray( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRPagedArray& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRPagedArray *pDestination, const SIRPagedArray& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRPagedArray( rSource.m_pAllocator );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRPagedArray();
		return false;
	}

	bool try_copy_from( const SIRPagedArray& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Element does not support recoverable copy" );
		if ( this == &rOther ) {
			return true;
		}
		SIRPagedArray replacement( m_pAllocator );
		for ( uint32_t i = 0; i < rOther.size(); ++i ) {
			const uint32_t iLane = SIRSegmentedOps::block_offset<PAGE_ELEMENTS>( i );
			if ( iLane == 0 && !replacement.ensure_append_page( i ) ) {
				return false;
			}
			if ( !SIRLifetimeCopyTraits<T>::try_construct( replacement.m_pActivePage + iLane, rOther[i] ) ) {
				return false;
			}
			++replacement.m_nSize;
		}
		*this = std::move( replacement );
		return true;
	}
	SIRPagedArray( SIRPagedArray&& rOther ) noexcept
		: SIRPagedArray( rOther.m_pAllocator )
	{
		*this = std::move( rOther );
	}

	SIRPagedArray& operator=( SIRPagedArray&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			clear_and_release();
			m_pages = std::move( rOther.m_pages );
			m_pAllocator = rOther.m_pAllocator;
			m_pActivePage = std::exchange( rOther.m_pActivePage, nullptr );
			m_nSize = std::exchange( rOther.m_nSize, 0u );
		}
		return *this;
	}



	constexpr iterator begin( void ) noexcept
	{
		return { this, 0 };
	}

	constexpr iterator end( void ) noexcept
	{
		return { this, size() };
	}

	constexpr const_iterator begin( void ) const noexcept
	{
		return { this, 0 };
	}

	constexpr const_iterator end( void ) const noexcept
	{
		return { this, size() };
	}

	constexpr const_iterator cbegin( void ) const noexcept
	{
		return begin();
	}

	constexpr const_iterator cend( void ) const noexcept
	{
		return end();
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

	constexpr T& operator[]( uint32_t iIndex )
	{
		SIR_ASSERT( ( iIndex < size() ) && "SIRPagedArray::operator[]: iIndex < size()" );
		return m_pages.data()[SIRSegmentedOps::block_index<PAGE_ELEMENTS>( iIndex )][SIRSegmentedOps::block_offset<PAGE_ELEMENTS>( iIndex )];
	}

	constexpr T& at( uint32_t iIndex )
	{
		if ( !( iIndex < size() ) ) {
			SIR_ASSERT( iIndex < size() && "SIRPagedArray::at: index out of range" );
			std::abort();
		}
		return ( *this )[iIndex];
	}

	constexpr const T& operator[]( uint32_t iIndex ) const
	{
		SIR_ASSERT( ( iIndex < size() ) && "SIRPagedArray::operator[]: iIndex < size()" );
		return m_pages.data()[SIRSegmentedOps::block_index<PAGE_ELEMENTS>( iIndex )][SIRSegmentedOps::block_offset<PAGE_ELEMENTS>( iIndex )];
	}

	constexpr const T& at( uint32_t iIndex ) const
	{
		if ( !( iIndex < size() ) ) {
			SIR_ASSERT( iIndex < size() && "SIRPagedArray::at: index out of range" );
			std::abort();
		}
		return ( *this )[iIndex];
	}

	constexpr bool try_front( T *& rpValue ) noexcept
	{
		return try_at( 0, rpValue );
	}

	constexpr bool try_back( T *& rpValue ) noexcept
	{
		return try_at( empty() ? size() : size() - 1, rpValue );
	}

	constexpr bool try_front( const T *& rpValue ) const noexcept
	{
		return try_at( 0, rpValue );
	}

	constexpr bool try_back( const T *& rpValue ) const noexcept
	{
		return try_at( empty() ? size() : size() - 1, rpValue );
	}

	constexpr T& front( void )
	{
		return at( 0 );
	}

	constexpr T& back( void )
	{
		return at( empty() ? size() : size() - 1 );
	}

	constexpr const T& front( void ) const
	{
		return at( 0 );
	}

	constexpr const T& back( void ) const
	{
		return at( empty() ? size() : size() - 1 );
	}

	bool push_back( const T& rValue )
	{
		return emplace_back( rValue );
	}

	bool push_back( T&& rValue )
	{
		return emplace_back( std::move( rValue ) );
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	SIRReadOnlyVectorView<T> page_view( uint32_t iPage ) const noexcept
	{
		if ( iPage >= m_pages.size() || static_cast<uint64_t>( iPage ) * PAGE_ELEMENTS >= m_nSize ) {
			return SIRReadOnlyVectorView<T>();
		}
		const uint32_t nRemaining = m_nSize - iPage * PAGE_ELEMENTS;
		return { m_pages[iPage], SIRSegmentedOps::run_length( nRemaining, PAGE_ELEMENTS ) };
	}

	bool append_range( const T *pValues, uint32_t nCount )
	{
		if ( nCount > UINT32_MAX - m_nSize || ( nCount != 0 && pValues == nullptr ) ) {
			return false;
		}
		uint32_t iValue = 0;
		while ( iValue < nCount ) {
			const uint32_t iLane = SIRSegmentedOps::block_offset<PAGE_ELEMENTS>( m_nSize );
			if ( iLane == 0 ) {
				const bool eResult = ensure_append_page( m_nSize );
				if ( !eResult ) {
					return eResult;
				}
			}

			const uint32_t nInPage = PAGE_ELEMENTS - iLane;
			const uint32_t nRemaining = nCount - iValue;
			const uint32_t nAppend = SIRSegmentedOps::run_length( nRemaining, nInPage );
			T *pDestination = m_pActivePage + iLane;
			if constexpr ( std::is_nothrow_copy_constructible<T>::value ) {
				SIRLifetimeOps<T>::copy_construct_range( pDestination, pValues + iValue, nAppend );
				m_nSize += nAppend;
			} else {
				for ( uint32_t iCopy = 0; iCopy < nAppend; ++iCopy ) {
					SIRLifetimeOps<T>::construct( pDestination + iCopy, pValues[iValue + iCopy] );
					++m_nSize;
				}
			}
			iValue += nAppend;
		}
		return true;
	}

	uint32_t page_count( void ) const noexcept
	{
		return m_pages.size();
	}

	constexpr bool try_at( uint32_t iIndex, T *& rpValue ) noexcept
	{
		rpValue = iIndex < m_nSize ? m_pages.data()[SIRSegmentedOps::block_index<PAGE_ELEMENTS>( iIndex )] + ( SIRSegmentedOps::block_offset<PAGE_ELEMENTS>( iIndex ) )
								: nullptr;
		return rpValue != nullptr;
	}

	constexpr bool try_at( uint32_t iIndex, const T *& rpValue ) const noexcept
	{
		rpValue = iIndex < m_nSize ? m_pages.data()[SIRSegmentedOps::block_index<PAGE_ELEMENTS>( iIndex )] + ( SIRSegmentedOps::block_offset<PAGE_ELEMENTS>( iIndex ) )
								: nullptr;
		return rpValue != nullptr;
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		const SIRContainerFootprint index = m_pages.footprint();
		return {
			index.nInlineBytes, index.nLiveDomainBytes + uint64_t( m_pages.size() ) * PAGE_ELEMENTS * sizeof( T ), 0, 0, uint64_t( m_nSize ) * sizeof( T ) };
	}

	template <typename... Args>
	SIR_FORCEINLINE bool emplace_back( Args&&...args )
	{
		const uint32_t nSize = m_nSize;
		if ( nSize == UINT32_MAX ) {
			return false;
		}
		const uint32_t iSlot = SIRSegmentedOps::block_offset<PAGE_ELEMENTS>( nSize );
		if ( iSlot == 0 ) {
			const bool eResult = ensure_append_page( nSize );
			if ( !eResult ) {
				return eResult;
			}
		}
		SIRLifetimeOps<T>::construct( m_pActivePage + iSlot, std::forward<Args>( args )... );
		m_nSize = nSize + 1;
		return true;
	}

	// Traverse one page at a time to avoid a directory lookup and index
	// division per element. Callbacks must not mutate the array structure.
	template <typename Visitor>
	void for_each( Visitor&& visitor )
	{
		const uint32_t nFullPages = m_nSize / PAGE_ELEMENTS;
		const uint32_t nTail = m_nSize % PAGE_ELEMENTS;
		for ( uint32_t iPage = 0; iPage < nFullPages; ++iPage ) {
			SIRSegmentedOps::visit_run( m_pages[iPage], PAGE_ELEMENTS, visitor );
		}
		if ( nTail != 0 ) {
			SIRSegmentedOps::visit_run( m_pages[nFullPages], nTail, visitor );
		}
	}

	template <typename Visitor>
	void for_each( Visitor&& visitor ) const
	{
		const uint32_t nFullPages = m_nSize / PAGE_ELEMENTS;
		const uint32_t nTail = m_nSize % PAGE_ELEMENTS;
		for ( uint32_t iPage = 0; iPage < nFullPages; ++iPage ) {
			const T *pPage = m_pages[iPage];
			SIRSegmentedOps::visit_run( pPage, PAGE_ELEMENTS, visitor );
		}
		if ( nTail != 0 ) {
			const T *pPage = m_pages[nFullPages];
			SIRSegmentedOps::visit_run( pPage, nTail, visitor );
		}
	}

	bool pop_back( void ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( m_nSize == 0 ), false );
		--m_nSize;
		if ( SIRSegmentedOps::block_offset<PAGE_ELEMENTS>( m_nSize ) == PAGE_ELEMENTS - 1 ) {
			m_pActivePage = m_pages[SIRSegmentedOps::block_index<PAGE_ELEMENTS>( m_nSize )];
		}
		SIRLifetimeOps<T>::destroy_one( m_pActivePage + SIRSegmentedOps::block_offset<PAGE_ELEMENTS>( m_nSize ) );
		return true;
	}

	// Free empty tail pages without relocating any live elements.
	// A failed directory shrink leaves an intact, smaller live page set.
	bool shrink_to_fit( void )
	{
		uint32_t nRequiredPages = SIRSegmentedOps::block_index<PAGE_ELEMENTS>( m_nSize );
		if ( SIRSegmentedOps::block_offset<PAGE_ELEMENTS>( m_nSize ) != 0 ) {
			++nRequiredPages;
		}
		while ( m_pages.size() > nRequiredPages ) {
			uint32_t iLast = m_pages.size() - 1;
			T *pUnused = m_pages[iLast];
			m_pages.pop_back();
			SIRRawStorage::releaseRawBlock<T, PAGE_ELEMENTS>( m_pAllocator, pUnused );
		}
		return m_pages.shrink_to_fit();
	}

	void clear( void ) noexcept
	{
		if constexpr ( !std::is_trivially_destructible<T>::value ) {
			uint32_t nRemaining = m_nSize;
			while ( nRemaining != 0 ) {
				const uint32_t iPage = SIRSegmentedOps::block_index<PAGE_ELEMENTS>( nRemaining - 1 );
				const uint32_t nLive = SIRSegmentedOps::block_offset<PAGE_ELEMENTS>( nRemaining - 1 ) + 1;
				SIRLifetimeOps<T>::destroy( m_pages.data()[iPage], nLive );
				nRemaining -= nLive;
			}
		}
		m_nSize = 0;
		m_pActivePage = nullptr;
	}

	void clear_and_release( void ) noexcept
	{
		clear();
		for ( uint32_t iPage = 0; iPage < m_pages.size(); ++iPage ) {
			SIRRawStorage::releaseRawBlock<T, PAGE_ELEMENTS>( m_pAllocator, m_pages[iPage] );
		}
		m_pages.clear();
		( void )m_pages.shrink_to_fit();
	}

private:
#if defined( __GNUC__ ) || defined( __clang__ )
	__attribute__( ( noinline ) )
#elif defined( _MSC_VER )
	__declspec( noinline )
#endif
	bool
	ensure_append_page( uint32_t nSize )
	{
		const uint32_t iPage = SIRSegmentedOps::block_index<PAGE_ELEMENTS>( nSize );
		if ( iPage == m_pages.size() ) {
			const bool eResult = SIRRawStorage::appendRawBlock<T, PAGE_ELEMENTS>( m_pAllocator, m_pages );
			if ( !eResult ) {
				return eResult;
			}
		}
		m_pActivePage = m_pages[iPage];
		return true;
	}

	static_assert( PAGE_ELEMENTS > 0, "Page capacity must be positive" );
	static_assert( PAGE_ELEMENTS <= UINT32_MAX / 2, "Page capacity must be bounded" );
	T *m_pActivePage = nullptr;
	SIRInlineVector<T *, 4> m_pages;
	const SIRContainerAllocator *m_pAllocator;
	uint32_t m_nSize = 0;
};

#endif // __SIR_PAGEDARRAY_H__
