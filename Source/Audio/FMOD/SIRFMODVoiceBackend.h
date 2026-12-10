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

#ifndef __SIR_FMOD_VOICE_BACKEND_H__
#define __SIR_FMOD_VOICE_BACKEND_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Audio/FMOD/SIRFMODContext.h>
#include <Core/Platform/Shared/SIRPlatformContext.h>
#include <Audio/SIRAudioBackend.h>
#include <Core/Containers/SIRContainerResult.h>

class SIRFMODMixerBackend;
class SIRFMODSnapshotBackend;

// FMOD SDK objects are provider-private. The native operations are injected so
// that the exact same lifetime controller is testable without licensed binaries.
// All operations are single-owner-thread; no native callback touches these slots.
struct SIRFMODVoiceNativeOps
{
	uint32_t nAbiVersion;
	void *pUserData;
	int32_t ( *resolveEvent )( void *pUserData, void *pStudio, const char *szPath, void **ppDescription ) noexcept;
	int32_t ( *createInstance )( void *pUserData, void *pDescription, void **ppInstance ) noexcept;
	int32_t ( *startInstance )( void *pUserData, void *pInstance ) noexcept;
	int32_t ( *stopInstance )( void *pUserData, void *pInstance, SIRAudioStopMode eMode ) noexcept;
	int32_t ( *isStopped )( void *pUserData, void *pInstance, uint8_t *pbStopped ) noexcept;
	int32_t ( *releaseInstance )( void *pUserData, void *pInstance ) noexcept;
	int32_t ( *setInstanceParameter )( void *pUserData, void *pInstance, uint64_t nNativeId, float fValue ) noexcept;
	int32_t ( *setGlobalParameter )( void *pUserData, void *pStudio, uint64_t nNativeId, float fValue ) noexcept;
	int32_t ( *setInstanceSpatial )( void *pUserData, void *pInstance, const SIRAudioAttributes *pAttributes ) noexcept;
	int32_t ( *setListenerSpatial )( void *pUserData, void *pStudio, uint32_t iListener, const SIRAudioAttributes *pAttributes ) noexcept;
	int32_t ( *setListenerCount )( void *pUserData, void *pStudio, uint32_t nListeners ) noexcept;
	int32_t ( *setListenerWeight )( void *pUserData, void *pStudio, uint32_t iListener, float fWeight ) noexcept;
	int32_t ( *setInstanceVolume )( void *pUserData, void *pInstance, float fVolume ) noexcept;
	int32_t ( *setInstancePitch )( void *pUserData, void *pInstance, float fPitch ) noexcept;
	int32_t ( *setInstancePaused )( void *pUserData, void *pInstance, uint8_t bPaused ) noexcept;
	int32_t ( *setInstanceTimeline )( void *pUserData, void *pInstance, int32_t nMilliseconds ) noexcept;
	int32_t ( *getInstanceTimeline )( void *pUserData, void *pInstance, int32_t *pnMilliseconds ) noexcept;
};

struct SIRFMODRegisteredEvent
{
	uint64_t nEventId;
	void *pDescription;
};

struct SIRFMODParameterBinding
{
	uint64_t nControlId;
	uint64_t nNativeId;
	SIRAudioControlScope eScope;
	uint8_t nReserved[7];
};

struct SIRFMODEmitterSpatial
{
	SIRAudioEmitterHandle hEmitter;
	SIRAudioAttributes attributes;
	uint8_t bHasAttributes;
	uint8_t nReserved[7];
};

struct SIRFMODEmitterParameter
{
	SIRAudioEmitterHandle hEmitter;
	uint64_t nControlId;
	float fValue;
	uint8_t bDirty;
	uint8_t nReserved[3];
};

struct SIRFMODVoiceSlot
{
	SIRAudioPlayingHandle hPlaying;
	SIRAudioEmitterHandle hEmitter;
	void *pInstance;
	uint64_t nEventId;
	uint64_t nStartSequence;
	uint64_t nStopSequence;
	uint8_t bStopRequested;
	uint8_t bStartFailed;
	uint8_t bSpatialDirty;
	uint8_t nReserved[5];
};

