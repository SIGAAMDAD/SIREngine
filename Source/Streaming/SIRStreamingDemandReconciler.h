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

#ifndef __SIR_STREAMING_DEMAND_RECONCILER_H__
#define __SIR_STREAMING_DEMAND_RECONCILER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Streaming/SIRStreamingCoordinator.h>

struct SIRStreamingReconcileStats
{
	uint32_t nTracked;
	uint32_t nSubmitted;
	uint32_t nUpdated;
	uint32_t nCancelled;
	uint32_t nDeferred;
	uint32_t nRetirePending;
	uint32_t nRequestEpoch;
};
struct SIRStreamingReconcileEntry;

// Single-thread owner of one consumer's desired demands and coordinator tickets.
// Uses SIRMemory STREAMING-domain caller storage. This is a control plane, not
// a resource cache: providers/GRDG own the lifetime of physical resources.
class SIRStreamingDemandReconciler
{
private:
	SIRStreamingCoordinator *m_pCoordinator;
	SIRStreamingReconcileEntry *m_pEntries;
	uint64_t m_nConsumerId;
	uint32_t m_nConsumerGeneration;
	uint32_t m_nCapacity;
	uint32_t m_nLastEpoch;
	bool m_bInitialized;

	uint32_t findEntry( const SIRStreamingUnitKey& key ) const noexcept;
	void clearEntry( uint32_t iEntry ) noexcept;
	void pruneReleased( void ) noexcept;
	SIRStreamingResult validateSet( const SIRStreamingDemand *pDemands, uint32_t nDemandCount, uint32_t nRequestEpoch ) const noexcept;
	void retireMissing( const SIRStreamingDemand *pDemands, uint32_t nDemandCount, SIRStreamingReconcileStats& stats ) noexcept;
	void refreshCurrent( const SIRStreamingDemand *pDemands, uint32_t nDemandCount, SIRStreamingReconcileStats& stats ) noexcept;
	void submitMissing( const SIRStreamingDemand *pDemands, uint32_t nDemandCount, SIRStreamingReconcileStats& stats ) noexcept;

public:
	SIRStreamingDemandReconciler( void ) noexcept;
	SIRStreamingDemandReconciler( const SIRStreamingDemandReconciler& ) = delete;
	SIRStreamingDemandReconciler& operator=( const SIRStreamingDemandReconciler& ) = delete;

	static uint64_t requiredBytes( uint32_t nCapacity ) noexcept;
	SIRStreamingResult initialize(
		SIRStreamingCoordinator *pCoordinator,
		void *pStorage,
		uint64_t nStorageBytes,
		uint32_t nCapacity,
		uint64_t nConsumerId,
		uint32_t nConsumerGeneration
	) noexcept;
	// Refuse destruction of live, possibly provider-pinned tickets.
	SIRStreamingResult shutdown( void ) noexcept;

	// An epoch contains the entire desired set for this consumer. Duplicate keys,
	// invalid demand, capacity errors and stale epochs are rejected before edits.
	// A provider-pinned cancellation is deferred until the owner retires it.
	// Every nonfatal deferred operation is counted; subsequent epochs retry it.
	SIRStreamingResult reconcile(
		const SIRStreamingDemand *pDemands,
		uint32_t nDemandCount,
		uint32_t nRequestEpoch,
		SIRStreamingReconcileStats *pStats
	) noexcept;

	// GRDG resource owners use this to obtain a ticket and query the actual
	// coordinator stage. No provider completion is inferred by this class.
	SIRStreamingResult findTicket( const SIRStreamingUnitKey& key, SIRStreamingTicket *pTicket ) const noexcept;
	uint32_t getTrackedCount( void ) const noexcept;
};

#endif // __SIR_STREAMING_DEMAND_RECONCILER_H__
