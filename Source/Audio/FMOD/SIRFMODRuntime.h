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

#ifndef __SIR_FMOD_RUNTIME_H__
#define __SIR_FMOD_RUNTIME_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Audio/FMOD/SIRFMODBankStore.h>
#include <Audio/FMOD/SIRFMODMixerBackend.h>
#include <Audio/FMOD/SIRFMODMemoryBudget.h>
#include <Audio/FMOD/SIRFMODPackageLoader.h>
#include <Audio/FMOD/SIRFMODSnapshotBackend.h>
#include <Audio/FMOD/SIRFMODVoiceBackend.h>
#include <Audio/SIRAudioSystem.h>

// Paths are temporary borrowings, valid until the synchronous register call
// returns. Stable provider keys come from the immutable cooked manifest.
struct SIRFMODRuntimeEventResolver
{
	void *pUserData;
	SIRAudioResult ( *resolve )( void *pUserData, uint64_t nEventId, uint64_t nProviderKey, const char **pszEventPath ) noexcept;
};
enum class SIRFMODRuntimeObjectKind : uint8_t
{
	FmodRuntimeBus = 1,
	FmodRuntimeVca = 2,
	FmodRuntimeSnapshot = 3
};

// The editor/cooker provides these immutable records beside the existing v1
// audio manifest. The package ID must name the bank supplying this object.
struct SIRFMODRuntimeObject
{
	uint64_t nObjectId;
	uint64_t nPackageId;
	uint64_t nProviderKey;
	SIRFMODRuntimeObjectKind eKind;
	uint8_t nReserved[7];
};

struct SIRFMODRuntimeObjectResolver
{
	void *pUserData;
	SIRAudioResult ( *resolve )( void *pUserData, SIRFMODRuntimeObjectKind eKind, uint64_t nObjectId, uint64_t nProviderKey, const char **pszPath ) noexcept;
};

// FMOD Memory_Initialize is process-global and must precede System::create.
// The NMD allocator supplied at installation must remain process-lifetime.
struct SIRFMODRuntimeMemoryNativeOps
{
	uint32_t nAbiVersion;
	SIRAudioResult ( *install )( const SIRContainerAllocator *pAllocator, uint64_t nBudgetBytes ) noexcept;
	SIRFMODMemoryBudgetStats ( *getStats )( void ) noexcept;
};

struct SIRFMODRuntimeNativeOps
{
	SIRFMODNativeOps context;
	SIRFMODVoiceNativeOps voice;
	SIRFMODBankNativeOps bank;
	SIRFMODMixerNativeOps mixer;
	SIRFMODSnapshotNativeOps snapshot;
	SIRFMODRuntimeMemoryNativeOps memory;
};

struct SIRFMODRuntimeConfig
{
	SIRFMODContextConfig context;
	SIRAudioSystemConfig audio;
	const SIRContainerAllocator *pAllocator;
	const SIRAudioResourceStore *pManifest;
	SIRFMODPackagePathResolver packageResolver;
	SIRFMODRuntimeEventResolver eventResolver;
	SIRFMODRuntimeObjectResolver objectResolver;
	const SIRFMODRuntimeObject *pObjects;
	uint32_t nObjectCount;
	uint32_t nMaxRegisteredEvents;
	uint32_t nMaxRegisteredParameters;
	uint32_t nMaxEmitterParameters;
	uint32_t nMaxBanks;
	uint32_t nMaxBankEventBindings;
	uint32_t nMaxMixerControls;
	uint32_t nMaxSnapshots;
	uint64_t nEngineMemoryBudgetBytes;
	uint64_t nNativeMemoryBudgetBytes;
};

