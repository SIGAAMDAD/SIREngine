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

#ifndef __SIR_AUDIO_RESOURCES_H__
#define __SIR_AUDIO_RESOURCES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Audio/SIRAudioTypes.h>
#include <Core/Containers/SIRContainerResult.h>
#include <Resources/SIRResourceTypes.h>

class SIRResourceGraph;
class SIRResourceReadScope;

constexpr uint32_t SIR_AUDIO_MANIFEST_MAGIC = 0x41524953U; // "SIRA" on little-endian hosts.
constexpr uint16_t SIR_AUDIO_MANIFEST_VERSION = 1;
constexpr uint8_t SIR_AUDIO_MANIFEST_LITTLE_ENDIAN = 1;

enum class SIRAudioProvider : uint8_t
{
	AudioProviderNone = 0,
	AudioProviderFmod = 1,
	AudioProviderWwise = 2,
	AudioProviderOpenal = 3
};

enum class SIRAudioBindingMode : uint8_t
{
	AudioBindingReject = 0,
	AudioBindingNative = 1,
	AudioBindingEmulated = 2
};

enum class SIRAudioManifestResult : uint8_t
{
	AudioManifestOk = 0,
	AudioManifestInvalidArgument = 1,
	AudioManifestBadSchema = 2,
	AudioManifestProviderMismatch = 3,
	AudioManifestHashMismatch = 4,
	AudioManifestInvalidRecord = 5,
	AudioManifestDuplicateId = 6,
	AudioManifestMissingDependency = 7,
	AudioManifestMissingCapability = 8,
	AudioManifestOutOfMemory = 9,
	AudioManifestEpochExhausted = 10,
	AudioManifestCyclicDependency = 11
};

// Little-endian cooked v1 header. Tables follow directly in this order:
// packages, events, controls, then uint64_t package-dependency IDs.
// The hash covers every byte after the nContentHash field, including header metadata.
struct SIRAudioManifestHeader
{
	uint64_t nContentHash;
	uint64_t nRequiredCapabilities;
	uint64_t nBuildFingerprint;
	uint32_t nMagic;
	uint32_t nTotalBytes;
	uint32_t nPackageCount;
	uint32_t nEventCount;
	uint32_t nControlCount;
	uint32_t nDependencyCount;
	uint16_t nVersion;
	uint16_t nHeaderBytes;
	SIRAudioProvider eProvider;
	uint8_t nEndianness;
	uint16_t nFlags;
	uint64_t nReserved;
};

struct SIRAudioPackageRecord
{
	uint64_t nPackageId;
	uint64_t nProviderPackageKey;
	uint64_t nRequiredCapabilities;
	uint32_t iDependencyStart;
	uint32_t nDependencyCount;
};

struct SIRAudioEventRecord
{
	uint64_t nEventId;
	uint64_t nPackageId;
	uint64_t nProviderEventKey;
	uint64_t nRequiredCapabilities;
};

struct SIRAudioControlRecord
{
	uint64_t nControlId;
	uint64_t nProviderControlId;
	uint64_t nRequiredCapabilities;
	float fDefault;
	float fMinimum;
	float fMaximum;
	SIRAudioControlScope eScope;
	SIRAudioControlType eType;
	SIRAudioBindingMode eBindingMode;
	uint8_t nReserved;
};

struct SIRAudioEventHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
	uint64_t nEpoch;
};

struct SIRAudioPackageHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
	uint64_t nEpoch;
};

static_assert( sizeof( SIRAudioManifestHeader ) == 64, "Audio manifest header ABI changed" );
static_assert( sizeof( SIRAudioPackageRecord ) == 32, "Audio package record ABI changed" );
static_assert( sizeof( SIRAudioEventRecord ) == 32, "Audio event record ABI changed" );
static_assert( sizeof( SIRAudioControlRecord ) == 40, "Audio control record ABI changed" );
static_assert( sizeof( SIRAudioEventHandle ) == 16, "Audio event handle ABI changed" );
static_assert( sizeof( SIRAudioPackageHandle ) == 16, "Audio package handle ABI changed" );

