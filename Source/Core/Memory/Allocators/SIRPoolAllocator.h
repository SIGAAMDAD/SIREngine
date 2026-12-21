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

#ifndef __SIR_POOLALLOCATOR_H__
#define __SIR_POOLALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Allocators/SIRFixedSlotStorage.h>
#include <cstdint>
#include <cstring>

class SIRMemorySegment;

// Fixed-size, single-owner pool. free slots contain an intrusive 32-bit
// next-free index. Occupied slots contain no allocation header.
// Commitment advances by a contiguous prefix; freed slots remain warm.
// release builds require well-formed single frees by the owning caller.
class SIRPoolAllocator
{
public:
	SIRPoolAllocator( void );
	SIRPoolAllocator( const SIRPoolAllocator& ) = delete;
	SIRPoolAllocator& operator=( const SIRPoolAllocator& ) = delete;
	SIRPoolAllocator( SIRPoolAllocator&& ) = delete;
	SIRPoolAllocator& operator=( SIRPoolAllocator&& ) = delete;

	bool init( SIRMemorySegment *pSegment, uint32_t nObjectBytes, uint32_t nAlignment = 16, uint64_t nCommitIncrementBytes = 0 );

	void *alloc( void )
	{
		return allocImpl<true>();
	}

	void *allocCommitted( void )
	{
		return allocImpl<false>();
	}

private:
	friend class SIRAllocationRouter;
	template <bool AllowCommit>
	void *allocImpl( void )
	{
		if ( m_pSegment == nullptr ) {
			return nullptr;
		}

		uint32_t nIndex = m_nFreeHead;
		if ( m_nMagazineCount != 0 ) {
			nIndex = m_nMagazine[--m_nMagazineCount];
		} else if ( nIndex != SIR_POOL_INVALID_SLOT ) {
			SIRFixedSlotStorage::pop( m_nFreeHead, slotAddress( nIndex ) );
		} else {
			if ( m_nFreshIndex >= m_nCommittedSlots ) {
				if constexpr ( !AllowCommit ) {
					return nullptr;
				} else if ( !commitToSlotCount( m_nFreshIndex + 1 ) ) {
					return nullptr;
				}
			}
			nIndex = m_nFreshIndex++;
		}

		++m_nLiveCount;
		SIRFixedSlotStorage::markLive( m_pLiveBits, nIndex );
		return slotAddress( nIndex );
	}

public:
	// Returns a successfully allocated prefix; the remaining output entries are untouched.
	uint32_t allocMany( void **ppOutput, uint32_t nCount )
	{
		if ( m_pSegment == nullptr || ppOutput == nullptr ) {
			return 0;
		}
		uint32_t nDone = 0;
		uint32_t nMagazineCount = m_nMagazineCount;
		while ( nDone < nCount && nMagazineCount != 0 ) {
			const uint32_t nIndex = m_nMagazine[--nMagazineCount];
			SIRFixedSlotStorage::markLive( m_pLiveBits, nIndex );
			ppOutput[nDone++] = slotAddress( nIndex );
		}
		m_nMagazineCount = nMagazineCount;
		uint32_t nFreeHead = m_nFreeHead;
		while ( nDone < nCount && nFreeHead != SIR_POOL_INVALID_SLOT ) {
			const uint32_t nIndex = nFreeHead;
			uint8_t *pSlot = slotAddress( nIndex );
			SIRFixedSlotStorage::pop( nFreeHead, pSlot );
			SIRFixedSlotStorage::markLive( m_pLiveBits, nIndex );
			ppOutput[nDone++] = pSlot;
		}
		m_nFreeHead = nFreeHead;
		while ( nDone < nCount && m_nFreshIndex < m_nCapacitySlots ) {
			uint32_t nTake = nCount - nDone;
			if ( nTake > m_nCapacitySlots - m_nFreshIndex ) {
				nTake = m_nCapacitySlots - m_nFreshIndex;
			}
			if ( nTake > m_nCommittedSlots - m_nFreshIndex && !commitToSlotCount( m_nFreshIndex + nTake ) ) {
				if ( m_nFreshIndex == m_nCommittedSlots && !commitToSlotCount( m_nFreshIndex + 1 ) ) {
					break;
				}
				nTake = m_nCommittedSlots - m_nFreshIndex;
				if ( nTake > nCount - nDone ) {
					nTake = nCount - nDone;
				}
			}
			SIRFixedSlotStorage::markLiveRange( m_pLiveBits, m_nFreshIndex, nTake );
			uint8_t *pSlot = slotAddress( m_nFreshIndex );
			for ( uint32_t i = 0; i < nTake; ++i ) {
				ppOutput[nDone++] = pSlot;
				if ( i + 1 < nTake ) {
					pSlot += m_nSlotStride;
				}
			}
			m_nFreshIndex += nTake;
		}
		m_nLiveCount += nDone;
		return nDone;
	}