// One audio owner. Quiesce producers before shutdown. Native FMOD objects,
// manifest pointers and temporary path strings never enter portable queues.
// A failed bank retirement retains its registered owner for explicit retry.
class SIRFMODRuntime
{
private:
	SIRFMODMemoryBudget m_Memory;
	SIRFMODContext m_Context;
	SIRFMODVoiceBackend m_Voices;
	SIRAudioSystem m_Audio;
	SIRFMODBankStore m_Banks;
	SIRFMODMixerBackend m_Mixer;
	SIRFMODSnapshotBackend m_Snapshots;
	SIRFMODPackageLoader m_Packages;
	const SIRAudioResourceStore *m_pManifest = nullptr;
	const SIRContainerAllocator *m_pAllocator = nullptr;
	SIRFMODRuntimeEventResolver m_EventResolver{};
	SIRFMODRuntimeObjectResolver m_ObjectResolver{};
	const SIRFMODRuntimeObject *m_pObjects = nullptr;
	uint8_t *m_pEventStates = nullptr;
	uint8_t *m_pObjectStates = nullptr;
	uint64_t m_nManifestEpoch = 0;
	uint32_t m_nEventCount = 0;
	uint32_t m_nObjectCount = 0;
	int32_t m_nLastNativeResult = 0;
	bool m_bInitialized = false;
	SIRFMODMemoryBudgetStats ( *m_NativeMemoryStats )( void ) noexcept = nullptr;

	SIRAudioResult registerNativeParameters( void ) noexcept;
	SIRAudioResult bindPackageResources( void ) noexcept;
	void rollbackNewBindings( void ) noexcept;
	void commitNewBindings( void ) noexcept;
	void synchronizeReleasedBindings( void ) noexcept;
	void releaseBindingStorage( void ) noexcept;

public:
	SIRFMODRuntime( void ) noexcept = default;
	~SIRFMODRuntime( void ) noexcept;
	SIRFMODRuntime( const SIRFMODRuntime& ) = delete;
	SIRFMODRuntime& operator=( const SIRFMODRuntime& ) = delete;

	SIRAudioResult initialize( const SIRFMODRuntimeConfig& config, const SIRFMODRuntimeNativeOps& ops ) noexcept;
	SIRAudioResult shutdown( void ) noexcept;
	SIRAudioResult loadPackage( uint64_t nPackageId, bool bPreloadSamples ) noexcept;
	SIRAudioResult beginLoadPackage( uint64_t nPackageId, bool bPreloadSamples ) noexcept;
	SIRAudioResult pollLoadPackage( void ) noexcept;
	SIRAudioResult cancelLoadPackage( void ) noexcept;
	uint64_t getPendingPackageId( void ) const noexcept;
	SIRAudioResult getSampleState( uint64_t nPackageId, SIRFMODSampleState& eState ) noexcept;
	SIRAudioResult recoverOutput( int32_t iPreferredDriver, bool bFallbackToFirst ) noexcept;
	SIRAudioResult releasePackage( uint64_t nPackageId ) noexcept;
	SIRAudioResult collectUnused( void ) noexcept;
	uint32_t update( void ) noexcept;
	SIRAudioResult getPlayingTimeline( SIRAudioPlayingHandle hPlaying, uint32_t& nMilliseconds ) noexcept;
	bool isReady( void ) const noexcept;
	SIRAudioSystem& getAudio( void ) noexcept;
	SIRFMODContext& getContext( void ) noexcept;
	SIRFMODMixerBackend& getMixer( void ) noexcept;
	SIRFMODSnapshotBackend& getSnapshots( void ) noexcept;
	SIRFMODBankStore& getBanks( void ) noexcept;
	SIRFMODPackageLoader& getPackages( void ) noexcept;
	int32_t getLastNativeResult( void ) const noexcept;
	SIRFMODMemoryBudgetStats getMemoryStats( void ) const noexcept;
	SIRFMODMemoryBudgetStats getNativeMemoryStats( void ) const noexcept;
};

// Defined only in SDK-SIREnabled SIRFMODRuntimeNativeApi.cpp.
SIRFMODRuntimeNativeOps sirGetFMODRuntimeNativeOps( void ) noexcept;
SIRFMODRuntimeMemoryNativeOps sirGetFMODNativeMemoryOps( void ) noexcept;

#endif // __SIR_FMOD_RUNTIME_H__
