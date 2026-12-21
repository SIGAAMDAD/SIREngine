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

#ifndef __SIR_SHARDEDQUEUE_H__
#define __SIR_SHARDEDQUEUE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Concurrent/SIRSPSCQueue.h>
#include <Core/Containers/Concurrent/SIRMPMCQueue.h>
#include <Core/Containers/Detail/SIRConcurrentStorage.h>
#include <Core/Containers/Detail/SIRConcurrentRingOps.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>

// Fixed lanes, FIFO within each lane only. With MultiConsumer=false exactly
// one producer per lane and one consumer overall. Each consumer owns a cursor.
template <typename T, bool MultiConsumer = false, bool Sticky = false>
class SIRShardedQueue
{
public:
	explicit SIRShardedQueue( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Lanes( pAllocator )
	{
	}

	SIRShardedQueue( const SIRShardedQueue& ) = delete;
	SIRShardedQueue& operator=( const SIRShardedQueue& ) = delete;
	SIRShardedQueue( SIRShardedQueue&& ) = delete;
	SIRShardedQueue& operator=( SIRShardedQueue&& ) = delete;
	~SIRShardedQueue( void ) = default;

	bool initialize( uint32_t nLanes, uint32_t nCapacityPerLane ) noexcept
	{
		if ( nLanes == 0 || !SIRConcurrentRingOps::valid_capacity( nCapacityPerLane ) ) {
			return false;
		}
		bool eResult = m_Lanes.initialize( nLanes, m_Lanes.get_allocator() );
		if ( !eResult ) {
			return eResult;
		}
		for ( uint32_t i = 0; i < nLanes; ++i ) {
			eResult = m_Lanes[i].initialize( nCapacityPerLane );
			if ( !eResult ) {
				m_Lanes.clear();
				return eResult;
			}
		}
		return true;
	}

	bool try_push( uint32_t iLane, const T& rValue ) noexcept
	{
		return iLane < m_Lanes.size() && push( iLane, rValue );
	}

	bool try_pop( uint32_t& iCursor, T& rOutput ) noexcept
	{
		return iCursor < m_Lanes.size() && pop( iCursor, rOutput );
	}

	bool push( uint32_t iLane, const T& rValue ) noexcept
	{
		SIR_CONTAINER_REQUIRE( iLane < m_Lanes.size(), false );
		return m_Lanes[iLane].push( rValue );
	}

	bool try_push_batch( uint32_t iLane, SIRSpan<const T> rInput, uint32_t& nTransferred ) noexcept
	{
		nTransferred = 0;
		SIR_CONTAINER_TRY_REQUIRE( iLane < m_Lanes.size(), false );
		return m_Lanes[iLane].try_push_batch( rInput, nTransferred );
	}

	bool pop( uint32_t& iCursor, T& rOutput ) noexcept
	{
		SIR_CONTAINER_REQUIRE( iCursor < m_Lanes.size(), false );
		for ( uint32_t i = 0; i < m_Lanes.size(); ++i ) {
			const uint32_t iLane = iCursor;
			advance( iCursor );
			const bool eResult = m_Lanes[iLane].pop( rOutput );
			if ( eResult ) {
				if constexpr ( Sticky ) {
					iCursor = iLane;
				}
				return eResult;
			}
		}
		return false;
	}

	bool try_pop_batch( uint32_t& iCursor, SIRSpan<T> rOutput, uint32_t& nTransferred ) noexcept
	{
		nTransferred = 0;
		if ( rOutput.empty() ) {
			return true;
		}
		SIR_CONTAINER_TRY_REQUIRE( iCursor < m_Lanes.size(), false );
		for ( uint32_t i = 0; i < m_Lanes.size(); ++i ) {
			const uint32_t iLane = iCursor;
			advance( iCursor );
			const bool eResult = m_Lanes[iLane].try_pop_batch( rOutput, nTransferred );
			if ( eResult ) {
				if constexpr ( Sticky ) {
					iCursor = iLane;
				}
				return eResult;
			}
		}
		return false;
	}

private:
	using Lane = typename std::conditional<MultiConsumer, SIRMPMCQueue<T>, SIRSPSCQueue<T>>::type;

	void advance( uint32_t& iCursor ) const noexcept
	{
		if ( ++iCursor == m_Lanes.size() ) {
			iCursor = 0;
		}
	}

	SIRConcurrentStorage<Lane> m_Lanes;
};

#endif // __SIR_SHARDEDQUEUE_H__
