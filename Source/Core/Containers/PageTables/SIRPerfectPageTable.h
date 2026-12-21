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

#ifndef __SIR_PERFECTPAGETABLE_H__
#define __SIR_PERFECTPAGETABLE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRBitOps.h>
#include <Core/Algorithms/SIRAlgorithms.h>


#include <Core/Containers/PageTables/SIRPageTableOps.h>
#include <algorithm>
#include <Core/Base/SIRHashOps.h>
#include <Core/SIMD/SIRSIMD.h>

// Cooked, collision-free bucket-pilot index. Full keys are compared at runtime;
// empty slots are explicit so every unsigned key (including all-ones) is legal.
// Physical values may change, but key membership is fixed until the next build.
template <typename KeyType = uint32_t, typename PageType = uint16_t, uint32_t PilotBits = 0, uint32_t PartitionBits = 0>
class SIRPerfectPageTable
{
public:
	static_assert( SIRPageTableOps::is_page_integer<KeyType>() && SIRPageTableOps::is_page_integer<PageType>(), "Unsigned IDs required" );
	static_assert( PilotBits == 0 || PilotBits == 8 || PilotBits == 16, "Unsupported pilot width" );
	static_assert( PartitionBits <= 8, "Unsupported partition width" );
	static constexpr PageType INVALID_PAGE = PageType( -1 );

