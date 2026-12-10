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

#ifndef __SIR_SCRIPT_INGRESS_H__
#define __SIR_SCRIPT_INGRESS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Core/SIRScriptScheduler.h>
#include <atomic>

// Payload ownership transfers by value; no producer-owned pointer survives
// submission. Event type validation is the caller's responsibility.
struct SIRScriptIngressPacket
{
	uint64_t nEventTypeId;
	uint32_t nBytes;
	uint32_t nAlignment;
	alignas( 64 ) unsigned char szPayload[256];
};

struct SIRScriptIngressSlot
{
	std::atomic<uint64_t> nSequence;
	SIRScriptIngressPacket packet;
};

// Bounded, sequence-tagged MPSC ring per script phase. One owner consumer;
// multiple producers. No allocations, locks, or backend calls on producers.
// The owner must close the ingress before destroying the runtime and join
// producer threads before destroying the enclosing SIRScriptRuntime object.
class SIRScriptIngress
{
public:
	SIRScriptIngress( void ) noexcept;
	SIRScriptIngress( const SIRScriptIngress& ) = delete;
	SIRScriptIngress& operator=( const SIRScriptIngress& ) = delete;

	SIRScriptResult tryPost( SIRScriptPhase ePhase, const SIRScriptIngressPacket& packet ) noexcept;
	bool tryPop( SIRScriptPhase ePhase, uint64_t nEndTicket, SIRScriptIngressPacket *pPacket ) noexcept;
	uint64_t snapshotTail( SIRScriptPhase ePhase ) const noexcept;
	uint32_t pendingCount( SIRScriptPhase ePhase ) const noexcept;
	void close( void ) noexcept;
	void clear( void ) noexcept;

private:
	static constexpr uint32_t CAPACITY = 64;

	struct SIRScriptIngressQueue
	{
		alignas( 64 ) uint64_t nHead;
		alignas( 64 ) std::atomic<uint64_t> nTail;
		std::atomic<uint32_t> nCount;
		SIRScriptIngressSlot szSlots[CAPACITY];
	};

	SIRScriptIngressQueue m_szQueues[static_cast<size_t>( SIRScriptPhase::ScriptPhaseCount )];
	std::atomic<uint32_t> m_nActiveProducers;
	std::atomic<bool> m_bClosed;
};

#endif // __SIR_SCRIPT_INGRESS_H__
