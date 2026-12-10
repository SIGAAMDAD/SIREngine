// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_FROZEN_PAGE_TABLE_H__
#define __SIR_FROZEN_PAGE_TABLE_H__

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

	explicit SIRFrozenPageTable( const SIRContainerAllocator *pAllocator ) noexcept
		: m_pAllocator( pAllocator ),
		  m_index( pAllocator ),
		  m_pages( pAllocator ),
		  m_ordinals( pAllocator )
	{
	}

	SIRFrozenPageTable( const SIRFrozenPageTable& ) = delete;
	SIRFrozenPageTable& operator=( const SIRFrozenPageTable& ) = delete;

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
				SIRPageTableOps::ExactVector<uint8_t> seen( m_pAllocator );
				eResult = seen.resize( nCount );
				if ( !eResult ) {
					return eResult;
				}
				eResult = ordinals.resize( nCount );
				if ( !eResult ) {
					return eResult;
				}
				for ( uint32_t i = 0; i < nCount; ++i ) {
					const uint32_t iSlot = uint32_t( KeyType( rKeys[i] - iBase ) );
					if ( seen[iSlot] ) {
						return false;
					}
					seen[iSlot] = 1;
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

	uint32_t size( void ) const noexcept
	{
		return m_bDense ? m_nSize : m_index.size();
	}

	uint32_t key_count( void ) const noexcept
	{
		return m_nKeys;
	}

	bool uses_direct_index( void ) const noexcept
	{
		return m_bDense;
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return SIRPageTableOps::footprint(
			m_index.footprint().nLiveDomainBytes + uint64_t( m_pages.capacity() ) * sizeof( PageType ) + uint64_t( m_ordinals.capacity() ) * sizeof( uint32_t ),
			uint64_t( m_nKeys ) * sizeof( PageType )
		);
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
#endif // __SIR_FROZEN_PAGE_TABLE_H__
