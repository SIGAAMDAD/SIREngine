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

#ifndef __SIR_FMOD_BANK_STORE_H__
#define __SIR_FMOD_BANK_STORE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Audio/FMOD/SIRFMODContext.h>
#include <Audio/FMOD/SIRFMODVoiceBackend.h>
#include <Core/Containers/SIRContainerResult.h>

enum class SIRFMODSampleState : uint8_t
{
	FmodSampleUnloaded = 0,
	FmodSampleLoading = 1,
	FmodSampleReady = 2,
	FmodSampleError = 3
};

enum class SIRFMODBankObjectKind : uint8_t
{
	FmodBankObjectBus = 1,
	FmodBankObjectVca = 2,
	FmodBankObjectSnapshot = 3
};

// FMOD handles and file operations stay on the audio owner thread. The
// native SDK callback verifies event membership in the specific bank, using
// the provided accounting allocator for temporary cold-path scratch storage.
struct SIRFMODBankNativeOps
{
	uint32_t nAbiVersion;
	void *pUserData;
	int32_t ( *loadFile )( void *pUserData, void *pStudio, const char *szPath, void **ppBank ) noexcept;
	int32_t ( *unload )( void *pUserData, void *pBank ) noexcept;
	int32_t ( *preloadSamples )( void *pUserData, void *pBank ) noexcept;
	int32_t ( *sampleState )( void *pUserData, void *pBank, SIRFMODSampleState *pState ) noexcept;
	int32_t ( *containsEvent )(
		void *pUserData,
		void *pStudio,
		void *pBank,
		const char *szPath,
		const SIRContainerAllocator *pAllocator,
		uint8_t *pbFound
	) noexcept;
	int32_t ( *containsObject )(
		void *pUserData,
		void *pStudio,
		void *pBank,
		SIRFMODBankObjectKind eKind,
		const char *szPath,
		const SIRContainerAllocator *pAllocator,
		uint8_t *pbFound
	) noexcept;
	int32_t ( *loadFileAsync )( void *pUserData, void *pStudio, const char *szPath, void **ppBank ) noexcept;
	int32_t ( *getLoadState )( void *pUserData, void *pBank, SIRFMODSampleState *pState ) noexcept;
};

struct SIRFMODBankSlot
{
	uint64_t nPackageId;
	void *pBank;
	uint32_t nBorrowedObjects;
	uint8_t bPreloadRequested;
	uint8_t bUsable;
	uint8_t nReserved[2];
};

struct SIRFMODBankEvent
{
	uint64_t nPackageId;
	uint64_t nEventId;
};

// Owns loaded FMOD bank handles. The voice backend owns event-instance
// handles; this store owns bank-to-event registration and sample requests.
// Shutdown the audio system and this store before destroying Studio context.
class SIRFMODBankStore
{
private:
	SIRFMODContext *m_pContext = nullptr;
	SIRFMODVoiceBackend *m_pVoices = nullptr;
	const SIRContainerAllocator *m_pAllocator = nullptr;
	SIRFMODBankNativeOps m_Ops{};
	SIRFMODBankSlot *m_pBanks = nullptr;
	SIRFMODBankEvent *m_pEvents = nullptr;
	uint64_t m_nContextEpoch = 0;
	uint32_t m_nBankCapacity = 0;
	uint32_t m_nEventCapacity = 0;
	uint32_t m_nBankCount = 0;
	uint32_t m_nEventCount = 0;
	int32_t m_nLastNativeResult = 0;
	bool m_bInitialized = false;

	bool findBank( uint64_t nPackageId, uint32_t& iBank ) const noexcept;
	void eraseBindings( uint64_t nPackageId ) noexcept;
	void releaseStorage( void ) noexcept;

public:
	SIRFMODBankStore( void ) noexcept = default;
	~SIRFMODBankStore( void ) noexcept;
	SIRFMODBankStore( const SIRFMODBankStore& ) = delete;
	SIRFMODBankStore& operator=( const SIRFMODBankStore& ) = delete;

	SIRAudioResult initialize(
		SIRFMODContext *pContext,
		SIRFMODVoiceBackend *pVoices,
		const SIRContainerAllocator *pAllocator,
		const SIRFMODBankNativeOps& ops,
		uint32_t nMaxBanks,
		uint32_t nMaxEventBindings
	) noexcept;
	SIRAudioResult loadBank( uint64_t nPackageId, const char *szBankPath ) noexcept;
	SIRAudioResult beginLoadBank( uint64_t nPackageId, const char *szBankPath ) noexcept;
	SIRAudioResult pollBankLoad( uint64_t nPackageId ) noexcept;
	SIRAudioResult bindEvent( uint64_t nPackageId, uint64_t nEventId, const char *szEventPath ) noexcept;
	SIRAudioResult unbindEvent( uint64_t nPackageId, uint64_t nEventId ) noexcept;
	SIRAudioResult preloadSamples( uint64_t nPackageId ) noexcept;
	SIRAudioResult getSampleState( uint64_t nPackageId, SIRFMODSampleState& eState ) noexcept;
	SIRAudioResult unloadBank( uint64_t nPackageId ) noexcept;
	SIRAudioResult shutdown( void ) noexcept;
	bool isReady( void ) const noexcept;
	uint32_t getLoadedBankCount( void ) const noexcept;
	bool hasLoadedBank( uint64_t nPackageId ) const noexcept;
	bool isBoundTo( const SIRFMODContext *pContext ) const noexcept;
	SIRAudioResult containsBankObject( uint64_t nPackageId, SIRFMODBankObjectKind eKind, const char *szPath ) noexcept;
	SIRAudioResult pinBankObject( uint64_t nPackageId ) noexcept;
	void unpinBankObject( uint64_t nPackageId ) noexcept;
	uint32_t getBankObjectPinCount( uint64_t nPackageId ) const noexcept;
	uint32_t getBoundEventCount( void ) const noexcept;
	int32_t getLastNativeResult( void ) const noexcept;
};

// Supplied by the SDK-SIREnabled provider translation unit only.
SIRFMODBankNativeOps sirGetFMODBankNativeOps( void ) noexcept;

#endif // __SIR_FMOD_BANK_STORE_H__
