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

#ifndef __SIR_FIXED_SLOT_STORAGE_H__
#define __SIR_FIXED_SLOT_STORAGE_H__

#include <Core/Algorithms/SIRArithmeticOps.h>
#include <Core/Algorithms/SIRBitOps.h>
#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdint>
#include <cstring>
#if defined( _MSC_VER )
#include <intrin.h>
#endif

// Stateless fixed-slot mechanisms. Callers own synchronization, metadata,
// backing memory, slot validity and reclamation policy.
class SIRFixedSlotStorage
{
public:
	static constexpr uint32_t INVALID_SLOT = UINT32_MAX;
	static constexpr uint32_t MAX_BLOCK_BYTES = 2048;
	static constexpr uint32_t COARSE_CLASS_COUNT = 8;
	static constexpr uint32_t FINE_CLASS_COUNT = 32;

	static uint32_t coarseClass( uint32_t nBytes ) noexcept
	{
		if ( nBytes == 0 || nBytes > MAX_BLOCK_BYTES ) {
			return INVALID_SLOT;
		}
		return SIRBitOps::lastBit32( ( nBytes - 1 ) | 15u ) - 3u;
	}

	// Small-object allocators accept only powers of two up to 32 bytes.
	static constexpr bool validSmallAlignment( uint32_t nAlignment, uint32_t nMaximum ) noexcept
	{
		const uint32_t nBit = nAlignment - 1;
		return nBit < 32 && nBit < nMaximum && ( ( 0x8000808bu >> nBit ) & 1u ) != 0;
	}

	static constexpr uint32_t coarseBytes( uint32_t iClass ) noexcept
	{
		return iClass < COARSE_CLASS_COUNT ? 16u << iClass : 0;
	}

	static constexpr uint32_t fineClass( uint32_t nBytes ) noexcept
	{
		if ( nBytes == 0 || nBytes > MAX_BLOCK_BYTES ) {
			return INVALID_SLOT;
		}
		if ( nBytes <= 256 ) {
			return ( nBytes - 1 ) >> 4;
		}
		if ( nBytes <= 512 ) {
			return 16 + ( ( nBytes - 257 ) >> 5 );
		}
		if ( nBytes <= 1024 ) {
			return 24 + ( ( nBytes - 513 ) >> 7 );
		}
		return 28 + ( ( nBytes - 1025 ) >> 8 );
	}

	static constexpr uint32_t fineBytes( uint32_t iClass ) noexcept
	{
		if ( iClass < 16 ) {
			return ( iClass + 1 ) * 16;
		}
		if ( iClass < 24 ) {
			return 256 + ( iClass - 15 ) * 32;
		}
		if ( iClass < 28 ) {
			return 512 + ( iClass - 23 ) * 128;
		}
		return iClass < FINE_CLASS_COUNT ? 1024 + ( iClass - 27 ) * 256 : 0;
	}

	static uint32_t bucketClassCount( uint32_t nProfile ) noexcept
	{
		constexpr uint32_t CLASS_COUNTS[] = { 40, COARSE_CLASS_COUNT, 24, FINE_CLASS_COUNT };
		return nProfile < 4 ? CLASS_COUNTS[nProfile] : 0;
	}

	static uint32_t bucketClassBytes( uint32_t iClass, uint32_t nProfile, uint32_t nAlignment ) noexcept
	{
		if ( iClass >= bucketClassCount( nProfile ) ) {
			return 0;
		}
		if ( nProfile == 1 ) {
			return coarseBytes( iClass );
		}
		if ( nProfile == 0 && nAlignment == 8 ) {
			if ( iClass < 16 ) {
				return ( iClass + 1 ) * 8;
			}
			if ( iClass < 24 ) {
				return 128 + ( iClass - 15 ) * 16;
			}
			if ( iClass < 32 ) {
				return 256 + ( iClass - 23 ) * 32;
			}
			return 512 + ( iClass - 31 ) * 192;
		}
		if ( iClass < 16 ) {
			return fineBytes( iClass );
		}
		if ( nProfile == 2 ) {
			constexpr uint32_t EXTRA[] = { 512, 768, 1024, 1152, 1280, 1536, 1792, 2048 };
			return EXTRA[iClass - 16];
		}
		if ( iClass < 24 ) {
			return fineBytes( iClass );
		}
		if ( nProfile == 3 ) {
			constexpr uint32_t EXTRA[] = { 640, 768, 896, 1024, 1280, 1536, 1792, 2048 };
			return EXTRA[iClass - 24];
		}
		if ( iClass < 32 ) {
			return 512 + ( iClass - 23 ) * 64;
		}
		return 1024 + ( iClass - 31 ) * 128;
	}

	static uint8_t *address( uint8_t *pBase, uint64_t iSlot, uint32_t nStride ) noexcept
	{
		return pBase + iSlot * nStride;
	}

	static constexpr uint64_t index( uint64_t nOffset, uint32_t nStride, uint32_t nShift ) noexcept
	{
		return nShift != 0 ? nOffset >> nShift : nOffset / nStride;
	}

	static void pop( uint32_t& iHead, const void *pSlot ) noexcept
	{
		std::memcpy( &iHead, pSlot, sizeof( iHead ) );
	}

	static void push( uint32_t& iHead, void *pSlot, uint32_t iSlot ) noexcept
	{
		std::memcpy( pSlot, &iHead, sizeof( iHead ) );
		iHead = iSlot;
	}

