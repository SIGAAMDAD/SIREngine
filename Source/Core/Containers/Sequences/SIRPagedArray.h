// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_PAGEDARRAY_H__
#define __SIR_PAGEDARRAY_H__

#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/Containers/Detail/SIRSequenceOps.h>

#include <Core/SIRPCH.h>
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Containers/Detail/SIRPackedStorageOps.h>
#include <Core/Containers/Detail/SIRIndexViewOps.h>
#include <Core/Containers/Views/SIRIndexedContainerIterator.h>
#include <iterator>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <Core/Containers/Sequences/SIRInlineVector.h>
#include <Core/Containers/Views/SIRReadOnlyVectorView.h>
#include <utility>

// Pages never relocate; an append may grow the pointer directory.
template <typename T, auto nPageElements = 256>
class SIRPagedArray
{
	static constexpr uint32_t PAGE_ELEMENTS = SIRTemplateExtent<nPageElements>::template as<uint32_t>();

public:
	using size_type = uint32_t;

	bool empty( void ) const noexcept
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

	iterator begin( void ) noexcept
	{
		return { this, 0 };
	}

	iterator end( void ) noexcept
	{
		return { this, size() };
	}

	const_iterator begin( void ) const noexcept
	{
		return { this, 0 };
	}

	const_iterator end( void ) const noexcept
	{
		return { this, size() };
	}

	const_iterator cbegin( void ) const noexcept
	{
		return begin();
	}

	const_iterator cend( void ) const noexcept
	{
		return end();
	}

	using reverse_iterator = std::reverse_iterator<iterator>;
	using const_reverse_iterator = std::reverse_iterator<const_iterator>;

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

	T& operator[]( uint32_t iIndex ) noexcept
	{
		SIR_ASSERT( iIndex < size() );
		return m_pages.data()[SIRSegmentedOps::block_index<PAGE_ELEMENTS>( iIndex )][SIRSegmentedOps::block_offset<PAGE_ELEMENTS>( iIndex )];
	}

	const T& operator[]( uint32_t iIndex ) const noexcept
	{
		SIR_ASSERT( iIndex < size() );
		return m_pages.data()[SIRSegmentedOps::block_index<PAGE_ELEMENTS>( iIndex )][SIRSegmentedOps::block_offset<PAGE_ELEMENTS>( iIndex )];
	}

	T *try_front( void ) noexcept
	{
		return try_at( 0 );
	}

	T *try_back( void ) noexcept
	{
		return empty() ? nullptr : try_at( size() - 1 );
	}

	const T *try_front( void ) const noexcept
	{
		return try_at( 0 );
	}

	const T *try_back( void ) const noexcept
	{
		return empty() ? nullptr : try_at( size() - 1 );
	}

	bool push_back( const T& rValue )
	{
		return emplace_back( rValue );
	}

	bool push_back( T&& rValue )
	{
		return emplace_back( std::move( rValue ) );
	}

	explicit SIRPagedArray( const SIRContainerAllocator *pAllocator ) noexcept
		: m_pages( pAllocator ),
		  m_pAllocator( pAllocator )
	{
	}

	~SIRPagedArray() noexcept
	{
		clear_and_release();
	}

	SIRPagedArray( const SIRPagedArray& ) = delete;
	SIRPagedArray& operator=( const SIRPagedArray& ) = delete;
	SIRPagedArray( SIRPagedArray&& ) = delete;
	SIRPagedArray& operator=( SIRPagedArray&& ) = delete;

	uint32_t size( void ) const noexcept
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

	T *try_at( uint32_t iIndex ) noexcept
	{
		return iIndex < m_nSize ? m_pages[SIRSegmentedOps::block_index<PAGE_ELEMENTS>( iIndex )] + ( SIRSegmentedOps::block_offset<PAGE_ELEMENTS>( iIndex ) )
								: nullptr;
	}

	const T *try_at( uint32_t iIndex ) const noexcept
	{
		return iIndex < m_nSize ? m_pages[SIRSegmentedOps::block_index<PAGE_ELEMENTS>( iIndex )] + ( SIRSegmentedOps::block_offset<PAGE_ELEMENTS>( iIndex ) )
								: nullptr;
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		const SIRContainerFootprint index = m_pages.footprint();
		return { index.nInlineBytes,
			index.nLiveDomainBytes + static_cast<uint64_t>( m_pages.size() * PAGE_ELEMENTS * sizeof( T ) ),
			0,
			0,
			static_cast<uint64_t>( m_nSize * sizeof( T ) ) };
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

private:
#if defined( __GNUC__ ) || defined( __clang__ )
	__attribute__( ( noinline ) )
#elif defined( _MSC_VER )
	__declspec( noinline )
#endif
	bool ensure_append_page( uint32_t nSize )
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

public:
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
	static_assert( PAGE_ELEMENTS > 0, "Page capacity must be positive" );
	static_assert( PAGE_ELEMENTS <= UINT32_MAX / 2, "Page capacity must be bounded" );
	T *m_pActivePage = nullptr;
	SIRInlineVector<T *, 4> m_pages;
	const SIRContainerAllocator *m_pAllocator;
	uint32_t m_nSize = 0;
};

#endif // __SIR_PAGEDARRAY_H__