class SIRFMODVoiceBackend
{
private:
	SIRFMODContext *m_pContext = nullptr;
	const SIRContainerAllocator *m_pAllocator = nullptr;
	SIRFMODVoiceNativeOps m_Ops{};
	SIRFMODMixerBackend *m_pMixerBackend = nullptr;
	SIRFMODSnapshotBackend *m_pSnapshotBackend = nullptr;
	SIRFMODRegisteredEvent *m_pEvents = nullptr;
	SIRFMODParameterBinding *m_pParameters = nullptr;
	SIRFMODEmitterSpatial *m_pEmitters = nullptr;
	SIRFMODEmitterParameter *m_pEmitterParameters = nullptr;
	SIRFMODVoiceSlot *m_pVoices = nullptr;
	SIRAudioCompletion *m_pCompletions = nullptr;
	uint64_t m_nContextEpoch = 0;
	uint32_t m_nEventCapacity = 0;
	uint32_t m_nEventCount = 0;
	uint32_t m_nParameterCapacity = 0;
	uint32_t m_nParameterCount = 0;
	uint32_t m_nEmitterCapacity = 0;
	uint32_t m_nEmitterParameterCapacity = 0;
	uint32_t m_nEmitterParameterCount = 0;
	uint32_t m_nListenerCapacity = 0;
	uint32_t m_nVoiceCapacity = 0;
	uint32_t m_nCompletionCapacity = 0;
	uint32_t m_iCompletionRead = 0;
	uint32_t m_iCompletionWrite = 0;
	uint32_t m_nCompletions = 0;
	uint32_t m_nReservedCompletions = 0;
	int32_t m_nLastNativeResult = 0;
	SIRPlatformContextData m_Platform{};
	bool m_bInitialized = false;

	static SIRAudioResult initializeCallback( void *pContext, const SIRAudioBackendConfig *pConfig ) noexcept;
	static void shutdownCallback( void *pContext ) noexcept;
	static SIRAudioResult submitCallback( void *pContext, const SIRAudioCommand *pCommands, uint32_t nCount ) noexcept;
	static uint32_t drainCallback( void *pContext, SIRAudioCompletion *pOutput, uint32_t nCapacity ) noexcept;
	static void updateCallback( void *pContext ) noexcept;
	static uint64_t capabilitiesCallback( const void *pContext ) noexcept;
	static SIRAudioResult submitSpatialCallback( void *pContext, const SIRAudioCommand *pCommand, const SIRAudioAttributes *pAttributes ) noexcept;

	bool findEvent( uint64_t nEventId, uint32_t& iEvent ) const noexcept;
	bool findParameter( uint64_t nControlId, uint32_t& iParameter ) const noexcept;
	bool writeCompletion( const SIRAudioCompletion& completion ) noexcept;
	void pollVoices( void ) noexcept;
	void retrySpatial( void ) noexcept;
	void retryEmitterParameters( void ) noexcept;
	void clearEmitterParameters( SIRAudioEmitterHandle hEmitter ) noexcept;
	SIRAudioResult updateEmitterParameter( const SIRAudioCommand& command ) noexcept;
	SIRAudioResult applyEmitterParametersToNewInstance( void *pInstance, SIRAudioEmitterHandle hEmitter ) noexcept;
	void releaseStorage( void ) noexcept;
	SIRAudioResult submitOne( const SIRAudioCommand& command ) noexcept;

public:
	SIRFMODVoiceBackend( void ) noexcept = default;
	~SIRFMODVoiceBackend( void ) noexcept;
	SIRFMODVoiceBackend( const SIRFMODVoiceBackend& ) = delete;
	SIRFMODVoiceBackend& operator=( const SIRFMODVoiceBackend& ) = delete;

	SIRAudioResult configure(
		SIRFMODContext *pContext,
		const SIRContainerAllocator *pAllocator,
		const SIRFMODVoiceNativeOps& ops,
		uint32_t nMaxRegisteredEvents,
		uint32_t nMaxRegisteredParameters = 0,
		uint32_t nMaxEmitters = 0,
		uint32_t nMaxListeners = 0,
		uint32_t nMaxEmitterParameters = 0
	) noexcept;
	// Borrowed controllers must remain alive through SIRAudioSystem::shutdown().
	// Bind them after their initialize() and before this voice backend initializes.
	SIRAudioResult bindControllers( SIRFMODMixerBackend *pMixer, SIRFMODSnapshotBackend *pSnapshots ) noexcept;
	SIRAudioResult registerEvent( uint64_t nEventId, const char *szPath ) noexcept;
	SIRAudioResult unregisterEvent( uint64_t nEventId ) noexcept;
	SIRAudioResult registerParameter( uint64_t nControlId, uint64_t nNativeId, SIRAudioControlScope eScope ) noexcept;
	SIRAudioResult unregisterParameter( uint64_t nControlId ) noexcept;
	bool isInitialized( void ) const noexcept;
	bool isEventInUse( uint64_t nEventId ) const noexcept;
	uint32_t getActiveVoiceCount( void ) const noexcept;
	int32_t getLastNativeResult( void ) const noexcept;
	SIRAudioResult getPlayingTimeline( SIRAudioPlayingHandle hPlaying, uint32_t& nMilliseconds ) noexcept;
	const SIRPlatformContextData& platformContext( void ) const noexcept;
	static SIRAudioBackendOps getBackendOps( void ) noexcept;
};

// Implemented by the FMOD SDK-gated provider translation unit only.
SIRFMODVoiceNativeOps sirGetFMODVoiceNativeOps( void ) noexcept;

#endif // __SIR_FMOD_VOICE_BACKEND_H__
