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

#ifndef __SIR_FMOD_SNAPSHOT_BACKEND_H__
#define __SIR_FMOD_SNAPSHOT_BACKEND_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Audio/FMOD/SIRFMODContext.h>
#include <Core/Containers/SIRContainerResult.h>

class SIRFMODBankStore;

// SIRSnapshot event descriptions are borrowed from loaded banks. Each active
// EventInstance is owned here until release succeeds. Call only on the Studio
// owner thread and unregister descriptions before unloading their banks.
struct SIRFMODSnapshotNativeOps
{
	uint32_t nAbiVersion;
	void *pUserData;
	int32_t ( *resolveSnapshot )( void *pUserData, void *pStudio, const char *szPath, void **ppDescription ) noexcept;
	int32_t ( *createInstance )( void *pUserData, void *pDescription, void **ppInstance ) noexcept;
	int32_t ( *startInstance )( void *pUserData, void *pInstance ) noexcept;
	int32_t ( *stopInstance )( void *pUserData, void *pInstance, SIRAudioStopMode eMode ) noexcept;
	int32_t ( *releaseInstance )( void *pUserData, void *pInstance ) noexcept;
};

struct SIRFMODSnapshotRecord
{
	uint64_t nSnapshotId;
	uint64_t nPackageId;
	void *pDescription;
	void *pInstance;
	SIRFMODBankStore *pBankStore;
	uint8_t bStarted;
	uint8_t nReserved[7];
};

// Fixed-capacity, sorted-ID snapshot registry. SIRAllocation happens only during
// initialize; start/stop/release never allocate outside the FMOD SDK.
class SIRFMODSnapshotBackend
{
private:
	SIRFMODContext *m_pContext = nullptr;
	const SIRContainerAllocator *m_pAllocator = nullptr;
	SIRFMODSnapshotNativeOps m_Ops{};
	SIRFMODSnapshotRecord *m_pSnapshots = nullptr;
	uint64_t m_nContextEpoch = 0;
	uint32_t m_nCapacity = 0;
	uint32_t m_nCount = 0;
	int32_t m_nLastNativeResult = 0;
	bool m_bInitialized = false;

	bool isReady( void ) const noexcept;
	bool findSnapshot( uint64_t nSnapshotId, uint32_t& iIndex ) const noexcept;
	SIRAudioResult releaseInstance( SIRFMODSnapshotRecord& record, bool bStop, SIRAudioStopMode eMode ) noexcept;
	void releaseStorage( void ) noexcept;
	SIRAudioResult registerSnapshotInternal( uint64_t nSnapshotId, const char *szPath, SIRFMODBankStore *pBankStore, uint64_t nPackageId ) noexcept;

public:
	SIRFMODSnapshotBackend( void ) noexcept = default;
	~SIRFMODSnapshotBackend( void ) noexcept;
	SIRFMODSnapshotBackend( const SIRFMODSnapshotBackend& ) = delete;
	SIRFMODSnapshotBackend& operator=( const SIRFMODSnapshotBackend& ) = delete;

	SIRAudioResult configure(
		SIRFMODContext *pContext,
		const SIRContainerAllocator *pAllocator,
		const SIRFMODSnapshotNativeOps& ops,
		uint32_t nMaxSnapshots
	) noexcept;
	SIRAudioResult initialize( void ) noexcept;
	SIRAudioResult shutdown( void ) noexcept;
	SIRAudioResult registerSnapshot( uint64_t nSnapshotId, const char *szPath ) noexcept;
	SIRAudioResult registerSnapshotFromBank( uint64_t nSnapshotId, uint64_t nPackageId, SIRFMODBankStore *pBankStore, const char *szPath ) noexcept;
	SIRAudioResult unregisterSnapshot( uint64_t nSnapshotId ) noexcept;
	SIRAudioResult startSnapshot( uint64_t nSnapshotId ) noexcept;
	SIRAudioResult stopSnapshot( uint64_t nSnapshotId, SIRAudioStopMode eMode ) noexcept;
	uint32_t getSnapshotCount( void ) const noexcept;
	bool isBoundTo( const SIRFMODContext *pContext ) const noexcept;
	uint32_t getActiveInstanceCount( void ) const noexcept;
	int32_t getLastNativeResult( void ) const noexcept;
};

SIRFMODSnapshotNativeOps sirGetFMODSnapshotNativeOps( void ) noexcept;

#endif // __SIR_FMOD_SNAPSHOT_BACKEND_H__
