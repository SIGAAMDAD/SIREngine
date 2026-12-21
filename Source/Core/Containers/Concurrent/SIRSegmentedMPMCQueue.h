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

#ifndef __SIR_SEGMENTEDMPMCQUEUE_H__
#define __SIR_SEGMENTEDMPMCQUEUE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Concurrent/SIRMPMCQueue.h>

// A queue of contiguous payload blocks. One claim per block; consumer-local
// cursors may drain a claimed block in smaller pieces. Claim order is FIFO,
// completion order across consumers is unspecified. Flush local tails explicitly.
template <typename T, uint32_t BlockSize = 64>
class SIRSegmentedMPMCQueue
{
	static_assert( BlockSize != 0 && std::is_trivially_copyable<T>::value, "Trivial block payload" );

public:
	struct Block
	{
		T szValues[BlockSize]{};
		uint32_t nCount = 0;
	};

	struct ConsumerCache
	{
		ConsumerCache( void ) noexcept = default;
		ConsumerCache( const ConsumerCache& ) = delete;
		ConsumerCache& operator=( const ConsumerCache& ) = delete;
		ConsumerCache( ConsumerCache&& ) = delete;
		ConsumerCache& operator=( ConsumerCache&& ) = delete;
		~ConsumerCache( void ) = default;

		Block block;
		uint32_t iRead = 0;
	};

	explicit SIRSegmentedMPMCQueue( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Queue( pAllocator )
	{
	}
	SIRSegmentedMPMCQueue( const SIRSegmentedMPMCQueue& ) = delete;
	SIRSegmentedMPMCQueue& operator=( const SIRSegmentedMPMCQueue& ) = delete;
	SIRSegmentedMPMCQueue( SIRSegmentedMPMCQueue&& ) = delete;
	SIRSegmentedMPMCQueue& operator=( SIRSegmentedMPMCQueue&& ) = delete;
	~SIRSegmentedMPMCQueue( void ) = default;

	bool initialize( uint32_t nBlocks ) noexcept
	{
		return m_Queue.initialize( nBlocks );
	}

	bool try_push_block( const Block& rBlock ) noexcept
	{
		if ( rBlock.nCount == 0 || rBlock.nCount > BlockSize ) {
			return false;
		}
		return m_Queue.push( rBlock );
	}

	bool try_pop_block( Block& rBlock ) noexcept
	{
		return m_Queue.pop( rBlock );
	}

	bool try_pop_cached( ConsumerCache& rCache, T& rValue ) noexcept
	{
		if ( rCache.iRead == rCache.block.nCount ) {
			const bool eResult = try_pop_block( rCache.block );
			if ( !eResult ) {
				return eResult;
			}
			rCache.iRead = 0;
		}
		rValue = rCache.block.szValues[rCache.iRead++];
		return true;
	}

private:
	SIRMPMCQueue<Block> m_Queue;
};

#endif // __SIR_SEGMENTEDMPMCQUEUE_H__