struct SIRAudioManifestLoadOptions
{
	const SIRContainerAllocator *pAllocator;
	uint64_t nAvailableCapabilities;
	SIRAudioProvider eExpectedProvider;
	uint32_t nSourceProviderId;
};

// The store pins one exact GRDG revision for the lifetime of all its lookups.
// An audio provider pin is independent of an active read scope: the audio
// playback lifetime does not stall reclamation of unrelated resource versions.
// The immutable manifest is never copied into audio-owned source storage.
// Load/reload/shutdown and all lookups are serialized by the audio owner.
class SIRAudioResourceStore
{
private:
	const uint8_t *m_pBytes = nullptr;
	SIRResourceGraph *m_pSourceGraph = nullptr;
	SIRResourcePinHandle m_SourcePin{};
	SIRResourceHandle m_SourceHandle{};
	uint64_t m_nSourceRevision = 0;
	const SIRContainerAllocator *m_pAllocator = nullptr;
	SIRAudioManifestHeader m_Header{};
	uint64_t m_nEpoch = 0;
	size_t m_nPackageOffset = 0;
	size_t m_nEventOffset = 0;
	size_t m_nControlOffset = 0;
	size_t m_nDependencyOffset = 0;

	bool findPackageIndex( uint64_t nPackageId, uint32_t& iPackage ) const noexcept;
	bool findEventIndex( uint64_t nEventId, uint32_t& iEvent ) const noexcept;

public:
	SIRAudioResourceStore( void ) noexcept = default;
	~SIRAudioResourceStore( void ) noexcept;
	SIRAudioResourceStore( const SIRAudioResourceStore& ) = delete;
	SIRAudioResourceStore& operator=( const SIRAudioResourceStore& ) = delete;

	static uint64_t hashPayload( const void *pBytes, size_t nBytes ) noexcept;
	SIRAudioManifestResult load(
		SIRResourceGraph& rGraph,
		SIRResourceHandle hManifest,
		SIRResourceChunkId chunkId,
		const SIRAudioManifestLoadOptions& rOptions
	) noexcept;
	const uint8_t *getBorrowedManifestBytes( void ) const noexcept;
	uint64_t getSourceRevision( void ) const noexcept;
	void shutdown( void ) noexcept;
	bool isLoaded( void ) const noexcept;
	uint64_t getEpoch( void ) const noexcept;
	SIRAudioProvider getProvider( void ) const noexcept;
	uint64_t getBuildFingerprint( void ) const noexcept;
	uint32_t getEventCount( void ) const noexcept;
	bool getEventAt( uint32_t iEvent, SIRAudioEventRecord& event ) const noexcept;
	bool findEvent( uint64_t nEventId, SIRAudioEventRecord& event, SIRAudioEventHandle *pHandle = nullptr ) const noexcept;
	bool resolveEvent( SIRAudioEventHandle hEvent, SIRAudioEventRecord& event ) const noexcept;
	uint32_t getPackageCount( void ) const noexcept;
	bool getPackageAt( uint32_t iPackage, SIRAudioPackageRecord& package ) const noexcept;
	bool getPackageDependency( uint64_t nPackageId, uint32_t iDependency, uint64_t& nDependencyId ) const noexcept;
	bool findPackage( uint64_t nPackageId, SIRAudioPackageRecord& package, SIRAudioPackageHandle *pHandle = nullptr ) const noexcept;
	bool resolvePackage( SIRAudioPackageHandle hPackage, SIRAudioPackageRecord& package ) const noexcept;
	uint32_t getControlCount( void ) const noexcept;
	bool getControlAt( uint32_t iControl, SIRAudioControlRecord& control ) const noexcept;
	bool findControl( uint64_t nControlId, SIRAudioControlRecord& control ) const noexcept;
	SIRAudioResult validateControl( uint64_t nControlId, SIRAudioControlScope eScope, float fValue ) const noexcept;
};

#endif // __SIR_AUDIO_RESOURCES_H__
