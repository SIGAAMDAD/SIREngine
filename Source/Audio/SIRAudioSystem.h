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

#ifndef __SIR_AUDIO_SYSTEM_H__
#define __SIR_AUDIO_SYSTEM_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/SIRPlatformContext.h>
#include <Audio/SIRAudioBackend.h>
#include <Audio/SIRAudioQueue.h>

// All handle mutations, update(), and shutdown() are owner-thread operations.
// Parameter submissions may be made by concurrent producers after init.
// Stop requests are lossless on success and have a reserved critical queue.
struct SIRAudioPlayingSlot
{
	uint64_t nStartSequence;
	uint64_t nStopSequence;
	uint32_t nGeneration;
	SIRAudioPlaybackState eState;
	SIRAudioPlaybackState eStateBeforeStop;
	uint8_t nReserved[2];
	SIRAudioEmitterHandle hEmitter;
};
enum class SIRAudioSpatialState : uint8_t
{
	AudioSpatialFree = 0,
	AudioSpatialActive = 1,
	AudioSpatialReleasing = 2
};

struct SIRAudioSpatialSlot
{
	uint32_t nGeneration;
	uint32_t nActiveVoices;
	SIRAudioSpatialState eState;
	uint8_t nReserved[3];
};

struct SIRAudioPacket
{
	SIRAudioCommand command;
	SIRAudioAttributes attributes;
};
class SIRAudioResourceStore;

class SIRAudioSystem
{
private:
	SIRAudioPlayingSlot *m_pPlaying = nullptr;
	SIRAudioSpatialSlot *m_pEmitters = nullptr;
	SIRAudioSpatialSlot *m_pListeners = nullptr;
	const SIRContainerAllocator *m_pAllocator = nullptr;
	SIRAudioBackendOps m_Backend{};
	void *m_pBackendContext = nullptr;
	const SIRAudioResourceStore *m_pResources = nullptr;
	SIRAudioLifecycleCallback m_LifecycleCallback{};
	uint64_t m_nResourceEpoch = 0;
	SIRAudioQueue<SIRAudioPacket> m_Commands;
	SIRAudioQueue<SIRAudioCommand> m_CriticalCommands;
	std::atomic<uint64_t> m_nNextSequence = std::atomic<uint64_t>( 1 );
	uint64_t m_nEpoch = 0;
	uint32_t m_nPlayingCapacity = 0;
	uint32_t m_nEmitterCapacity = 0;
	uint32_t m_nListenerCapacity = 0;
	uint32_t m_nNextSlot = 0;
	uint32_t m_nNextEmitterSlot = 0;
	uint32_t m_nNextListenerSlot = 0;
	SIRPlatformContextData m_Platform{};
	bool m_bInitialized = false;

	bool isValid( SIRAudioPlayingHandle hPlaying ) const noexcept;
	bool isValidEmitter( SIRAudioEmitterHandle hEmitter ) const noexcept;
	bool isValidListener( SIRAudioListenerHandle hListener ) const noexcept;
	void markTerminal( SIRAudioPlayingSlot& slot, SIRAudioPlaybackState eState ) noexcept;
	void applyReleaseResult( const SIRAudioCommand& command, SIRAudioResult eResult ) noexcept;
	SIRAudioResult enqueue( SIRAudioCommand& command, bool bCritical, const SIRAudioAttributes *pAttributes = nullptr ) noexcept;
	bool applyCompletion( const SIRAudioCompletion& completion ) noexcept;
	void failSubmission( const SIRAudioCommand& command ) noexcept;
	void drainCompletions( void ) noexcept;

public:
	SIRAudioSystem( void ) noexcept = default;
	~SIRAudioSystem( void ) noexcept;
	SIRAudioSystem( const SIRAudioSystem& ) = delete;
	SIRAudioSystem& operator=( const SIRAudioSystem& ) = delete;

	SIRAudioResult initialize(
		const SIRAudioSystemConfig& config,
		const SIRContainerAllocator *pAllocator,
		const SIRAudioBackendOps& backend,
		void *pBackendContext,
		const SIRAudioResourceStore *pResources = nullptr
	) noexcept;
	const SIRPlatformContextData& platformContext( void ) const noexcept;
	void shutdown( void ) noexcept;
	void setLifecycleCallback( SIRAudioLifecycleCallback callback ) noexcept;
	SIRAudioResult playEvent( uint64_t nEventId, SIRAudioEmitterHandle hEmitter, SIRAudioPlayingHandle& hPlaying ) noexcept;
	SIRAudioResult stopEvent( SIRAudioPlayingHandle hPlaying, SIRAudioStopMode eMode ) noexcept;
	SIRAudioResult setParameter( SIRAudioPlayingHandle hPlaying, uint64_t nParameterId, float fValue ) noexcept;
	SIRAudioResult setPlayingVolume( SIRAudioPlayingHandle hPlaying, float fVolume ) noexcept;
	SIRAudioResult setPlayingPitch( SIRAudioPlayingHandle hPlaying, float fPitch ) noexcept;
	SIRAudioResult setPlayingPaused( SIRAudioPlayingHandle hPlaying, bool bPaused ) noexcept;
	SIRAudioResult seekPlayingTimeline( SIRAudioPlayingHandle hPlaying, uint32_t nMilliseconds ) noexcept;
	SIRAudioResult registerEmitter( SIRAudioEmitterHandle& hEmitter ) noexcept;
	SIRAudioResult releaseEmitter( SIRAudioEmitterHandle hEmitter ) noexcept;
	SIRAudioResult setEmitterAttributes( SIRAudioEmitterHandle hEmitter, const SIRAudioAttributes& attributes ) noexcept;
	SIRAudioResult registerListener( SIRAudioListenerHandle& hListener ) noexcept;
	SIRAudioResult releaseListener( SIRAudioListenerHandle hListener ) noexcept;
	SIRAudioResult setListenerAttributes( SIRAudioListenerHandle hListener, const SIRAudioAttributes& attributes ) noexcept;
	SIRAudioResult setEmitterParameter( SIRAudioEmitterHandle hEmitter, uint64_t nParameterId, float fValue ) noexcept;
	SIRAudioResult setGlobalParameter( uint64_t nParameterId, float fValue ) noexcept;
	SIRAudioResult setBusVolume( uint64_t nBusId, float fVolume ) noexcept;
	SIRAudioResult setBusMute( uint64_t nBusId, bool bMute ) noexcept;
	SIRAudioResult setVCAVolume( uint64_t nVCAId, float fVolume ) noexcept;
	SIRAudioResult startSnapshot( uint64_t nSnapshotId ) noexcept;
	SIRAudioResult stopSnapshot( uint64_t nSnapshotId, SIRAudioStopMode eMode ) noexcept;
	SIRAudioResult getPlaybackState( SIRAudioPlayingHandle hPlaying, SIRAudioPlaybackState& eState ) noexcept;
	uint32_t update( void ) noexcept;
};

#endif // __SIR_AUDIO_SYSTEM_H__