	uint32_t freeMany( void *const *ppMemory, uint32_t nCount )
	{
		if ( ppMemory == nullptr || m_pSegment == nullptr || m_nLiveCount == 0 ) {
			return 0;
		}
		// A complete bulk release starts a fresh allocation epoch. Validate
		// every slot before discarding the old free-list representation.
		if ( nCount >= 64 && nCount == m_nLiveCount ) {
			uint32_t i = 0;
			for ( ; i < nCount; ++i ) {
				const uint32_t nSlot = decodeSlot( ppMemory[i] );
				if ( nSlot == SIR_POOL_INVALID_SLOT || !SIRFixedSlotStorage::clearLive( m_pLiveBits, nSlot ) ) {
					break;
				}
			}
			if ( i == nCount ) {
				m_nFreshIndex = 0;
				m_nMagazineCount = 0;
				m_nFreeHead = SIR_POOL_INVALID_SLOT;
				m_nLiveCount = 0;
				return nCount;
			}
			// Restore the validated prefix before the ordinary partial-release path.
			while ( i != 0 ) {
				SIRFixedSlotStorage::markLive( m_pLiveBits, decodeSlot( ppMemory[--i] ) );
			}
		}
		uint32_t nDone = 0;
		uint32_t nMagazineCount = m_nMagazineCount;
		uint32_t iFreeHead = m_nFreeHead;
		for ( uint32_t i = 0; i < nCount; ++i ) {
			void *pMemory = ppMemory[i];
			if ( pMemory == nullptr ) {
				continue;
			}
			const uint32_t nSlot = decodeSlot( pMemory );
			if ( nSlot == SIR_POOL_INVALID_SLOT || !SIRFixedSlotStorage::clearLive( m_pLiveBits, nSlot ) ) {
				continue;
			}
			if ( nMagazineCount < SIR_POOL_MAGAZINE_CAPACITY ) {
				m_nMagazine[nMagazineCount++] = nSlot;
			} else {
				SIRFixedSlotStorage::push( iFreeHead, pMemory, nSlot );
			}
			++nDone;
		}
		m_nMagazineCount = nMagazineCount;
		m_nFreeHead = iFreeHead;
		m_nLiveCount -= nDone;
		return nDone;
	}

	bool free( void *pMemory )
	{
		if ( m_pSegment == nullptr || pMemory == nullptr || m_nLiveCount == 0 ) {
			return false;
		}

		const uint32_t nSlot = decodeSlot( pMemory );
		if ( nSlot == SIR_POOL_INVALID_SLOT ) {
			return false;
		}
		if ( !SIRFixedSlotStorage::clearLive( m_pLiveBits, nSlot ) ) {
			return false;
		}

		if ( m_nMagazineCount < SIR_POOL_MAGAZINE_CAPACITY ) {
			m_nMagazine[m_nMagazineCount++] = nSlot;
		} else {
			SIRFixedSlotStorage::push( m_nFreeHead, pMemory, nSlot );
		}
		--m_nLiveCount;
		return true;
	}

