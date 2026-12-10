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

#ifndef __SIR_FMOD_CONTEXT_H__
#define __SIR_FMOD_CONTEXT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Audio/SIRAudioTypes.h>
#include <Core/Platform/Shared/SIRPlatformContext.h>
#include <atomic>

enum class SIRFMODContextState : uint8_t
{
	FmodContextEmpty = 0,
	FmodContextCreated = 1,
	FmodContextReady = 2,
	FmodContextReleaseFailed = 3
};

enum class SIRFMODContextResult : uint8_t
{
	FmodOk = 0,
	FmodInvalidArgument = 1,
	FmodBadState = 2,
	FmodNativeError = 3,
	FmodVersionMismatch = 4,
	FmodInvalidDriver = 5,
	FmodReleaseError = 6
};

struct SIRFMODContextConfig
{
	int32_t nMaxChannels;
	int32_t iOutputDriver;
	uint8_t bNoSound;
	uint8_t bSynchronousUpdate;
	uint8_t bRightHanded;
	uint8_t nReserved;
};

// Private FMOD provider bridge. All opaque native objects belong exclusively
// to the Studio owner. The Core System pointer is borrowed, never released.
// Callback return values are native FMOD_RESULT codes; 0 means FMOD_OK.
struct SIRFMODNativeOps
{
	uint32_t nAbiVersion;
	uint32_t nSDKVersion;
	void *pUserData;
	int32_t ( *createStudio )( void *pUserData, void **ppStudio ) noexcept;
	int32_t ( *getCore )( void *pUserData, void *pStudio, void **ppCore ) noexcept;
	int32_t ( *getVersion )( void *pUserData, void *pCore, uint32_t *pVersion ) noexcept;
	int32_t ( *getDriverCount )( void *pUserData, void *pCore, int32_t *pCount ) noexcept;
	int32_t ( *setDriver )( void *pUserData, void *pCore, int32_t iDriver ) noexcept;
	int32_t ( *queryOutputDevice )( void *pUserData, void *pCore, int32_t *pDriver, uint64_t *pPhysicalId ) noexcept;
	int32_t ( *setNoSound )( void *pUserData, void *pCore ) noexcept;
	int32_t ( *initializeStudio )( void *pUserData, void *pStudio, const SIRFMODContextConfig *pConfig ) noexcept;
	int32_t ( *updateStudio )( void *pUserData, void *pStudio ) noexcept;
	int32_t ( *releaseStudio )( void *pUserData, void *pStudio ) noexcept;
	int32_t ( *registerDeviceLoss )( void *pUserData, void *pCore, void *pOwner, void ( *pfnSignal )( void *pOwner ) noexcept ) noexcept;
};

// The owner thread exclusively invokes all methods and quiesces callbacks
// before shutdown. Failure to release retains native ownership for retry.
class SIRFMODContext
{
private:
	friend class SIRFMODVoiceBackend;
	friend class SIRFMODBankStore;
	friend class SIRFMODMixerBackend;
	friend class SIRFMODSnapshotBackend;
	SIRFMODNativeOps m_Ops{};
	void *m_pStudio = nullptr;
	void *m_pCoreBorrowed = nullptr;
	uint32_t m_nRuntimeVersion = 0;
	uint64_t m_nEpoch = 0;
	uint64_t m_nOutputGeneration = 0;
	int32_t m_iOutputDriver = -1;
	uint64_t m_nOutputPhysicalId = 0;
	int32_t m_nLastNativeResult = 0;
	uint32_t m_nBorrowedBankObjects = 0;
	uint32_t m_nUnscopedBankObjects = 0;
	std::atomic<uint32_t> m_nDeviceLossSignals = std::atomic<uint32_t>( 0 );
	uint32_t m_nAcknowledgedDeviceLoss = 0;
	uint32_t m_nRecoveryAttempts = 0;
	uint32_t m_nSuccessfulRecoveries = 0;
	bool m_bNoSound = false;
	SIRFMODContextState m_eState = SIRFMODContextState::FmodContextEmpty;

	SIRFMODContextResult rollback( SIRFMODContextResult eOriginalError, int32_t nNativeError ) noexcept;
	bool pinBorrowedBankObject( bool bBankScoped = false ) noexcept;
	void unpinBorrowedBankObject( bool bBankScoped = false ) noexcept;

public:
	SIRFMODContext( void ) noexcept = default;
	~SIRFMODContext( void ) noexcept;
	SIRFMODContext( const SIRFMODContext& ) = delete;
	SIRFMODContext& operator=( const SIRFMODContext& ) = delete;

	SIRFMODContextResult initialize( const SIRFMODContextConfig& config, const SIRFMODNativeOps& ops ) noexcept;
	SIRFMODContextResult update( void ) noexcept;
	SIRFMODContextResult shutdown( void ) noexcept;
	SIRFMODContextResult getDriverCount( int32_t& nCount ) noexcept;
	SIRFMODContextResult changeDriver( int32_t iDriver ) noexcept;
	SIRFMODContextResult recoverOutput( int32_t iPreferredDriver, bool bFallbackToFirst ) noexcept;
	bool needsDeviceRecovery( void ) const noexcept;
	uint32_t getDeviceLossSignalCount( void ) const noexcept;
	uint32_t getSuccessfulRecoveryCount( void ) const noexcept;
	static void notifyDeviceLoss( void *pOwner ) noexcept;
	bool isReady( void ) const noexcept;
	SIRFMODContextState getState( void ) const noexcept;
	int32_t getLastNativeResult( void ) const noexcept;
	uint32_t getRuntimeVersion( void ) const noexcept;
	uint64_t getEpoch( void ) const noexcept;
	SIRPlatformDeviceIdentity getOutputDeviceIdentity( void ) const noexcept;
	uint32_t getBorrowedBankObjectCount( void ) const noexcept;
	uint32_t getUnscopedBankObjectCount( void ) const noexcept;
};

// Defined only in the SDK-SIREnabled SIRFMODNativeApi.cpp translation unit.
// Does not require an FMOD SDK header at the call site.
SIRFMODNativeOps sirGetFMODNativeOps( void ) noexcept;

#endif // __SIR_FMOD_CONTEXT_H__