	explicit SIRPerfectPageTable( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_pAllocator( pAllocator ),
		  m_pilots( pAllocator ),
		  m_slots( pAllocator ),
		  m_affinePages( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRPerfectPageTable, CAN_FALLIBLE_COPY>::Type;

	SIRPerfectPageTable( CopyArgument rOther )
		: SIRPerfectPageTable( rOther.m_pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRPerfectPageTable( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRPerfectPageTable( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRPerfectPageTable& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRPerfectPageTable *pDestination, const SIRPerfectPageTable& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRPerfectPageTable( rSource.m_pAllocator );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRPerfectPageTable();
		return false;
	}

	bool try_copy_from( const SIRPerfectPageTable& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRPerfectPageTable replacement( m_pAllocator );
		if ( !replacement.m_pilots.try_copy_from( rOther.m_pilots ) ) {
			return false;
		}
		if ( !replacement.m_slots.try_copy_from( rOther.m_slots ) ) {
			return false;
		}
		if ( !replacement.m_affinePages.try_copy_from( rOther.m_affinePages ) ) {
			return false;
		}
		replacement.m_nSlotMask = rOther.m_nSlotMask;
		replacement.m_nBucketMask = rOther.m_nBucketMask;
		replacement.m_nKeys = rOther.m_nKeys;
		replacement.m_nSize = rOther.m_nSize;
		replacement.m_iBase = rOther.m_iBase;
		replacement.m_nInverse = rOther.m_nInverse;
		replacement.m_nStrideShift = rOther.m_nStrideShift;
		replacement.m_bAffine = rOther.m_bAffine;
		replacement.m_nSingleSeed = rOther.m_nSingleSeed;
		replacement.m_nBitMask = rOther.m_nBitMask;
		if constexpr ( PartitionBits ) {
			replacement.m_partition = rOther.m_partition;
		}
		*this = std::move( replacement );
		return true;
	}
	SIRPerfectPageTable( SIRPerfectPageTable&& rOther ) noexcept
		: SIRPerfectPageTable( rOther.m_pAllocator )
	{
		*this = std::move( rOther );
	}

	SIRPerfectPageTable& operator=( SIRPerfectPageTable&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_pilots = std::move( rOther.m_pilots );
			m_slots = std::move( rOther.m_slots );
			m_affinePages = std::move( rOther.m_affinePages );
			m_nSlotMask = std::exchange( rOther.m_nSlotMask, 0u );
			m_nBucketMask = std::exchange( rOther.m_nBucketMask, 0u );
			m_nKeys = std::exchange( rOther.m_nKeys, 0u );
			m_nSize = std::exchange( rOther.m_nSize, 0u );
			m_iBase = std::exchange( rOther.m_iBase, KeyType( 0 ) );
			m_nInverse = std::exchange( rOther.m_nInverse, KeyType( 0 ) );
			m_nStrideShift = std::exchange( rOther.m_nStrideShift, 0u );
			m_bAffine = std::exchange( rOther.m_bAffine, false );
			m_nSingleSeed = std::exchange( rOther.m_nSingleSeed, PilotSalt( 0 ) );
			m_nBitMask = std::exchange( rOther.m_nBitMask, uint64_t( 0 ) );
			m_pAllocator = rOther.m_pAllocator;
			if constexpr ( PartitionBits ) {
				m_partition = rOther.m_partition;
			}
		}
		return *this;
	}

	~SIRPerfectPageTable( void ) noexcept = default;


	bool try_build( const SIRSpan<const KeyType>& rKeys, const SIRSpan<const PageType>& rValues ) noexcept
	{
		if ( rKeys.size() != rValues.size() || rKeys.size() > ( 1u << 29 ) ) {
			return false;
		}
		if ( !rKeys.empty() && ( !rKeys.data() || !rValues.data() ) ) {
			return false;
		}
		SIRPerfectPageTable staged( m_pAllocator );
		const bool eResult = staged.build( rKeys, rValues );
		if ( !eResult ) {
			return eResult;
		}
		m_pilots = std::move( staged.m_pilots );
		m_slots = std::move( staged.m_slots );
		m_affinePages = std::move( staged.m_affinePages );
		m_nSize = staged.m_nSize;
		m_nKeys = staged.m_nKeys;
		m_nSlotMask = staged.m_nSlotMask;
		m_nBucketMask = staged.m_nBucketMask;
		m_iBase = staged.m_iBase;
		m_nInverse = staged.m_nInverse;
		m_nStrideShift = staged.m_nStrideShift;
		m_bAffine = staged.m_bAffine;
		m_nSingleSeed = staged.m_nSingleSeed;
		m_nBitMask = staged.m_nBitMask;
		if constexpr ( PartitionBits ) {
			m_partition = staged.m_partition;
		}
		return eResult;
	}

	SIR_FORCEINLINE uint32_t find_slot( KeyType iKey ) const noexcept
	{
		if ( !m_nKeys ) {
			return UINT32_MAX;
		}
		if ( m_bAffine ) {
			const uint32_t iSlot = affine_slot( iKey );
			return iSlot < m_nKeys ? iSlot : UINT32_MAX;
		}
		const uint32_t iSlot = hashed_slot( iKey );
		const Entry& rEntry = m_slots.data()[iSlot];
		const bool bMatch = rEntry.matches( iKey );
		return iSlot | ( 0u - uint32_t( !bMatch ) );
	}

	SIR_FORCEINLINE PageType operator[]( KeyType iKey ) const noexcept
	{
		return resolve( iKey );
	}

	SIR_FORCEINLINE PageType resolve( KeyType iKey ) const noexcept
	{
		if ( !m_nKeys ) {
			return INVALID_PAGE;
		}
		if ( m_bAffine ) {
			return m_affinePages.data()[affine_slot( iKey )];
		}
		const uint32_t iSlot = hashed_slot( iKey );
		const Entry& rEntry = m_slots.data()[iSlot];
		return rEntry.resolve( iKey );
	}

	SIR_FORCEINLINE constexpr PageType resolve_ordinal( uint32_t iSlot ) const noexcept
	{
		if ( m_bAffine ) {
			return iSlot < m_nKeys ? m_affinePages.data()[iSlot] : INVALID_PAGE;
		}
		return iSlot < m_slots.size() ? m_slots.data()[iSlot].resolve_ordinal() : INVALID_PAGE;
	}

	constexpr bool uses_affine_index( void ) const noexcept
	{
		return m_bAffine;
	}

	bool contains_key( KeyType iKey ) const noexcept
	{
		return find_slot( iKey ) != UINT32_MAX;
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
		const uint32_t iSlot = find_slot( iKey );
		if ( iSlot == UINT32_MAX ) {
			return false;
		}
		if ( m_bAffine ) {
			SIRPageTableOps::replace( m_affinePages.data()[iSlot], iPage, INVALID_PAGE, m_nSize );
		} else {
			m_slots.data()[iSlot].replace( iPage, m_nSize );
		}
		return true;
	}

	SIR_FORCEINLINE bool unmap( KeyType iKey ) noexcept
	{
		const uint32_t iSlot = find_slot( iKey );
		if ( iSlot == UINT32_MAX ) {
			return false;
		}
		return m_bAffine ? SIRPageTableOps::replace( m_affinePages.data()[iSlot], INVALID_PAGE, INVALID_PAGE, m_nSize )
						 : m_slots.data()[iSlot].replace( INVALID_PAGE, m_nSize );
	}

	bool resolve_batch( const SIRSpan<const KeyType>& rKeys, const SIRSpan<PageType>& rValues ) const noexcept
	{
		return SIRPageTableOps::resolve_batch( *this, rKeys, rValues );
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	constexpr uint32_t key_count( void ) const noexcept
	{
		return m_nKeys;
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return SIRPageTableOps::footprint( uint64_t( m_affinePages.capacity() ) * sizeof( PageType ) + uint64_t( m_slots.capacity() ) * sizeof( Entry ) +
											   uint64_t( m_pilots.capacity() ) * sizeof( PilotStorage ),
			uint64_t( m_nKeys ) * ( m_bAffine ? sizeof( PageType ) : sizeof( Entry ) ) );
	}

	void clear( void ) noexcept
	{
		if ( m_bAffine ) {
			SIRPageTableOps::clear_sentinel( m_affinePages, m_affinePages.size() );
		}
		for ( uint32_t i = 0; i < m_slots.size(); ++i ) {
			m_slots.data()[i].clear_page();
		}
		m_nSize = 0;
	}

private:
	using PilotSalt = typename std::conditional<( sizeof( KeyType ) <= 4 ), uint32_t, uint64_t>::type;
	using PilotStorage = typename std::conditional<PilotBits == 8, uint8_t, typename std::conditional<PilotBits == 16, uint16_t, PilotSalt>::type>::type;

	struct WideEntry
	{
		KeyType iKey;
		PageType iPage;
		uint8_t bOccupied;

		constexpr bool occupied( void ) const noexcept
		{
			return bOccupied;
		}

		constexpr void clear_occupied( void ) noexcept
		{
			bOccupied = false;
		}

		constexpr void clear_page( void ) noexcept
		{
			iPage = INVALID_PAGE;
		}

		constexpr void assign( KeyType iValue, PageType iPhysical ) noexcept
		{
			iKey = iValue;
			iPage = iPhysical;
			bOccupied = true;
		}

		constexpr bool matches( KeyType iValue ) const noexcept
		{
			return bOccupied & ( iKey == iValue );
		}

		PageType resolve( KeyType iValue ) const noexcept
		{
#if defined( _WIN32 ) || ( defined( __BYTE_ORDER__ ) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ )
			if constexpr ( sizeof( KeyType ) == 4 && sizeof( PageType ) == 2 && sizeof( WideEntry ) == 8 ) {
				static_assert( offsetof( WideEntry, iPage ) == 4 && offsetof( WideEntry, bOccupied ) == 6, "Unexpected compact entry layout" );
				uint64_t nEntry;
				memcpy( &nEntry, this, sizeof( nEntry ) );
				const uint64_t nDiff = ( nEntry ^ ( UINT64_C( 1 ) << 48 | uint64_t( iValue ) ) ) & UINT64_C( 0x00ff0000ffffffff );
				return PageType( ( nEntry >> 32 ) | ( uint64_t( 0 ) - uint64_t( nDiff != 0 ) ) );
			}
#endif
			const uint64_t nDiff = uint64_t( iKey ^ iValue ) | uint64_t( !bOccupied );
			return PageType( iPage | PageType( PageType( 0 ) - PageType( nDiff != 0 ) ) );
		}

		constexpr PageType resolve_ordinal( void ) const noexcept
		{
			return bOccupied ? iPage : INVALID_PAGE;
		}

		bool replace( PageType iPhysical, uint32_t& rCount ) noexcept
		{
			return SIRPageTableOps::replace( iPage, iPhysical, INVALID_PAGE, rCount );
		}
	};

	using Entry = WideEntry;

	SIR_FORCEINLINE constexpr uint32_t affine_slot( KeyType iKey ) const noexcept
	{
		const uint64_t nDelta = KeyType( iKey - m_iBase );
		if ( !m_nStrideShift ) {
			const KeyType iOrdinal = KeyType( nDelta * uint64_t( m_nInverse ) );
			return uint64_t( iOrdinal ) < m_nKeys ? uint32_t( iOrdinal ) : m_nKeys;
		}
		const uint64_t nMask = uint64_t( KeyType( -1 ) ) >> m_nStrideShift;
		const uint64_t iOrdinal = ( ( nDelta >> m_nStrideShift ) * uint64_t( m_nInverse ) ) & nMask;
		const bool bValid = ( iOrdinal < m_nKeys ) & ( ( nDelta & ( ( UINT64_C( 1 ) << m_nStrideShift ) - 1 ) ) == 0 );
		return bValid ? uint32_t( iOrdinal ) : m_nKeys;
	}

	SIR_FORCEINLINE uint32_t hashed_slot( KeyType iKey ) const noexcept
	{
		if ( m_nBitMask ) {
			return uint32_t( SIRSIMD::getBitManipulationKernels().extractBits( uint64_t( iKey ), m_nBitMask ) );
		}
		const uint64_t nHash = key_hash( iKey );
		if ( m_nSingleSeed ) {
			return salted_slot( nHash, m_nSingleSeed, m_nSlotMask );
		}
		const uint32_t iBucket = uint32_t( nHash >> 32 ) & m_nBucketMask;
		const PilotStorage nStored = m_pilots.data()[iBucket];
		const PilotSalt nSalt = PilotBits ? pilot_salt( uint32_t( nStored ) ) : PilotSalt( nStored );
		return partition_base( iBucket ) | salted_slot( nHash, nSalt, local_mask() );
	}

	bool detect_affine( const SIRSpan<const KeyType>& rKeys ) noexcept
	{
		const KeyType nStride = rKeys.size() > 1 ? KeyType( rKeys[1] - rKeys[0] ) : KeyType( 1 );
		if ( !nStride ) {
			return false;
		}
		const uint32_t nShift = SIRBitOps::firstBit( uint64_t( nStride ) );
		if ( rKeys.size() - 1 > ( uint64_t( KeyType( -1 ) ) >> nShift ) ) {
			return false;
		}
		for ( uint32_t i = 0; i < rKeys.size(); ++i ) {
			if ( KeyType( uint64_t( rKeys[0] ) + uint64_t( nStride ) * i ) != rKeys[i] ) {
				return false;
			}
		}
		uint64_t nInverse = 1;
		for ( uint32_t i = 1; i < sizeof( KeyType ) * 8; i <<= 1 ) {
			nInverse *= 2 - ( uint64_t( nStride ) >> nShift ) * nInverse;
		}
		m_iBase = rKeys[0];
		m_nInverse = KeyType( nInverse );
		m_nStrideShift = nShift;
		return true;
	}

	static SIR_FORCEINLINE uint64_t key_hash( KeyType iKey ) noexcept
	{
		if constexpr ( sizeof( KeyType ) <= 4 ) {
			return SIRHashOps::multiply( uint64_t( iKey ) );
		}
		return SIRHashOps::singleMultiply( uint64_t( iKey ) );
	}

	static SIR_FORCEINLINE PilotSalt pilot_salt( uint32_t nPilot ) noexcept
	{
		if constexpr ( PilotBits ) {
			return ( PilotSalt( nPilot ) << ( sizeof( PilotSalt ) * 8 - PilotBits ) ) | PilotSalt( UINT32_C( 0x3779 ) );
		} else if constexpr ( sizeof( KeyType ) <= 4 ) {
			return ( nPilot * UINT32_C( 0x9e3779b9 ) ) | 1u;
		}
		return uint64_t( nPilot ) * UINT64_C( 0x9e3779b97f4a7c15 );
	}

	static SIR_FORCEINLINE uint32_t salted_slot( uint64_t nHash, PilotSalt nSalt, uint32_t nMask ) noexcept
	{
		if constexpr ( sizeof( KeyType ) <= 4 ) {
			return SIRHashOps::saltedMultiplyHigh( static_cast<uint32_t>( nHash ), nSalt ) & nMask;
		}
		return uint32_t( SIRHashOps::singleMultiply( nHash ^ uint64_t( nSalt ) ) ) & nMask;
	}

	static SIR_FORCEINLINE uint32_t single_slot( uint64_t nHash, uint32_t nSeed, uint32_t nMask ) noexcept
	{
		return salted_slot( nHash, pilot_salt( nSeed ), nMask );
	}

	bool try_single_stage( const SIRSpan<const KeyType>& rKeys, const SIRSpan<const PageType>& rValues ) noexcept
	{
		if ( rKeys.size() > 64 ) {
			return false;
		}
		for ( uint32_t nSeed = 1; nSeed <= 32; ++nSeed ) {
			uint32_t i = 0;
			for ( ; i < rKeys.size(); ++i ) {
				Entry& rEntry = m_slots[single_slot( key_hash( rKeys[i] ), nSeed, m_nSlotMask )];
				if ( rEntry.occupied() ) {
					break;
				}
				rEntry.assign( rKeys[i], rValues[i] );
			}
			if ( i == rKeys.size() ) {
				m_nSingleSeed = pilot_salt( nSeed );
				return true;
			}
			for ( uint32_t j = 0; j < i; ++j ) {
				m_slots[single_slot( key_hash( rKeys[j] ), nSeed, m_nSlotMask )].clear_occupied();
			}
		}
		return false;
	}

	bool try_bit_index( const SIRSpan<const KeyType>& rKeys, const SIRSpan<const PageType>& rValues, bool& bFallback ) noexcept
	{
		SIRSIMDKernelTable& rKernels = SIRSIMD::getBitManipulationKernels();
		if ( rKernels.getBackend() != SIRSIMDBackend::BMI2 ) {
			bFallback = true;
			return false;
		}
		uint64_t nVarying = 0;
		for ( uint32_t i = 1; i < rKeys.size(); ++i ) {
			nVarying |= uint64_t( rKeys[i] ^ rKeys[0] );
		}
		const uint32_t nBits = SIRBitOps::nativeCount( nVarying );
		if ( !nBits || nBits >= 31 ) {
			bFallback = true;
			return false;
		}
		const uint32_t nSlots = 1u << nBits;
		if ( nSlots > rKeys.size() * 2 || nSlots < rKeys.size() ) {
			bFallback = true;
			return false;
		}
		const bool eResult = m_slots.resize( nSlots );
		if ( !eResult ) {
			return eResult;
		}
		for ( uint32_t i = 0; i < rKeys.size(); ++i ) {
			Entry& rEntry = m_slots[uint32_t( rKernels.extractBits( uint64_t( rKeys[i] ), nVarying ) )];
			if ( rEntry.occupied() ) {
				return false;
			}
			rEntry.assign( rKeys[i], rValues[i] );
			m_nSize += uint32_t( rValues[i] != INVALID_PAGE );
		}
		m_nKeys = uint32_t( rKeys.size() );
		m_nBitMask = nVarying;
		return true;
	}

	struct Bucket
	{
		uint32_t iHead = UINT32_MAX;
		uint32_t nCount = 0;
		uint32_t iBucket = 0;
	};

	struct BucketOrder
	{
		bool operator()( const Bucket& rA, const Bucket& rB ) const noexcept
		{
			return rA.nCount > rB.nCount || ( rA.nCount == rB.nCount && rA.iBucket < rB.iBucket );
		}
	};

	static SIR_FORCEINLINE uint32_t slot_for( uint64_t nHash, uint32_t nPilot, uint32_t nMask ) noexcept
	{
		return salted_slot( nHash, pilot_salt( nPilot ), nMask );
	}

	SIR_FORCEINLINE uint32_t partition_base( uint32_t iBucket ) const noexcept
	{
		if constexpr ( PartitionBits ) {
			return ( iBucket & m_partition.nMask ) << m_partition.nShift;
		}
		return 0;
	}

	SIR_FORCEINLINE uint32_t local_mask( void ) const noexcept
	{
		if constexpr ( PartitionBits ) {
			return m_partition.nLocalMask;
		}
		return m_nSlotMask;
	}

	static uint32_t ceil_power2( uint32_t n ) noexcept
	{
		uint32_t nResult = 1;
		while ( nResult < n ) {
			nResult <<= 1;
		}
		return nResult;
	}

	bool build( const SIRSpan<const KeyType>& rKeys, const SIRSpan<const PageType>& rValues ) noexcept
	{
		const uint32_t nCount = uint32_t( rKeys.size() );
		if ( !nCount ) {
			return true;
		}
		if ( detect_affine( rKeys ) ) {
			const bool eResult = m_affinePages.resize( nCount + 1 );
			if ( !eResult ) {
				return eResult;
			}
			for ( uint32_t i = 0; i < nCount; ++i ) {
				m_affinePages[i] = rValues[i];
				m_nSize += uint32_t( rValues[i] != INVALID_PAGE );
			}
			m_affinePages[nCount] = INVALID_PAGE;
			m_nKeys = nCount;
			m_bAffine = true;
			return eResult;
		}
		bool bFallback = false;
		const bool bBitIndex = try_bit_index( rKeys, rValues, bFallback );
		if ( !bFallback ) {
			return bBitIndex;
		}
		const uint32_t nBuckets = ceil_power2( ( nCount + 3 ) / 4 );
		const uint32_t nSlots = ceil_power2( nCount * 2 );
		bool eResult = m_slots.resize( nSlots );
		if ( !eResult ) {
			return eResult;
		}
		m_nSlotMask = nSlots - 1;
		if ( try_single_stage( rKeys, rValues ) ) {
			m_nKeys = nCount;
			for ( uint32_t i = 0; i < nCount; ++i ) {
				m_nSize += uint32_t( rValues[i] != INVALID_PAGE );
			}
			return true;
		}
		SIRPageTableOps::ExactVector<Bucket> buckets( m_pAllocator );
		SIRPageTableOps::ExactVector<uint32_t> next( m_pAllocator );
		SIRPageTableOps::ExactVector<uint64_t> hashes( m_pAllocator );
		eResult = buckets.resize( nBuckets );
		if ( !eResult ) {
			return eResult;
		}
		eResult = next.resize( nCount );
		if ( !eResult ) {
			return eResult;
		}
		eResult = hashes.resize( nCount );
		if ( !eResult ) {
			return eResult;
		}
		eResult = m_pilots.resize( nBuckets );
		if ( !eResult ) {
			return eResult;
		}
		m_nBucketMask = nBuckets - 1;
		if constexpr ( PartitionBits ) {
			const uint32_t nPartitions = nBuckets < ( 1u << PartitionBits ) ? nBuckets : ( 1u << PartitionBits );
			m_partition.nLocalMask = nSlots / nPartitions - 1;
			m_partition.nMask = nBuckets - nBuckets / nPartitions;
			m_partition.nShift = SIRBitOps::firstBit( uint64_t( nSlots / nBuckets ) );
		}
		for ( uint32_t i = 0; i < nBuckets; ++i ) {
			buckets[i].iBucket = i;
		}
		for ( uint32_t i = 0; i < nCount; ++i ) {
			const uint64_t nHash = key_hash( rKeys[i] );
			hashes[i] = nHash;
			Bucket& rBucket = buckets[uint32_t( nHash >> 32 ) & m_nBucketMask];
			for ( uint32_t j = rBucket.iHead; j != UINT32_MAX; j = next[j] ) {
				if ( rKeys[j] == rKeys[i] ) {
					return false;
				}
			}
			next[i] = rBucket.iHead;
			rBucket.iHead = i;
			++rBucket.nCount;
		}
		SIRAlgorithms::sort( buckets.data(), buckets.size(), BucketOrder{} );
		for ( uint32_t i = 0; i < nBuckets && buckets[i].nCount; ++i ) {
			const Bucket& rBucket = buckets[i];
			bool bPlaced = false;
			for ( uint32_t nPilot = 0; nPilot < ( PilotBits == 8 ? 256u : 65536u ); ++nPilot ) {
				uint32_t j = rBucket.iHead;
				for ( ; j != UINT32_MAX; j = next[j] ) {
					Entry& rEntry = m_slots[( partition_base( rBucket.iBucket ) | slot_for( hashes[j], nPilot, local_mask() ) )];
					if ( rEntry.occupied() ) {
						break;
					}
					rEntry.assign( rKeys[j], rValues[j] );
				}
				if ( j == UINT32_MAX ) {
					m_pilots[rBucket.iBucket] = PilotBits ? PilotStorage( nPilot ) : PilotStorage( pilot_salt( nPilot ) );
					bPlaced = true;
					break;
				}
				for ( uint32_t k = rBucket.iHead; k != j; k = next[k] ) {
					m_slots[( partition_base( rBucket.iBucket ) | slot_for( hashes[k], nPilot, local_mask() ) )].clear_occupied();
				}
			}
			if ( !bPlaced ) {
				return false;
			}
		}
		m_nKeys = nCount;
		for ( uint32_t i = 0; i < nCount; ++i ) {
			m_nSize += uint32_t( rValues[i] != INVALID_PAGE );
		}
		return true;
	}

	const SIRContainerAllocator *m_pAllocator;
	SIRPageTableOps::ExactVector<PilotStorage> m_pilots;
	SIRPageTableOps::ExactVector<Entry> m_slots;
	SIRPageTableOps::ExactVector<PageType> m_affinePages;
	uint32_t m_nSlotMask = 0;
	uint32_t m_nBucketMask = 0;

	struct PartitionState
	{
		uint32_t nMask = 0;
		uint32_t nShift = 0;
		uint32_t nLocalMask = 0;
	};

	struct EmptyPartitionState
	{
	};

	typename std::conditional<( PartitionBits != 0 ), PartitionState, EmptyPartitionState>::type m_partition;
	uint32_t m_nKeys = 0;
	uint32_t m_nSize = 0;
	KeyType m_iBase = 0;
	KeyType m_nInverse = 0;
	uint32_t m_nStrideShift = 0;
	bool m_bAffine = false;
	PilotSalt m_nSingleSeed = 0;
	uint64_t m_nBitMask = 0;
};
#endif // __SIR_PERFECTPAGETABLE_H__
