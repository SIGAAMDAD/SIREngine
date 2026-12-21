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

#ifndef __SIR_PACKEDPAGETABLE_H__
#define __SIR_PACKEDPAGETABLE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Algorithms/SIRMemoryOps.h>


#include <Core/Containers/PageTables/SIRPageTableOps.h>
#include <Core/Containers/Detail/SIRContainerCount.h>
#include <Core/SIMD/SIRSIMD.h>

// Fixed-width packed entries. Guard bytes permit alias-safe little-endian loads
// across the last field; the writer preserves adjacent fields. No hot allocation.
template <uint32_t SlotBits = 12, bool WordContained = false, uint32_t CountShards = 1>
class SIRPackedPageTable
{
public:
	static_assert( SlotBits >= 1 && SlotBits <= 32, "Packed page widths are 1..32" );
	static constexpr uint32_t INVALID_PAGE = uint32_t( ( uint64_t( 1 ) << SlotBits ) - 1 );

	explicit SIRPackedPageTable( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_bytes( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRPackedPageTable, CAN_FALLIBLE_COPY>::Type;

	SIRPackedPageTable( CopyArgument rOther )
		: SIRPackedPageTable( rOther.m_bytes.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRPackedPageTable( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRPackedPageTable( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRPackedPageTable& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRPackedPageTable *pDestination, const SIRPackedPageTable& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRPackedPageTable( rSource.m_bytes.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRPackedPageTable();
		return false;
	}

	bool try_copy_from( const SIRPackedPageTable& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRPackedPageTable replacement( m_bytes.get_allocator() );
		if ( !replacement.m_bytes.try_copy_from( rOther.m_bytes ) ) {
			return false;
		}
		replacement.m_nCapacity = rOther.m_nCapacity;
		replacement.m_nSize = rOther.m_nSize;
		*this = std::move( replacement );
		return true;
	}
	SIRPackedPageTable( SIRPackedPageTable&& rOther ) noexcept
		: SIRPackedPageTable( rOther.m_bytes.get_allocator() )
	{
		*this = std::move( rOther );
	}

	SIRPackedPageTable& operator=( SIRPackedPageTable&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_bytes = std::move( rOther.m_bytes );
			m_nCapacity = std::exchange( rOther.m_nCapacity, 0u );
			m_nSize = rOther.m_nSize;
			rOther.m_nSize.clear();
		}
		return *this;
	}

	~SIRPackedPageTable( void ) noexcept = default;


	bool initialize( uint32_t nVirtualPages ) noexcept
	{
		if ( m_nCapacity || !nVirtualPages ) {
			return false;
		}
		const uint64_t nEntries = uint64_t( nVirtualPages ) + 1;
		const uint64_t nBytes =
			WordContained ? ( ( nEntries + ENTRIES_PER_WORD - 1 ) / ENTRIES_PER_WORD ) * sizeof( Word ) : ( nEntries * SlotBits + 7 ) / 8 + sizeof( Word ) - 1;
		if ( nBytes > UINT32_MAX ) {
			return false;
		}
		const bool eResult = m_bytes.resize( uint32_t( nBytes ) );
		if ( !eResult ) {
			return eResult;
		}
		m_nCapacity = nVirtualPages;
		clear();
		return eResult;
	}

	SIR_FORCEINLINE uint32_t resolve_unchecked( uint32_t iPage ) const noexcept
	{
		const uint8_t *pBytes = m_bytes.data() + byte_offset( iPage );
		return uint32_t( SIRMemoryOps::readLittle<Word>( pBytes ) >> bit_shift( iPage ) ) & INVALID_PAGE;
	}

	SIR_FORCEINLINE uint32_t operator[]( uint32_t iPage ) const noexcept
	{
		return resolve( iPage );
	}

	SIR_FORCEINLINE uint32_t resolve( uint32_t iPage ) const noexcept
	{
		if ( !m_nCapacity ) {
			return INVALID_PAGE;
		}
		return resolve_unchecked( iPage < m_nCapacity ? iPage : m_nCapacity );
	}

	bool is_mapped( uint32_t iPage ) const noexcept
	{
		return resolve( iPage ) != INVALID_PAGE;
	}

	SIR_FORCEINLINE bool try_map( uint32_t iPage, uint32_t iPhysical ) noexcept
	{
		if ( iPage >= m_nCapacity || iPhysical >= INVALID_PAGE ) {
			return false;
		}
		set( iPage, iPhysical );
		return true;
	}

	SIR_FORCEINLINE bool unmap( uint32_t iPage ) noexcept
	{
		return iPage < m_nCapacity && set( iPage, INVALID_PAGE );
	}

	bool resolve_batch( const SIRSpan<const uint32_t>& rKeys, const SIRSpan<uint32_t>& rValues ) const noexcept
	{
		return SIRPageTableOps::resolve_batch( *this, rKeys, rValues );
	}

	// Sequential range decode avoids key loads and specializes dense 12-bit pairs.
	bool resolve_range( uint32_t iFirst, const SIRSpan<uint32_t>& rValues ) const noexcept
	{
		if ( iFirst > m_nCapacity || rValues.size() > m_nCapacity - iFirst ) {
			return false;
		}
		if ( rValues.empty() ) {
			return true;
		}
		if ( !rValues.data() ) {
			return false;
		}
		uint32_t i = 0;
		const uint32_t nCount = uint32_t( rValues.size() );
		uint32_t *pValues = rValues.data();
		if constexpr ( !WordContained && SIMD_WIDTH ) {
			while ( i < nCount && bit_shift( iFirst + i ) ) {
				pValues[i] = resolve_unchecked( iFirst + i );
				++i;
			}
			if ( i < nCount ) {
				i += SIRSIMD::getPackingKernels().unpackAligned( m_bytes.data() + byte_offset( iFirst + i ), pValues + i, nCount - i, SlotBits );
			}
		}
		for ( ; i < nCount; ++i ) {
			pValues[i] = resolve_unchecked( iFirst + i );
		}
		return true;
	}

	// Bulk mapping accepts the sentinel for removal. Validate all values
	// before any write, then encode byte-aligned groups with one count update.
	bool try_map_range( uint32_t iFirst, const SIRSpan<const uint32_t>& rValues ) noexcept
	{
		if ( iFirst > m_nCapacity || rValues.size() > m_nCapacity - iFirst ) {
			return false;
		}
		if ( rValues.empty() ) {
			return true;
		}
		if ( !rValues.data() || SIRMemoryOps::rangesOverlap( rValues.data(), rValues.size_bytes(), m_bytes.data(), m_bytes.size() ) ) {
			return false;
		}
		const uint32_t nCount = uint32_t( rValues.size() );
		const uint32_t *pValues = rValues.data();
		for ( uint32_t i = 0; i < nCount; ++i ) {
			if ( pValues[i] > INVALID_PAGE ) {
				return false;
			}
		}
		uint32_t i = 0;
		if constexpr ( !WordContained && SIMD_WIDTH && CountShards == 1 ) {
			while ( i < nCount && bit_shift( iFirst + i ) ) {
				set( iFirst + i, pValues[i] );
				++i;
			}
			const uint32_t nVector = SlotBits == 32 ? nCount - i : ( nCount - i ) & ~3u;
			if ( nVector != 0 ) {
				uint32_t nMapped = m_nSize.at( 0 );
				for ( uint32_t j = 0; j < nVector; ++j ) {
					nMapped += uint32_t( resolve_unchecked( iFirst + i + j ) == INVALID_PAGE ) - uint32_t( pValues[i + j] == INVALID_PAGE );
				}
				const uint32_t nPacked = SIRSIMD::getPackingKernels().packAligned( pValues + i, m_bytes.data() + byte_offset( iFirst + i ), nVector, SlotBits );
				m_nSize.at( 0 ) = nMapped;
				i += nPacked;
			}
		}
		for ( ; i < nCount; ++i ) {
			set( iFirst + i, pValues[i] );
		}
		return true;
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nSize.size();
	}

	constexpr uint32_t capacity( void ) const noexcept
	{
		return m_nCapacity;
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return m_bytes.footprint();
	}

	void clear( void ) noexcept
	{
		if ( m_bytes.size() ) {
			SIRPageTableOps::clear_sentinel( m_bytes, m_bytes.size() );
		}
		m_nSize.clear();
	}

private:
	static constexpr bool SIMD_WIDTH = SlotBits == 4 || SlotBits == 8 || SlotBits == 12 || SlotBits == 16 || SlotBits == 20 || SlotBits == 24 || SlotBits == 32;
	// Maximum actual shift is 8-gcd(SlotBits,8), not always seven.
	static constexpr uint32_t SHIFT = SlotBits % 8 == 0 ? 0 : SlotBits % 4 == 0 ? 4 : SlotBits % 2 == 0 ? 6 : 7;
	using Window = typename std::conditional<( SlotBits + SHIFT <= 8 ),
		uint8_t,
		typename std::conditional<( SlotBits + SHIFT <= 16 ), uint16_t, typename std::conditional<( SlotBits + SHIFT <= 32 ), uint32_t, uint64_t>::type>::
			type>::type;
	using NativeWord = typename std::conditional<sizeof( void * ) >= 8, uint64_t, uint32_t>::type;
	using Word = typename std::conditional<WordContained, NativeWord, Window>::type;
	static constexpr uint32_t ENTRIES_PER_WORD = sizeof( NativeWord ) * 8 / SlotBits;

	static SIR_FORCEINLINE constexpr uint64_t byte_offset( uint32_t iPage ) noexcept
	{
		if constexpr ( WordContained ) {
			return uint64_t( iPage / ENTRIES_PER_WORD ) * sizeof( Word );
		}
		return ( uint64_t( iPage ) * SlotBits ) >> 3;
	}

	static SIR_FORCEINLINE constexpr uint32_t bit_shift( uint32_t iPage ) noexcept
	{
		if constexpr ( WordContained ) {
			return ( iPage % ENTRIES_PER_WORD ) * SlotBits;
		}
		return uint32_t( uint64_t( iPage ) * SlotBits ) & 7;
	}

	SIR_FORCEINLINE bool set( uint32_t iPage, uint32_t nValue ) noexcept
	{
		const uint32_t nShift = bit_shift( iPage );
		uint8_t *pBytes = m_bytes.data() + byte_offset( iPage );
		const Word nWord = SIRMemoryOps::readLittle<Word>( pBytes );
		const bool bMapped = ( ( nWord >> nShift ) & INVALID_PAGE ) != INVALID_PAGE;
		const Word nMask = Word( Word( INVALID_PAGE ) << nShift );
		SIRMemoryOps::writeLittle<Word>( pBytes, Word( ( nWord & ~nMask ) | ( Word( nValue ) << nShift ) ) );
		m_nSize.at( iPage ) += uint32_t( nValue != INVALID_PAGE ) - uint32_t( bMapped );
		return bMapped;
	}

	SIRPageTableOps::ExactVector<uint8_t> m_bytes;
	uint32_t m_nCapacity = 0;
	SIRContainerCount<CountShards> m_nSize;
};
#endif // __SIR_PACKEDPAGETABLE_H__