	static constexpr uint64_t bitMask( uint64_t iSlot ) noexcept
	{
		return uint64_t( 1 ) << ( iSlot & 63 );
	}

	static bool isLive( const uint64_t *pBits, uint64_t iSlot ) noexcept
	{
		return ( pBits[iSlot >> 6] & bitMask( iSlot ) ) != 0;
	}

	static void markLive( uint64_t *pBits, uint64_t iSlot ) noexcept
	{
		pBits[iSlot >> 6] |= bitMask( iSlot );
	}

	static void markLiveRange( uint64_t *pBits, uint64_t iBegin, uint64_t nCount ) noexcept
	{
		while ( nCount != 0 ) {
			const uint64_t nBit = iBegin & 63;
			const uint64_t nRemaining = 64 - nBit;
			const uint64_t nTake = nCount < nRemaining ? nCount : nRemaining;
			const uint64_t nMask = ( UINT64_MAX >> ( 64 - nTake ) ) << nBit;
			pBits[iBegin >> 6] |= nMask;
			iBegin += nTake;
			nCount -= nTake;
		}
	}

	static bool clearLive( uint64_t *pBits, uint64_t iSlot ) noexcept
	{
		uint64_t& nWord = pBits[iSlot >> 6];
		const uint64_t nMask = bitMask( iSlot );
		if ( ( nWord & nMask ) == 0 ) {
			return false;
		}
		nWord &= ~nMask;
		return true;
	}

	static bool commitmentTarget( uint64_t nRequired, uint64_t nIncrement, uint64_t nCapacity, uint64_t nPageBytes, uint64_t& nTarget ) noexcept
	{
		if ( !SIRArithmeticOps::roundUpMultiple( nRequired, nIncrement, &nTarget ) ) {
			return false;
		}
		if ( nTarget > nCapacity ) {
			if ( !SIRArithmeticOps::roundUpMultiple( nRequired, nPageBytes, &nTarget ) ) {
				return false;
			}
		}
		return nTarget <= nCapacity;
	}

	// Newton iteration modulo 2^32. The odd factor has an inverse;
	// each iteration doubles the number of correct low bits.
	static constexpr uint32_t oddInverse32( uint32_t nOdd ) noexcept
	{
		uint32_t nInverse = 1;
		for ( uint32_t i = 0; i < 5; ++i ) {
			nInverse *= 2u - nOdd * nInverse;
		}
		return nInverse;
	}

	// If stride = odd * 2^shift, rotate the modular product right by shift.
	// A result below an exact capacity <= UINT32_MAX / stride proves both
	// alignment and quotient, without a second multiply or wide division.
	static constexpr uint32_t exactIndex32( uint32_t nOffset, uint32_t nInverse, uint32_t nShift ) noexcept
	{
		const uint32_t nProduct = nOffset * nInverse;
		return ( nProduct >> nShift ) | ( nProduct << ( ( 32u - nShift ) & 31u ) );
	}

	// Ceiling reciprocal; input offsets are restricted to uint32_t.
	static constexpr uint64_t reciprocal( uint32_t nStride ) noexcept
	{
		return ( ( uint64_t( 1 ) << 32 ) + nStride - 1 ) / nStride;
	}

	static uint32_t reciprocalIndex( uint32_t nOffset, uint32_t nStride, uint64_t nReciprocal ) noexcept
	{
		uint32_t iSlot = static_cast<uint32_t>( ( uint64_t( nOffset ) * nReciprocal ) >> 32 );
		if ( uint64_t( iSlot ) * nStride > nOffset ) {
			--iSlot;
		}
		return iSlot;
	}
};

// Owner-exclusive allocation-site binding. The backing allocator must remain
// initialized for the binding's lifetime; callers discard bindings at shutdown.
class SIRSizeClassAllocator;
class SIRReclaimableSizeClassAllocator;

template <typename TStorage, uint32_t nBytes, bool bAccountRequested>
class SIRBoundSizeClass
{
public:
	static_assert( nBytes > 0 && nBytes <= SIRFixedSlotStorage::MAX_BLOCK_BYTES, "Unsupported fixed allocation size" );

	void *alloc( void ) noexcept
	{
		if ( m_pStorage == nullptr ) {
			return nullptr;
		}
		void *pMemory = m_pStorage->alloc();
		if constexpr ( bAccountRequested ) {
			if ( pMemory != nullptr ) {
				*m_pLiveBytes += nBytes;
			}
		}
		return pMemory;
	}

	bool free( void *pMemory ) noexcept
	{
		if ( m_pStorage == nullptr ) {
			return false;
		}
		if constexpr ( bAccountRequested ) {
			if ( *m_pLiveBytes < nBytes ) {
				return false;
			}
		}
		if ( !m_pStorage->free( pMemory ) ) {
			return false;
		}
		if constexpr ( bAccountRequested ) {
			*m_pLiveBytes -= nBytes;
		}
		return true;
	}

	bool isValid( void ) const noexcept
	{
		return m_pStorage != nullptr;
	}

private:
	friend class SIRSizeClassAllocator;
	friend class SIRReclaimableSizeClassAllocator;

	SIRBoundSizeClass( TStorage *pStorage, uint64_t *pLiveBytes ) noexcept
		: m_pStorage( pStorage ),
		  m_pLiveBytes( pLiveBytes )
	{
	}

	TStorage *m_pStorage;
	uint64_t *m_pLiveBytes;
};

#endif // __SIR_FIXED_SLOT_STORAGE_H__
