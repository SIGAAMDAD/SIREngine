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

#ifndef __SIR_STREAMING_PROVIDER_BRIDGE_H__
#define __SIR_STREAMING_PROVIDER_BRIDGE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Streaming/SIRStreamingCoordinator.h>

// Begin callbacks only enqueue work with the canonical GRDG/Jobs/provider owner.
// Returning true means accepted, not completed. Callbacks must not re-enter
// this bridge or the coordinator. All methods and acknowledgements run on the
// streaming owner thread; workers must marshal completion to that thread.
struct SIRStreamingProviderCallbacks
{
	void *pContext;
	bool ( *pBeginPrepare )( void *pContext, SIRStreamingTicket ticket, const SIRStreamingDemand *pDemand ) noexcept;
	bool ( *pCancelPrepare )( void *pContext, SIRStreamingTicket ticket ) noexcept;
	bool ( *pBeginActivate )( void *pContext, SIRStreamingTicket ticket ) noexcept;
	bool ( *pBeginRetire )( void *pContext, SIRStreamingTicket ticket ) noexcept;
};

struct SIRStreamingBridgeStats
{
	uint32_t nVisited;
	uint32_t nPrepareDispatched;
	uint32_t nCancellationDispatched;
	uint32_t nActivationDispatched;
	uint32_t nRetirementDispatched;
	uint32_t nDeferred;
};
struct SIRStreamingBridgeSlot;

// Ticket lifecycle dispatch to a single canonical
// resource/provider owner. Never stores payload pointers or native GPU handles.
// The supplied STREAMING-domain storage must remain alive through shutdown.
class SIRStreamingProviderBridge
{
private:
	SIRStreamingCoordinator *m_pCoordinator;
	SIRStreamingBridgeSlot *m_pSlots;
	SIRStreamingProviderCallbacks m_Callbacks;
	uint32_t m_nCapacity;
	uint32_t m_iNextSlot;
	bool m_bInitialized;

	bool hasValidEntry( SIRStreamingTicket ticket ) const noexcept;
	SIRStreamingResult beginRetirement( SIRStreamingTicket ticket, SIRStreamingBridgeSlot& slot, SIRStreamingBridgeStats& stats ) noexcept;
	void processSlot( SIRStreamingTicket ticket, const SIRStreamingSnapshot& snapshot, SIRStreamingBridgeStats& stats ) noexcept;

public:
	SIRStreamingProviderBridge( void ) noexcept;
	SIRStreamingProviderBridge( const SIRStreamingProviderBridge& ) = delete;
	SIRStreamingProviderBridge& operator=( const SIRStreamingProviderBridge& ) = delete;

	static uint64_t requiredBytes( uint32_t nCapacity ) noexcept;
	SIRStreamingResult initialize(
		SIRStreamingCoordinator *pCoordinator,
		void *pStorage,
		uint64_t nStorageBytes,
		const SIRStreamingProviderCallbacks& callbacks
	) noexcept;
	SIRStreamingResult shutdown( void ) noexcept;

	// Each pump visits at most nMaximumSlots, including vacant slots. Priority
	// ordering remains owned by the producer/Core Jobs scheduling path.
	SIRStreamingResult pump( uint32_t nMaximumSlots, SIRStreamingBridgeStats *pStats ) noexcept;

	// Call only after the canonical provider has finished the corresponding
	// operation. Success requires validated GRDG publication/provider readiness.
	SIRStreamingResult acknowledgePrepared( SIRStreamingTicket ticket, bool bSucceeded ) noexcept;
	SIRStreamingResult acknowledgeActivated( SIRStreamingTicket ticket, bool bSucceeded ) noexcept;
	// Ack only after GPU/physics/audio fences, reader leases and jobs are safe.
	SIRStreamingResult acknowledgeRetired( SIRStreamingTicket ticket ) noexcept;
};

#endif // __SIR_STREAMING_PROVIDER_BRIDGE_H__