	// Cold operations. reset/shutdown require no live objects.
	bool precommitSlots( uint32_t nSlots );
	bool reset( bool bDecommit = false );
	bool shutdown( void );

	bool supportsStorage( size_t nBytes, size_t nAlignment ) const noexcept
	{
		return m_pSegment != nullptr && nBytes <= m_nObjectBytes && nAlignment != 0 && reinterpret_cast<uintptr_t>( m_pBase ) % nAlignment == 0 &&
			   m_nSlotStride % nAlignment == 0;
	}

	constexpr SIRMemorySegment *getSegment( void ) const noexcept
	{
		return m_pSegment;
	}

	uint32_t getObjectBytes( void ) const;
	uint32_t getSlotStride( void ) const;
	uint32_t getCapacitySlots( void ) const;
	uint32_t getLiveSlots( void ) const;
	uint32_t getFreshSlots( void ) const;
	uint64_t getCommittedPrefixBytes( void ) const;

private:
	static constexpr uint32_t SIR_POOL_INVALID_SLOT = SIRFixedSlotStorage::INVALID_SLOT;

	uint32_t decodeSlot( const void *pMemory ) const
	{
		const uintptr_t nAddress = reinterpret_cast<uintptr_t>( pMemory );
		const uintptr_t nFirstAddress = reinterpret_cast<uintptr_t>( m_pBase );
		if ( nAddress < nFirstAddress ) {
			return SIR_POOL_INVALID_SLOT;
		}

		const uintptr_t nOffset = nAddress - nFirstAddress;
		uintptr_t nIndex = 0;
		if ( m_nStrideShift != 0 ) {
			if ( ( nOffset & ( m_nSlotStride - 1 ) ) != 0 ) {
				return SIR_POOL_INVALID_SLOT;
			}
			nIndex = nOffset >> m_nStrideShift;
		} else if ( nOffset <= std::numeric_limits<uint32_t>::max() ) {
			// Divisible offsets have an exact quotient; reject other offsets.
			nIndex = static_cast<uintptr_t>( ( static_cast<uint64_t>( nOffset ) * m_nStrideReciprocal ) >> 32 );
			if ( nIndex * m_nSlotStride != nOffset ) {
				return SIR_POOL_INVALID_SLOT;
			}
		} else {
			// Huge segments may exceed the 32-bit reciprocal domain.
			if ( nOffset % m_nSlotStride != 0 ) {
				return SIR_POOL_INVALID_SLOT;
			}
			nIndex = nOffset / m_nSlotStride;
		}
		if ( nIndex >= m_nFreshIndex ) {
			return SIR_POOL_INVALID_SLOT;
		}
		return static_cast<uint32_t>( nIndex );
	}

	bool commitToSlotCount( uint32_t nSlots );

	uint8_t *slotAddress( uint32_t nIndex ) const
	{
		return SIRFixedSlotStorage::address( m_pBase, nIndex, m_nSlotStride );
	}

	SIRMemorySegment *m_pSegment;
	uint8_t *m_pBase;
	// Base is the first aligned slot; no separate first-offset hot field.
	uint32_t m_nStrideReciprocal;
	uint32_t m_nStrideShift;
	uint64_t m_nCommittedPrefixBytes;
	uint64_t m_nCommitIncrementBytes;
	uint32_t m_nObjectBytes;
	uint32_t m_nSlotStride;
	uint32_t m_nCapacitySlots;
	uint32_t m_nFreshIndex;
	uint32_t m_nFreeHead;
	uint32_t m_nLiveCount;
	uint64_t *m_pLiveBits;
	uint64_t m_nLiveBitmapWords;
	static constexpr uint32_t SIR_POOL_MAGAZINE_CAPACITY = 64;
	uint32_t m_nCommittedSlots = 0;
	uint32_t m_nMagazineCount = 0;
	uint32_t m_nMagazine[SIR_POOL_MAGAZINE_CAPACITY];
};

#endif // __SIR_POOLALLOCATOR_H__
