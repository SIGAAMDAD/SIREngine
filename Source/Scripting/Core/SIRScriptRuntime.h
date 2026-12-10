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

#ifndef __SIR_SCRIPT_RUNTIME_H__
#define __SIR_SCRIPT_RUNTIME_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Core/SIRScriptBindingRegistry.h>
#include <Scripting/Core/SIRScriptIngress.h>
#include <Scripting/Core/SIRScriptScheduler.h>

#include <Core/Platform/Shared/SIRThread.h>

struct SIRScriptBackendSlot
{
	uint64_t nBackendId;
	SIRScriptBackendAPI api;
	bool bRegistered;
	bool bStarted;
};

struct SIRScriptProgramSlot
{
	uint64_t nProgramId;
	uint64_t nRevision;
	uint64_t nBackendToken;
	uint64_t nLeaseToken;
	uint32_t nGeneration;
	uint32_t nReferences;
	uint8_t iBackend;
	bool bActive;
};

struct SIRScriptInstanceSlot
{
	uint64_t nBackendToken;
	uint64_t nOwnerId;
	uint32_t nGeneration;
	uint32_t iProgram;
	bool bActive;
	bool bInvoking;
};

struct SIRScriptRuntimeFootprint
{
	uint64_t nRuntimeBytes;
	uint64_t nSchedulerBytes;
	uint64_t nIngressBytes;
	uint64_t nExternalPayloadBytes;
	uint64_t nPeakExternalPayloadBytes;
	uint32_t nLiveExternalPayloads;
	uint32_t nScheduledCalls;
	uint32_t nIngressCalls;
};

struct SIRScriptSubscriptionSlot
{
	SIRScriptInstanceHandle instance;
	uint64_t nEventTypeId;
	uint64_t nMethodId;
	uint32_t nGeneration;
	bool bActive;
};

// Single-owner scripting control plane. Backends own their private VM heaps,
// stacks and managed roots. The fixed arrays are allocation-free bootstrap
// capacity, not a game-wide scripting budget or a concurrency claim.
class SIRScriptRuntime
{
public:
	explicit SIRScriptRuntime( const SIRScriptBindingRegistry *pRegistry ) noexcept;

	SIRScriptResult setProgramSource( const SIRScriptProgramSourceAPI& api ) noexcept;
	SIRScriptResult clearProgramSource( void ) noexcept;
	SIRScriptResult registerBackend( uint64_t nBackendId, const SIRScriptBackendAPI& api ) noexcept;
	SIRScriptResult startBackend( uint64_t nBackendId ) noexcept;
	SIRScriptResult stopBackend( uint64_t nBackendId ) noexcept;
	SIRScriptResult unregisterBackend( uint64_t nBackendId ) noexcept;
	SIRScriptResult shutdownAll( void ) noexcept;
	SIRScriptResult loadProgram( uint64_t nBackendId, uint64_t nProgramId, uint64_t nRevision, SIRScriptProgramHandle *pHandle ) noexcept;
	SIRScriptResult unloadProgram( SIRScriptProgramHandle handle ) noexcept;
	SIRScriptResult createInstance( SIRScriptProgramHandle program, uint64_t nOwnerId, SIRScriptInstanceHandle *pHandle ) noexcept;
	SIRScriptResult destroyInstance( SIRScriptInstanceHandle handle ) noexcept;
	SIRScriptResult invoke( SIRScriptInstanceHandle handle, uint64_t nMethodId, SIRScriptReadFrame arguments, SIRScriptWriteFrame result ) noexcept;
	SIRScriptResult subscribe( SIRScriptInstanceHandle instance, uint64_t nEventTypeId, uint64_t nMethodId, SIRScriptSubscriptionHandle *pHandle ) noexcept;
	SIRScriptResult unsubscribe( SIRScriptSubscriptionHandle handle ) noexcept;
	SIRScriptResult publishEvent( uint64_t nEventTypeId, SIRScriptReadFrame payload ) noexcept;
	SIRScriptResult enqueueEvent( uint64_t nEventTypeId, SIRScriptReadFrame payload, SIRScriptPhase ePhase, SIRScriptTaskHandle *pHandle ) noexcept;
	SIRScriptResult enqueueInvoke(
		SIRScriptInstanceHandle instance,
		uint64_t nMethodId,
		uint64_t nArgumentsTypeId,
		SIRScriptReadFrame arguments,
		SIRScriptPhase ePhase,
		SIRScriptTaskHandle *pHandle
	) noexcept;
	SIRScriptResult cancelScheduled( SIRScriptTaskHandle handle ) noexcept;
	SIRScriptResult setPayloadAllocator( const SIRScriptPayloadAllocatorAPI& api ) noexcept;
	// Cross-thread: published registry and runtime must outlive every producer.
	SIRScriptResult postEvent( uint64_t nEventTypeId, SIRScriptReadFrame payload, SIRScriptPhase ePhase ) noexcept;
	SIRScriptResult pumpIngress( SIRScriptPhase ePhase, uint32_t nBudget, uint32_t *pProcessed ) noexcept;
	SIRScriptRuntimeFootprint queryMemoryFootprint( void ) const noexcept;
	SIRScriptResult pumpPhase( SIRScriptPhase ePhase, uint32_t nBudget, uint32_t *pProcessed, uint32_t *pStale ) noexcept;
	uint32_t pendingCount( SIRScriptPhase ePhase ) const noexcept;

private:
	static constexpr uint32_t MAX_BACKENDS = 8;
	static constexpr uint32_t MAX_PROGRAMS = 64;
	static constexpr uint32_t MAX_INSTANCES = 128;
	static constexpr uint32_t MAX_SUBSCRIPTIONS = 256;

	bool isOwnerThread( void ) const noexcept;
	static uint32_t nextGeneration( uint32_t nGeneration ) noexcept;
	static bool validFrame( const void *pData, uint32_t nBytes, uint32_t nAlignment ) noexcept;
	static bool validAPI( const SIRScriptBackendAPI& api ) noexcept;
	static bool validProgramView( SIRScriptProgramView view, uint64_t nProgramId, uint64_t nRevision ) noexcept;
	int32_t findBackend( uint64_t nBackendId ) const noexcept;
	int32_t resolveProgram( SIRScriptProgramHandle handle ) const noexcept;
	int32_t resolveInstance( SIRScriptInstanceHandle handle ) const noexcept;
	bool hasLivePrograms( uint32_t iBackend ) const noexcept;
	void invalidateSubscriptions( SIRScriptInstanceHandle handle ) noexcept;

	const SIRScriptBindingRegistry *m_pRegistry;
	SIRScriptProgramSourceAPI m_ProgramSource;
	const SIRThreadId m_OwnerThread;
	SIRScriptScheduler m_Scheduler;
	SIRScriptIngress m_Ingress;
	SIRScriptBackendSlot m_szBackends[MAX_BACKENDS];
	SIRScriptProgramSlot m_szPrograms[MAX_PROGRAMS];
	SIRScriptInstanceSlot m_szInstances[MAX_INSTANCES];
	SIRScriptSubscriptionSlot m_szSubscriptions[MAX_SUBSCRIPTIONS];
	bool m_bDispatching;
	bool m_bCallingBackend;
	bool m_bPumping;
	bool m_bShuttingDown;
};

#endif // __SIR_SCRIPT_RUNTIME_H__
