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

#ifndef __SIR_HASHPAGETABLE_H__
#define __SIR_HASHPAGETABLE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/PageTables/SIRPageTableOps.h>
#include <Core/Containers/Associative/Hashed/SIRFlatHashMap.h>
#include <Core/Containers/Associative/Hashed/SIRPackedIntegerHashMap.h>
#include <Core/Containers/Associative/Hashed/SIRSplitIntegerHashMap.h>

// Arbitrary integer IDs. Prepared insertion never allocates or rebuilds.
template <typename KeyType = uint32_t, typename PageType = uint16_t, uint32_t GroupWidth = 0, bool Split = false>
class SIRHashPageTable
{
public:
	static_assert( SIRPageTableOps::is_page_integer<KeyType>() && SIRPageTableOps::is_page_integer<PageType>(), "Unsigned IDs required" );
	static constexpr PageType INVALID_PAGE = PageType( -1 );

	explicit SIRHashPageTable( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_map( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRHashPageTable, CAN_FALLIBLE_COPY>::Type;

	SIRHashPageTable( CopyArgument rOther )
		: SIRHashPageTable( rOther.m_map.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRHashPageTable( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRHashPageTable( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRHashPageTable& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRHashPageTable *pDestination, const SIRHashPageTable& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRHashPageTable( rSource.m_map.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRHashPageTable();
		return false;
	}

	bool try_copy_from( const SIRHashPageTable& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRHashPageTable replacement( m_map.get_allocator() );
		if ( !replacement.m_map.try_copy_from( rOther.m_map ) ) {
			return false;
		}
		*this = std::move( replacement );
		return true;
	}
	SIRHashPageTable( SIRHashPageTable&& rOther ) noexcept
		: SIRHashPageTable( rOther.m_map.get_allocator() )
	{
		*this = std::move( rOther );
	}

	SIRHashPageTable& operator=( SIRHashPageTable&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_map = std::move( rOther.m_map );
		}
		return *this;
	}

	~SIRHashPageTable( void ) noexcept = default;


	bool initialize( uint32_t nMaxMappings ) noexcept
	{
		return nMaxMappings ? m_map.reserve( nMaxMappings ) : false;
	}

	SIR_FORCEINLINE PageType operator[]( KeyType iKey ) const noexcept
	{
		return resolve( iKey );
	}

	SIR_FORCEINLINE PageType resolve( KeyType iKey ) const noexcept
	{
		if constexpr ( PACKED ) {
			return m_map.get_or_empty( iKey );
		} else {
			const PageType *pPage = m_map.find( iKey );
			return pPage ? *pPage : INVALID_PAGE;
		}
	}

	SIR_FORCEINLINE PageType resolve_mixed( KeyType iKey, size_t nMixed ) const noexcept
	{
		if constexpr ( PACKED ) {
			return m_map.get_or_empty_mixed( iKey, nMixed );
		} else {
			const PageType *pPage = m_map.find_mixed( iKey, nMixed );
			return pPage ? *pPage : INVALID_PAGE;
		}
	}

	size_t mixed_hash( KeyType iKey ) const noexcept
	{
		return m_map.mixed_hash( iKey );
	}

	bool is_mapped( KeyType iKey ) const noexcept
	{
		return resolve( iKey ) != INVALID_PAGE;
	}

	SIR_FORCEINLINE bool try_map( KeyType iKey, PageType iPage ) noexcept
	{
		if ( iPage == INVALID_PAGE ) {
			return false;
		}
		return m_map.insert_or_assign( iKey, iPage );
	}

	SIR_FORCEINLINE bool try_map_prepared( KeyType iKey, PageType iPage ) noexcept
	{
		if ( iPage == INVALID_PAGE ) {
			return false;
		}
		return m_map.try_insert_or_assign_prepared( iKey, iPage );
	}

	SIR_FORCEINLINE bool unmap( KeyType iKey ) noexcept
	{
		return m_map.erase( iKey );
	}

	bool resolve_batch( const SIRSpan<const KeyType>& rKeys, const SIRSpan<PageType>& rValues ) const noexcept
	{
		return SIRPageTableOps::resolve_batch( *this, rKeys, rValues );
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_map.size();
	}

	constexpr uint32_t capacity( void ) const noexcept
	{
		return m_map.capacity();
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return m_map.footprint();
	}

	void clear( void ) noexcept
	{
		m_map.clear();
	}

private:
	static constexpr bool PACKED = sizeof( KeyType ) <= 4 && sizeof( PageType ) <= 2;
	// Keep the storage layout independent of per-translation-unit ISA flags.
	// Explicit widths preserve the packed representation unless Split is selected.
	static constexpr bool USE_SPLIT = GroupWidth == 0 ? PACKED : Split;
	static constexpr uint32_t WIDTH = GroupWidth == 0 ? ( USE_SPLIT ? 16 : 4 ) : GroupWidth;
	static_assert( !USE_SPLIT || ( PACKED && ( WIDTH == 8 || WIDTH == 16 ) ), "Split groups require narrow integers and width 8 or 16" );
	using PackedMap =
		typename std::conditional<USE_SPLIT, SIRSplitIntegerHashMap<KeyType, PageType, WIDTH>, SIRPackedIntegerHashMap<KeyType, PageType, WIDTH>>::type;
	using Map = typename std::conditional<PACKED, PackedMap, SIRFlatHashMap<KeyType, PageType>>::type;
	Map m_map;
};
#endif // __SIR_HASHPAGETABLE_H__
