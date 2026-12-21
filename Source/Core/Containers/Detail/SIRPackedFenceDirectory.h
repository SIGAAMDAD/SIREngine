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

#ifndef __SIR_PACKEDFENCEDIRECTORY_H__
#define __SIR_PACKEDFENCEDIRECTORY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Sequences/SIRInlineVector.h>
#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/Base/SIRBitOps.h>
#include <Core/Algorithms/SIRMemoryOps.h>

// Dense maxima for nonempty occupancy words. The sparse slots remain the
// lifetime authority; allocation failure disables only the accelerator.
template <typename Key>
class SIRPackedFenceDirectory
{
public:
	struct Fence
	{
		Key nKey;
		uint32_t iSlot;
	};

	explicit SIRPackedFenceDirectory( const SIRContainerAllocator *pAllocator ) noexcept
		: m_fences( pAllocator )
	{
		static_assert( std::is_integral<Key>::value, "Fence keys must be integral" );
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRPackedFenceDirectory, CAN_FALLIBLE_COPY>::Type;

	SIRPackedFenceDirectory( CopyArgument rOther )
		: SIRPackedFenceDirectory( rOther.m_fences.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRPackedFenceDirectory( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRPackedFenceDirectory( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRPackedFenceDirectory& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRPackedFenceDirectory *pDestination, const SIRPackedFenceDirectory& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRPackedFenceDirectory( rSource.m_fences.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRPackedFenceDirectory();
		return false;
	}

	bool try_copy_from( const SIRPackedFenceDirectory& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRPackedFenceDirectory replacement( m_fences.get_allocator() );
		if ( !replacement.m_fences.try_copy_from( rOther.m_fences ) ) {
			return false;
		}
		replacement.m_nCount = rOther.m_nCount;
		*this = std::move( replacement );
		return true;
	}
	SIRPackedFenceDirectory( SIRPackedFenceDirectory&& rOther ) noexcept
		: SIRPackedFenceDirectory( rOther.m_fences.get_allocator() )
	{
		*this = std::move( rOther );
	}

	SIRPackedFenceDirectory& operator=( SIRPackedFenceDirectory&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_fences = std::move( rOther.m_fences );
			m_nCount = std::exchange( rOther.m_nCount, 0u );
		}
		return *this;
	}

	~SIRPackedFenceDirectory( void ) noexcept = default;


	void clear( void ) noexcept
	{
		m_fences.clear();
		m_nCount = 0;
	}

	constexpr bool available( void ) const noexcept
	{
		return m_nCount != 0;
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nCount;
	}

	constexpr const Fence& operator[]( uint32_t iFence ) const noexcept
	{
		return m_fences.data()[iFence];
	}

	uint32_t lower_bound( Key nKey ) const noexcept
	{
		return SIRAlgorithms::lowerBoundMember<Fence, Key, &Fence::nKey>( m_fences.data(), m_nCount, nKey );
	}

	template <typename KeyAt>
	void rebuild( const uint64_t *pOccupied, uint32_t nSlots, const KeyAt& rKeyAt )
	{
		m_nCount = 0;
		const uint32_t nWords = nSlots / 64 + static_cast<uint32_t>( nSlots % 64 != 0 );
		if ( m_fences.resize( nWords ) != true ) {
			clear();
			return;
		}

		Fence *pFences = m_fences.data();
		for ( uint32_t iWord = 0; iWord < nWords; ++iWord ) {
			const uint64_t nOccupied = pOccupied[iWord];
			if ( nOccupied != 0 ) {
				const uint32_t iSlot = iWord * 64 + SIRBitOps::lastBit( nOccupied );
				pFences[m_nCount++] = Fence{ rKeyAt( iSlot ), iSlot };
			}
		}
	}

	template <typename KeyAt>
	void refresh( const uint64_t *pOccupied, uint32_t iFirstWord, uint32_t iLastWord, const KeyAt& rKeyAt ) noexcept
	{
		if ( m_fences.empty() ) {
			return;
		}

		Fence *pFences = m_fences.data();
		// A completely represented word directory needs no index search.
		if ( m_nCount == m_fences.size() ) {
			bool bAllPresent = true;
			for ( uint32_t iWord = iFirstWord; iWord <= iLastWord; ++iWord ) {
				if ( pOccupied[iWord] == 0 ) {
					bAllPresent = false;
					break;
				}
			}
			if ( bAllPresent ) {
				for ( uint32_t iWord = iFirstWord; iWord <= iLastWord; ++iWord ) {
					const uint32_t iSlot = iWord * 64 + SIRBitOps::lastBit( pOccupied[iWord] );
					pFences[iWord] = Fence{ rKeyAt( iSlot ), iSlot };
				}
				return;
			}
		}

		const uint32_t iFirst = SIRAlgorithms::lowerBoundMember<Fence, uint32_t, &Fence::iSlot>( pFences, m_nCount, iFirstWord * 64 );
		uint32_t iEnd = iFirst;
		while ( iEnd < m_nCount && pFences[iEnd].iSlot / 64 <= iLastWord ) {
			++iEnd;
		}
		uint32_t nNewFences = 0;
		for ( uint32_t iWord = iFirstWord; iWord <= iLastWord; ++iWord ) {
			nNewFences += static_cast<uint32_t>( pOccupied[iWord] != 0 );
		}
		const uint32_t iTail = iFirst + nNewFences;
		if ( iTail != iEnd && iEnd != m_nCount ) {
			SIRMemoryOps::moveBytes( pFences + iTail, pFences + iEnd, static_cast<size_t>( m_nCount - iEnd ) * sizeof( Fence ) );
		}

		uint32_t iWrite = iFirst;
		for ( uint32_t iWord = iFirstWord; iWord <= iLastWord; ++iWord ) {
			const uint64_t nOccupied = pOccupied[iWord];
			if ( nOccupied != 0 ) {
				const uint32_t iSlot = iWord * 64 + SIRBitOps::lastBit( nOccupied );
				pFences[iWrite++] = Fence{ rKeyAt( iSlot ), iSlot };
			}
		}
		m_nCount = iTail + ( m_nCount - iEnd );
	}

private:
	SIRInlineVector<Fence, 4> m_fences;
	uint32_t m_nCount = 0;
};

#endif // __SIR_PACKEDFENCEDIRECTORY_H__
