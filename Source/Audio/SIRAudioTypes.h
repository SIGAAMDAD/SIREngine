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

#ifndef __SIR_AUDIO_TYPES_H__
#define __SIR_AUDIO_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

enum class SIRAudioResult : uint8_t
{
	AudioOk = 0,
	AudioPending = 1,
	AudioInvalidHandle = 2,
	AudioCapacity = 3,
	AudioUnsupported = 4,
	AudioBackendError = 5,
	AudioInvalidArgument = 6,
	AudioNotInitialized = 7,
	AudioBusy = 8,
	AudioCancelled = 9
};

enum class SIRAudioPlaybackState : uint8_t
{
	AudioPlaybackFree = 0,
	AudioPlaybackQueued = 1,
	AudioPlaybackPlaying = 2,
	AudioPlaybackStopping = 3,
	AudioPlaybackFinished = 4,
	AudioPlaybackFailed = 5
};

enum class SIRAudioControlScope : uint8_t
{
	AudioControlGlobal = 0,
	AudioControlEmitter = 1,
	AudioControlPlaying = 2
};

enum class SIRAudioControlType : uint8_t
{
	AudioControlFloat = 0,
	AudioControlBoolean = 1,
	AudioControlDiscrete = 2
};

enum class SIRAudioCommandType : uint8_t
{
	AudioCommandPlay = 1,
	AudioCommandStop = 2,
	AudioCommandSetParameter = 3,
	AudioCommandSetEmitterParameter = 4,
	AudioCommandSetGlobalParameter = 5,
	AudioCommandSetAttributes = 6,
	AudioCommandShutdown = 7,
	AudioCommandReleaseEmitter = 8,
	AudioCommandReleaseListener = 9,
	AudioCommandSetListenerAttributes = 10,
	AudioCommandSetBusVolume = 11,
	AudioCommandSetBusMute = 12,
	AudioCommandSetVcaVolume = 13,
	AudioCommandStartSnapshot = 14,
	AudioCommandStopSnapshot = 15,
	AudioCommandSetPlayingVolume = 16,
	AudioCommandSetPlayingPitch = 17,
	AudioCommandSetPlayingPaused = 18,
	AudioCommandSeekPlayingTimeline = 19
};

enum class SIRAudioCompletionType : uint8_t
{
	AudioCompletionStarted = 1,
	AudioCompletionFinished = 2,
	AudioCompletionStopped = 3,
	AudioCompletionFailed = 4
};

enum class SIRAudioStopMode : uint8_t
{
	AudioStopAllowFade = 0,
	AudioStopImmediate = 1
};

struct SIRAudioPlayingHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
	uint64_t nEpoch;
};

struct SIRAudioEmitterHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
	uint64_t nEpoch;
};

struct SIRAudioListenerHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
	uint64_t nEpoch;
};

struct SIRAudioAttributes
{
	float fPosition[3];
	float fVelocity[3];
	float fForward[3];
	float fUp[3];
};

struct SIRAudioCommand
{
	uint64_t nSequence;
	uint64_t nEventId;
	uint64_t nControlId;
	SIRAudioPlayingHandle hPlaying;
	SIRAudioEmitterHandle hEmitter;
	float fValue;
	SIRAudioCommandType eType;
	SIRAudioStopMode eStopMode;
	uint8_t nReserved[2];
};

struct SIRAudioCompletion
{
	SIRAudioPlayingHandle hPlaying;
	uint64_t nSequence;
	SIRAudioResult eResult;
	SIRAudioCompletionType eType;
	uint8_t nReserved[6];
};

// Invoked on the audio update owner after an accepted completion mutates
// the logical playing state. The callback borrows the completion only
// through its invocation; it must not synchronously destroy SIRAudioSystem.
struct SIRAudioLifecycleCallback
{
	void *pUserData;
	void ( *pfnNotify )( void *pUserData, const SIRAudioCompletion *pCompletion ) noexcept;
};

struct SIRAudioBackendConfig
{
	uint32_t nMaxVoices;
	uint32_t nCompletionCapacity;
};

struct SIRAudioSystemConfig
{
	uint32_t nMaxPlaying;
	uint32_t nMaxEmitters;
	uint32_t nCommandCapacity;
	uint32_t nCriticalCapacity;
	uint32_t nCompletionCapacity;
	uint32_t nMaxListeners;
};

struct SIRAudioControlBinding
{
	uint64_t nControlId;
	uint64_t nProviderControlId;
	float fDefault;
	float fMinimum;
	float fMaximum;
	SIRAudioControlScope eScope;
	SIRAudioControlType eType;
	uint8_t bSupported;
	uint8_t nReserved;
};

// Wave A wire-message layout: fixed, pointer-free, and stable across the
// supported Windows/Linux 64-bit ABI. Any change requires a version bump.
static_assert( sizeof( SIRAudioPlayingHandle ) == 16, "Audio handle ABI changed" );
static_assert( sizeof( SIRAudioCommand ) == 64, "Audio command ABI changed" );
static_assert( sizeof( SIRAudioCompletion ) == 32, "Audio completion ABI changed" );

#endif // __SIR_AUDIO_TYPES_H__
