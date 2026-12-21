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

#ifndef __SIR_FROZENPAGETABLE_H__
#define __SIR_FROZENPAGETABLE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/PageTables/SIRPerfectPageTable.h>

// Immutable key domain, mutable physical page plane. Contiguous keys use
// base-relative indexing; sparse keys use a perfect key/value plane and a cooked ordinal-to-slot index.
template <typename KeyType = uint32_t, typename PageType = uint16_t, uint32_t PilotBits = 0, uint32_t PartitionBits = 0>
class SIRFrozenPageTable
{
public:
	static_assert( SIRPageTableOps::is_page_integer<KeyType>() && SIRPageTableOps::is_page_integer<PageType>(), "Unsigned IDs required" );
	static constexpr PageType INVALID_PAGE = PageType( -1 );

	explicit SIRFrozenPageTable( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_pAllocator( pAllocator ),
		  m_index( pAllocator ),
		  m_pages( pAllocator ),
		  m_ordinals( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRFrozenPageTable, CAN_FALLIBLE_COPY>::Type;

	SIRFrozenPageTable( CopyArgument rOther )
		: SIRFrozenPageTable( rOther.m_pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRFrozenPageTable( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRFrozenPageTable( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRFrozenPageTable& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRFrozenPageTable *pDestination, const SIRFrozenPageTable& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRFrozenPageTable( rSource.m_pAllocator );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRFrozenPageTable();
		return false;
	}

	bool try_copy_from( const SIRFrozenPageTable& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRFrozenPageTable replacement( m_pAllocator );
		if ( !replacement.m_index.try_copy_from( rOther.m_index ) ) {
			return false;
		}
		if ( !replacement.m_pages.try_copy_from( rOther.m_pages ) ) {
			return false;
		}
		if ( !replacement.m_ordinals.try_copy_from( rOther.m_ordinals ) ) {
			return false;
		}
		replacement.m_iBase = rOther.m_iBase;
		replacement.m_nKeys = rOther.m_nKeys;
		replacement.m_nSize = rOther.m_nSize;
		replacement.m_bDense = rOther.m_bDense;
		*this = std::move( replacement );
		return true;
	}
	SIRFrozenPageTable( SIRFrozenPageTable&& rOther ) noexcept
		: SIRFrozenPageTable( rOther.m_pAllocator )
	{
		*this = std::move( rOther );
	}

	SIRFrozenPageTable& operator=( SIRFrozenPageTable&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_index = std::move( rOther.m_index );
			m_pages = std::move( rOther.m_pages );
			m_ordinals = std::move( rOther.m_ordinals );
			m_iBase = std::exchange( rOther.m_iBase, KeyType( 0 ) );
			m_nKeys = std::exchange( rOther.m_nKeys, 0u );
			m_nSize = std::exchange( rOther.m_nSize, 0u );
			m_bDense = std::exchange( rOther.m_bDense, false );
			m_pAllocator = rOther.m_pAllocator;
		}
		return *this;
	}

	~SIRFrozenPageTable( void ) noexcept = default;


	bool try_build( const SIRSpan<const KeyType>& rKeys, const SIRSpan<const PageType>& rValues ) noexcept
	{
		if ( rKeys.size() != rValues.size() || rKeys.size() > ( 1u << 29 ) ) {
			return false;
		}
		if ( !rKeys.empty() && ( !rKeys.data() || !rValues.data() ) ) {
			return false;
		}
		const uint32_t nCount = uint32_t( rKeys.size() );
		bool bDenseOrdered = nCount != 0;
		KeyType iBase = nCount ? rKeys[0] : 0;
		KeyType iMax = iBase;
		for ( uint32_t i = 1; i < nCount; ++i ) {
			const KeyType iKey = rKeys[i];
			bDenseOrdered &= ( iKey >= rKeys[0] ) & ( uint64_t( KeyType( iKey - rKeys[0] ) ) == i );
			if ( iKey < iBase ) {
				iBase = iKey;
			}
			if ( iKey > iMax ) {
				iMax = iKey;
			}
		}
		const bool bDense = nCount && uint64_t( KeyType( iMax - iBase ) ) == uint64_t( nCount - 1 );
		SIRPageTableOps::ExactVector<PageType> pages( m_pAllocator );
		SIRPageTableOps::ExactVector<uint32_t> ordinals( m_pAllocator );
		uint32_t nMapped = 0;
		bool eResult;
		if ( bDense ) {
			eResult = pages.resize( nCount + 1 );
			if ( !eResult ) {
				return eResult;
			}
			if ( bDenseOrdered ) {
				for ( uint32_t i = 0; i < nCount; ++i ) {
					pages[i] = rValues[i];
					nMapped += uint32_t( rValues[i] != INVALID_PAGE );
				}
			} else {
				SIRPageTableOps::ExactVector<uint64_t> seen( m_pAllocator );
				eResult = seen.resize( ( nCount + 63u ) / 64u );
				if ( !eResult ) {
					return eResult;
				}
				eResult = ordinals.resize( nCount );
				if ( !eResult ) {
					return eResult;
				}
				for ( uint32_t i = 0; i < nCount; ++i ) {
					const uint32_t iSlot = uint32_t( KeyType( rKeys[i] - iBase ) );
					uint64_t& rWord = seen[iSlot / 64u];
					const uint64_t nBit = uint64_t( 1 ) << ( iSlot & 63u );
					if ( rWord & nBit ) {
						return false;
					}
					rWord |= nBit;
					ordinals[i] = iSlot;
					pages[iSlot] = rValues[i];
					nMapped += uint32_t( rValues[i] != INVALID_PAGE );
				}
			}
			pages[nCount] = INVALID_PAGE;
			eResult = m_index.try_build( {}, {} );
		} else {
			eResult = ordinals.resize( nCount );
			if ( !eResult ) {
				return eResult;
			}
			eResult = m_index.try_build( rKeys, rValues );
			if ( !eResult ) {
				return eResult;
			}
			if ( !m_index.uses_affine_index() ) {
				for ( uint32_t i = 0; i < nCount; ++i ) {
					ordinals[i] = m_index.find_slot( rKeys[i] );
				}
			} else {
				ordinals = SIRPageTableOps::ExactVector<uint32_t>( m_pAllocator );
			}
		}
		if ( !eResult ) {
			return eResult;
		}
		m_pages = std::move( pages );
		m_ordinals = std::move( ordinals );
		m_nKeys = nCount;
		m_nSize = nMapped;
		m_iBase = iBase;
		m_bDense = bDense;
		return eResult;
	}

	SIR_FORCEINLINE uint32_t find_dense_ordinal( KeyType iKey ) const noexcept
	{
		const uint64_t iOffset = uint64_t( iKey ) - uint64_t( m_iBase );
		return iOffset < m_nKeys ? uint32_t( iOffset ) : UINT32_MAX;
	}

	SIR_FORCEINLINE PageType resolve_ordinal( uint32_t iOrdinal ) const noexcept
	{
		if ( iOrdinal >= m_nKeys ) {
			return INVALID_PAGE;
		}
		const uint32_t iSlot = m_ordinals.size() ? m_ordinals.data()[iOrdinal] : iOrdinal;
		return m_bDense ? m_pages.data()[iSlot] : m_index.resolve_ordinal( iSlot );
	}

	SIR_FORCEINLINE PageType operator[]( KeyType iKey ) const noexcept
	{
		return resolve( iKey );
	}

	SIR_FORCEINLINE PageType resolve( KeyType iKey ) const noexcept
	{
		if ( !m_bDense ) {
			return m_index.resolve( iKey );
		}
		const uint64_t iOffset = uint64_t( iKey ) - uint64_t( m_iBase );
		const uint32_t nMask = 0u - uint32_t( iOffset < m_nKeys );
		return m_pages.data()[( uint32_t( iOffset ) & nMask ) | ( m_nKeys & ~nMask )];
	}

	// Cooked slots are valid until rebuild; original ordinal API is unchanged.
	SIR_FORCEINLINE PageType resolve_cooked_slot( uint32_t iSlot ) const noexcept
	{
		return m_bDense ? ( iSlot < m_nKeys ? m_pages.data()[iSlot] : INVALID_PAGE ) : m_index.resolve_ordinal( iSlot );
	}

	uint32_t find_cooked_slot( KeyType iKey ) const noexcept
	{
		return m_bDense ? find_dense_ordinal( iKey ) : m_index.find_slot( iKey );
	}

	bool contains_key( KeyType iKey ) const noexcept
	{
		return m_bDense ? find_dense_ordinal( iKey ) != UINT32_MAX : m_index.contains_key( iKey );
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
		if ( !m_bDense ) {
			return m_index.try_map( iKey, iPage );
		}
		const uint32_t iOrdinal = find_dense_ordinal( iKey );
		if ( iOrdinal == UINT32_MAX ) {
			return false;
		}
		SIRPageTableOps::replace( m_pages.data()[iOrdinal], iPage, INVALID_PAGE, m_nSize );
		return true;
	}

	SIR_FORCEINLINE bool unmap( KeyType iKey ) noexcept
	{
		if ( !m_bDense ) {
			return m_index.unmap( iKey );
		}
		const uint32_t iOrdinal = find_dense_ordinal( iKey );
		return iOrdinal != UINT32_MAX && SIRPageTableOps::replace( m_pages.data()[iOrdinal], INVALID_PAGE, INVALID_PAGE, m_nSize );
	}

	bool resolve_batch( const SIRSpan<const KeyType>& rKeys, const SIRSpan<PageType>& rValues ) const noexcept
	{
		return m_bDense ? SIRPageTableOps::resolve_batch( *this, rKeys, rValues ) : m_index.resolve_batch( rKeys, rValues );
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_bDense ? m_nSize : m_index.size();
	}

	constexpr uint32_t key_count( void ) const noexcept
	{
		return m_nKeys;
	}

	constexpr bool uses_direct_index( void ) const noexcept
	{
		return m_bDense;
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return SIRPageTableOps::footprint(
			m_index.footprint().nLiveDomainBytes + uint64_t( m_pages.capacity() ) * sizeof( PageType ) + uint64_t( m_ordinals.capacity() ) * sizeof( uint32_t ),
			uint64_t( m_nKeys ) * sizeof( PageType ) );
	}

	void clear( void ) noexcept
	{
		if ( m_bDense ) {
			SIRPageTableOps::clear_sentinel( m_pages, m_nKeys );
			m_nSize = 0;
		} else {
			m_index.clear();
		}
	}

private:
	const SIRContainerAllocator *m_pAllocator;
	SIRPerfectPageTable<KeyType, PageType, PilotBits, PartitionBits> m_index;
	SIRPageTableOps::ExactVector<PageType> m_pages;
	SIRPageTableOps::ExactVector<uint32_t> m_ordinals;
	KeyType m_iBase = 0;
	uint32_t m_nKeys = 0;
	uint32_t m_nSize = 0;
	bool m_bDense = false;
};
#endif // __SIR_FROZENPAGETABLE_H__
