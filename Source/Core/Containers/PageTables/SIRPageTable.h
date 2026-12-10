// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_PAGE_TABLE_H__
#define __SIR_PAGE_TABLE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Associative/Hashed/SIRDirectIntegerSentinelMap.h>
#include <Core/Containers/Views/SIRSpan.h>

// Dense virtual-page IDs index a contiguous physical-page array. The all-ones
// value denotes an unmapped page; physical storage and synchronization belong
// to the caller. Initialization fixes capacity; mapping never allocates.
template <typename PageType = uint16_t, bool SentinelSlot = true, bool TrackCount = true, uint32_t CountShards = 1>
class SIRPageTable
{
public:
	static_assert(
		std::is_same<PageType, uint8_t>::value || std::is_same<PageType, uint16_t>::value || std::is_same<PageType, uint32_t>::value ||
			std::is_same<PageType, uint64_t>::value,
		"Page IDs require an unsigned 8, 16, 32 or 64-bit integer"
	);
	static constexpr PageType INVALID_PAGE = static_cast<PageType>( -1 );

	explicit SIRPageTable( const SIRContainerAllocator *pAllocator ) noexcept
		: m_pages( pAllocator )
	{
	}

	SIRPageTable( const SIRPageTable& ) = delete;
	SIRPageTable& operator=( const SIRPageTable& ) = delete;
	SIRPageTable( SIRPageTable&& ) noexcept = default;
	SIRPageTable& operator=( SIRPageTable&& ) noexcept = default;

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

	SIR_FORCEINLINE PageType resolve( uint32_t iVirtualPage ) const noexcept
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

	SIR_FORCEINLINE bool is_mapped( uint32_t iVirtualPage ) const noexcept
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

	uint32_t size( void ) const noexcept
	{
		return m_pages.size();
	}

	uint32_t capacity( void ) const noexcept
	{
		return m_pages.capacity();
	}

	bool empty( void ) const noexcept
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

#endif // __SIR_PAGE_TABLE_H__
