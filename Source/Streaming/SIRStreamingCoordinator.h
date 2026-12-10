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

#ifndef __SIR_STREAMING_COORDINATOR_H__
#define __SIR_STREAMING_COORDINATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Streaming/SIRStreamingTypes.h>

struct SIRStreamingSlot;

// Single owner thread. Work producers must hand demand to that owner through
// Core Jobs' bounded queues once the GRDG/IO integration is available.
// Owns intent and stage accounting only: never owns cooked bytes or GPU/physics
// resources, and never treats a provider callback as completed publication.
class SIRStreamingCoordinator
{
private:
	SIRStreamingSlot *m_pSlots;
	uint32_t m_nCapacity;
	uint32_t m_nOccupied;
	bool m_bInitialized;
	bool m_bStopped;

	bool isValid( SIRStreamingTicket ticket ) const noexcept;
	void releaseSlot( uint32_t iSlot ) noexcept;

public:
	SIRStreamingCoordinator( void ) noexcept;
	SIRStreamingCoordinator( const SIRStreamingCoordinator& ) = delete;
	SIRStreamingCoordinator& operator=( const SIRStreamingCoordinator& ) = delete;

	// Caller supplies aligned, lifetime-stable storage from SIRMemory's STREAMING
	// domain in the native runtime. No heap allocation, copy or implicit fallback.
	static uint64_t requiredBytes( uint32_t nCapacity ) noexcept;
	SIRStreamingResult initialize( void *pStorage, uint64_t nStorageBytes, uint32_t nCapacity ) noexcept;
	// Stops only after every provider has acknowledged retirement.
	SIRStreamingResult shutdown( void ) noexcept;

	// Each consumer submits its own demand. The future GRDG coordinator merges
	// identical physical resource requests without creating duplicate payloads.
	SIRStreamingResult submit( const SIRStreamingDemand& demand, SIRStreamingTicket *pTicket ) noexcept;
	// Refresh an existing ticket without restarting its provider work. Cannot
	// revive cancellation or demote already-active provider resources.
	SIRStreamingResult updateDemand( SIRStreamingTicket ticket, const SIRStreamingDemand& demand ) noexcept;
	SIRStreamingResult query( SIRStreamingTicket ticket, SIRStreamingSnapshot *pSnapshot ) const noexcept;
	// Owner-thread enumeration for bounded dispatch. Empty slots return NOT_READY.
	SIRStreamingResult querySlot( uint32_t iSlot, SIRStreamingTicket *pTicket, SIRStreamingSnapshot *pSnapshot ) const noexcept;
	SIRStreamingResult advance( SIRStreamingTicket ticket, SIRStreamingStage eNextStage ) noexcept;
	SIRStreamingResult cancel( SIRStreamingTicket ticket ) noexcept;
	SIRStreamingStats getStats( void ) const noexcept;
};

#endif // __SIR_STREAMING_COORDINATOR_H__
