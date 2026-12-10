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

#ifndef __SIR_FMOD_AUDIO_THREAD_H__
#define __SIR_FMOD_AUDIO_THREAD_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <atomic>

#include <Audio/FMOD/SIRFMODRuntime.h>
#include <Audio/SIRAudioQueue.h>
#include <Core/Platform/Shared/SIRThread.h>
#include <condition_variable>
#include <mutex>

enum class SIRFMODThreadOperation : uint8_t
{
	FmodThreadLoadPackage = 1,
	FmodThreadReleasePackage = 2,
	FmodThreadCollectUnused = 3,
	FmodThreadRecoverOutput = 4,
	FmodThreadPlayEvent = 5,
	FmodThreadStopEvent = 6,
	FmodThreadSetParameter = 7,
	FmodThreadSetVolume = 8,
	FmodThreadSetPitch = 9,
	FmodThreadSetPaused = 10,
	FmodThreadSeekTimeline = 11,
	FmodThreadSetGlobalParameter = 12,
	FmodThreadSetBusVolume = 13,
	FmodThreadSetBusMute = 14,
	FmodThreadSetVcaVolume = 15,
	FmodThreadStartSnapshot = 16,
	FmodThreadStopSnapshot = 17,
	FmodThreadQueryPlayback = 18,
	FmodThreadQuerySample = 19
};

struct SIRFMODThreadRequest
{
	SIRFMODThreadOperation eOperation;
	SIRAudioStopMode eStopMode;
	uint8_t bFlag;
	uint8_t nReserved[5];
	uint64_t nId;
	uint64_t nArgumentId;
	SIRAudioPlayingHandle hPlaying;
	SIRAudioEmitterHandle hEmitter;
	float fValue;
	uint32_t nTimeMilliseconds;
	int32_t iDriver;
};

struct SIRFMODThreadResult
{
	uint64_t nTicket;
	SIRAudioPlayingHandle hPlaying;
	SIRAudioResult eResult;
	SIRAudioPlaybackState ePlaybackState;
	SIRFMODSampleState eSampleState;
	uint8_t nReserved;
	uint32_t nValue;
};

struct SIRFMODAudioThreadConfig
{
	SIRFMODRuntimeConfig runtime;
	SIRFMODRuntimeNativeOps nativeOps;
	uint32_t nRequestCapacity;
	uint32_t nIdleSleepMilliseconds;
};

struct SIRFMODThreadSlot
{
	std::atomic<uint32_t> nState;
	std::atomic<uint64_t> nCancelTicket;
	std::atomic<uint64_t> nTicket;
	std::atomic<uint8_t> nOperation;
	uint32_t nGeneration;
	SIRFMODThreadRequest request;
	SIRFMODThreadResult result;
};

// A single OS thread owns every FMOD Studio/Core call, runtime mutation,
// package transaction and logical audio update. Producers never receive
// native FMOD handles. A ticket is retained until its result is polled.
class SIRFMODAudioThread
{
private:
	SIRFMODRuntime m_Runtime;
	SIRThread m_Thread;
	SIRAudioQueue<uint64_t> m_Requests;
	SIRAudioQueue<uint64_t> m_Critical;
	SIRAudioQueue<SIRAudioCompletion> m_Lifecycle;
	SIRFMODThreadSlot *m_pSlots = nullptr;
	const SIRContainerAllocator *m_pAllocator = nullptr;
	SIRFMODAudioThreadConfig m_Config{};
	std::atomic<uint32_t> m_nState;
	std::atomic<uint32_t> m_nActiveClients;
	std::atomic<uint32_t> m_nNextSlot;
	std::atomic<uint32_t> m_nWakes;
	std::atomic<uint32_t> m_nDroppedLifecycle;
	std::atomic<uint32_t> m_nAutoRecoveries;
	std::atomic<uint32_t> m_nAutoRecoveryFailures;
	std::atomic<uint32_t> m_nWorkerResult;
	std::atomic<uint8_t> m_bAccepting;
	std::atomic<uint8_t> m_bStop;
	uint32_t m_nCapacity = 0;
	std::mutex m_WaitMutex;
	std::condition_variable m_WaitCondition;

	bool enterClient( void ) noexcept;
	void leaveClient( void ) noexcept;
	void releaseStorage( void ) noexcept;
	void complete( uint64_t nTicket, const SIRFMODThreadResult& result ) noexcept;
	SIRAudioResult execute( const SIRFMODThreadRequest& request, SIRFMODThreadResult& result ) noexcept;
	void threadMain( void ) noexcept;
	static void threadCallback( void *pContext );
	static void lifecycleCallback( void *pContext, const SIRAudioCompletion *pCompletion ) noexcept;

public:
	SIRFMODAudioThread( void ) noexcept = default;
	~SIRFMODAudioThread( void ) noexcept;
	SIRFMODAudioThread( const SIRFMODAudioThread& ) = delete;
	SIRFMODAudioThread& operator=( const SIRFMODAudioThread& ) = delete;

	SIRAudioResult start( const SIRFMODAudioThreadConfig& config ) noexcept;
	SIRAudioResult shutdown( void ) noexcept;
	SIRAudioResult submit( const SIRFMODThreadRequest& request, uint64_t& nTicket ) noexcept;
	SIRAudioResult cancel( uint64_t nTicket ) noexcept;
	SIRAudioResult poll( uint64_t nTicket, SIRFMODThreadResult& result ) noexcept;
	bool pollLifecycle( SIRAudioCompletion& completion ) noexcept;
	bool isReady( void ) const noexcept;
	uint32_t getDroppedLifecycleCount( void ) const noexcept;
	uint32_t getAutoRecoveryCount( void ) const noexcept;
	uint32_t getAutoRecoveryFailureCount( void ) const noexcept;
	// Thread-safe memory snapshots; no FMOD calls or native pointers escape.
	SIRFMODMemoryBudgetStats getEngineMemoryStats( void ) noexcept;
	SIRFMODMemoryBudgetStats getNativeMemoryStats( void ) noexcept;
};

#endif // __SIR_FMOD_AUDIO_THREAD_H__
