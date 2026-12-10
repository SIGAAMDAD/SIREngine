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

#ifndef __SIR_SCRIPT_SCHEDULER_H__
#define __SIR_SCRIPT_SCHEDULER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Public/SIRScriptTypes.h>

enum class SIRScriptPhase : uint8_t
{
	ScriptPhaseEarly = 0,
	ScriptPhaseLate = 1,
	ScriptPhaseCount = 2
};

enum class SIRScriptScheduledKind : uint8_t
{
	ScriptScheduledEvent = 0,
	ScriptScheduledInvoke = 1
};

struct SIRScriptTaskHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
};

// The allocator must be backed by an engine-owned, individually reclaimable
// memory domain. An allocation token is opaque, nonzero, and paired
// with the pointer returned by the provider. Callbacks run on the owner thread.
struct SIRScriptPayloadAllocation
{
	void *pData;
	uint64_t nToken;
};

struct SIRScriptPayloadAllocatorAPI
{
	uint32_t nABIRevision;
	void *pUser;
	uint32_t nMaximumBytes;
	uint32_t nMaximumAlignment;
	SIRScriptResult ( *pAllocate )( void *, uint32_t, uint32_t, SIRScriptPayloadAllocation * ) noexcept;
	void ( *pRelease )( void *, SIRScriptPayloadAllocation ) noexcept;
};

// Small calls remain inline. Overflow bytes belong to one live allocator
// lease until cancel, complete dispatch, or shutdown. Copying the envelope
// does NOT copy ownership; only the scheduler transfers the lease.
struct SIRScriptScheduledCall
{
	SIRScriptInstanceHandle instance;
	uint64_t nDispatchId;
	uint32_t nBytes;
	uint32_t nAlignment;
	SIRScriptScheduledKind eKind;
	SIRScriptPayloadAllocation allocation;
	alignas( 64 ) unsigned char szPayload[256];
};

struct SIRScriptScheduledSlot
{
	SIRScriptScheduledCall call;
	uint32_t nNext;
	uint32_t nGeneration;
	uint64_t nSequence;
	bool bActive;
};

// Single-owner bounded Fifo. Cancellation immediately releases capacity;
// pumping removes a task before calling a backend, so tasks enqueued by
// callbacks cannot execute until a subsequent pump of that phase.
class SIRScriptScheduler
{
public:
	SIRScriptScheduler( void ) noexcept;
	~SIRScriptScheduler( void ) noexcept;

	SIRScriptResult setPayloadAllocator( const SIRScriptPayloadAllocatorAPI& api ) noexcept;
	SIRScriptResult enqueue( SIRScriptPhase ePhase, const SIRScriptScheduledCall& call, const void *pPayload, SIRScriptTaskHandle *pHandle ) noexcept;
	void releasePayload( SIRScriptScheduledCall *pCall ) noexcept;
	uint64_t allocatedPayloadBytes( void ) const noexcept;
	uint64_t peakPayloadBytes( void ) const noexcept;
	uint32_t livePayloadCount( void ) const noexcept;
	SIRScriptResult cancel( SIRScriptTaskHandle handle ) noexcept;
	bool dequeue( SIRScriptPhase ePhase, uint64_t nLastSequence, SIRScriptScheduledCall *pCall ) noexcept;
	uint64_t lastSequence( void ) const noexcept;
	void clear( void ) noexcept;
	uint32_t pendingCount( SIRScriptPhase ePhase ) const noexcept;

private:
	static constexpr uint32_t MAX_TASKS = 64;
	static uint32_t nextGeneration( uint32_t nGeneration ) noexcept;
	void release( uint32_t nSlot ) noexcept;

	SIRScriptPayloadAllocatorAPI m_Allocator;
	uint64_t m_nAllocatedPayloadBytes;
	uint64_t m_nPeakPayloadBytes;
	uint32_t m_nLivePayloads;
	SIRScriptScheduledSlot m_szSlots[MAX_TASKS + 1];
	uint32_t m_szHeads[static_cast<size_t>( SIRScriptPhase::ScriptPhaseCount )];
	uint32_t m_szTails[static_cast<size_t>( SIRScriptPhase::ScriptPhaseCount )];
	uint32_t m_szCounts[static_cast<size_t>( SIRScriptPhase::ScriptPhaseCount )];
	uint32_t m_nFreeHead;
	uint64_t m_nSequence;
};

#endif // __SIR_SCRIPT_SCHEDULER_H__
