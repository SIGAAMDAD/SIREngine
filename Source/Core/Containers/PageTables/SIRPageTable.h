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

#ifndef __SIR_PAGETABLE_H__
#define __SIR_PAGETABLE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Associative/Hashed/SIRDirectIntegerSentinelMap.h>
#include <Core/Base/SIRSpan.h>

// Dense virtual-page IDs index a contiguous physical-page array. The all-ones
// value denotes an unmapped page; physical storage and synchronization belong
// to the caller. Initialization fixes capacity; mapping never allocates.
template <typename PageType = uint16_t, bool SentinelSlot = true, bool TrackCount = true, uint32_t CountShards = 1>
class SIRPageTable
{
public:
	constexpr const SIRContainerAllocator *get_allocator( void ) const noexcept
	{
		return m_pages.get_allocator();
	}

	static_assert( std::is_same<PageType, uint8_t>::value || std::is_same<PageType, uint16_t>::value || std::is_same<PageType, uint32_t>::value ||
					   std::is_same<PageType, uint64_t>::value,
		"Page IDs require an unsigned 8, 16, 32 or 64-bit integer" );
	static constexpr PageType INVALID_PAGE = static_cast<PageType>( -1 );

	explicit SIRPageTable( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_pages( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRPageTable, CAN_FALLIBLE_COPY>::Type;

	SIRPageTable( CopyArgument rOther )
		: SIRPageTable( rOther.m_pages.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRPageTable( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRPageTable( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRPageTable& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRPageTable *pDestination, const SIRPageTable& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRPageTable( rSource.m_pages.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRPageTable();
		return false;
	}

	bool try_copy_from( const SIRPageTable& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRPageTable replacement( m_pages.get_allocator() );
		if ( !replacement.m_pages.try_copy_from( rOther.m_pages ) ) {
			return false;
		}
		*this = std::move( replacement );
		return true;
	}
	SIRPageTable( SIRPageTable&& rOther ) noexcept
		: SIRPageTable( rOther.m_pages.get_allocator() )
	{
		*this = std::move( rOther );
	}

	SIRPageTable& operator=( SIRPageTable&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_pages = std::move( rOther.m_pages );
		}
		return *this;
	}

	~SIRPageTable( void ) noexcept = default;


	bool initialize( uint32_t nVirtualPages ) noexcept
	{
		return m_pages.initialize( nVirtualPages );
	}

	SIR_FORCEINLINE bool try_map( uint32_t iVirtualPage, PageType iPhysicalPage ) noexcept
	{
		return m_pages.set( iVirtualPage, iPhysicalPage );
	}

	SIR_FORCEINLINE bool unmap( uint32_t iVirtualPage ) noexcept
	{
		return m_pages.erase( iVirtualPage );
	}

	SIR_FORCEINLINE constexpr PageType operator[]( uint32_t iVirtualPage ) const noexcept
	{
		return resolve( iVirtualPage );
	}

	SIR_FORCEINLINE constexpr PageType resolve( uint32_t iVirtualPage ) const noexcept
	{
		return m_pages.get_or_empty( iVirtualPage );
	}

	SIR_FORCEINLINE PageType resolve_unchecked( uint32_t iVirtualPage ) const noexcept
	{
		return m_pages.get_unchecked( iVirtualPage );
	}

	SIR_FORCEINLINE PageType exchange_unchecked( uint32_t iPage, PageType iPhysical ) noexcept
	{
		return m_pages.exchange_unchecked( iPage, iPhysical );
	}

	SIR_FORCEINLINE void map_new_unchecked( uint32_t iPage, PageType iPhysical ) noexcept
	{
		m_pages.insert_unmapped_unchecked( iPage, iPhysical );
	}

	SIR_FORCEINLINE void replace_mapped_unchecked( uint32_t iPage, PageType iPhysical ) noexcept
	{
		m_pages.replace_mapped_unchecked( iPage, iPhysical );
	}

	SIR_FORCEINLINE void unmap_mapped_unchecked( uint32_t iPage ) noexcept
	{
		m_pages.erase_mapped_unchecked( iPage );
	}

	SIR_FORCEINLINE constexpr bool is_mapped( uint32_t iVirtualPage ) const noexcept
	{
		return resolve( iVirtualPage ) != INVALID_PAGE;
	}

	// Equal-length, disjoint spans. Invalid metadata leaves the output untouched.
	bool resolve_batch( const SIRSpan<const uint32_t>& rVirtualPages, const SIRSpan<PageType>& rPhysicalPages ) const noexcept
	{
		return m_pages.get_batch( rVirtualPages, rPhysicalPages );
	}

	bool try_map_range( uint32_t iFirst, const SIRSpan<const PageType>& rValues ) noexcept
	{
		return m_pages.try_set_range( iFirst, rValues );
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_pages.size();
	}

	constexpr uint32_t capacity( void ) const noexcept
	{
		return m_pages.capacity();
	}

	constexpr bool empty( void ) const noexcept
	{
		return size() == 0;
	}

	SIRSpan<const PageType> entries( void ) const noexcept
	{
		return m_pages.entries();
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return m_pages.footprint();
	}

	void clear( void ) noexcept
	{
		m_pages.clear();
	}

private:
	SIRDirectIntegerSentinelMap<PageType, INVALID_PAGE, uint32_t, SentinelSlot, TrackCount, CountShards> m_pages;
};

#endif // __SIR_PAGETABLE_H__
