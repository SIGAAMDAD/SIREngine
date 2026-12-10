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

#ifndef __SIR_SCRIPT_CODE_MANAGER_H__
#define __SIR_SCRIPT_CODE_MANAGER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Core/SIRScriptBindingRegistry.h>
#include <Core/Platform/Shared/SIRThread.h>

// An externally produced artifact. The build fingerprint is an opaque cache
// identity, NOT an integrity proof; the resource provider validates its bytes.
struct SIRScriptCodeArtifact
{
	uint64_t nBackendId;
	uint64_t nProgramId;
	uint64_t nRevision;
	uint64_t nFormatId;
	uint64_t nSchemaFingerprint;
	uint64_t nTargetId;
	uint64_t nBuildFingerprint;
};

struct SIRScriptCodeHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
};

struct SIRScriptCodeStats
{
	uint64_t nPinnedArtifactBytes;
	uint32_t nArtifacts;
	uint32_t nRetiredArtifacts;
	uint32_t nActiveRuntimeLeases;
};

struct SIRScriptCodeSlot
{
	SIRScriptCodeArtifact artifact;
	SIRScriptProgramView view;
	uint64_t nProviderLease;
	uint32_t nGeneration;
	uint32_t nPins;
	bool bOccupied;
	bool bActive;
	bool bRetired;
};

struct SIRScriptCodeLeaseSlot
{
	uint32_t nGeneration;
	uint32_t iArtifact;
	bool bOccupied;
};

// Owner-thread staging/activation. The artifact source keeps immutable bytes
// resident; a separate host-side lease is issued for every runtime load.
// Retired versions remain resident while any runtime code lease is live.
class SIRScriptCodeManager
{
public:
	explicit SIRScriptCodeManager( const SIRScriptBindingRegistry *pRegistry ) noexcept;
	~SIRScriptCodeManager( void ) noexcept;
	SIRScriptCodeManager( const SIRScriptCodeManager& ) = delete;
	SIRScriptCodeManager& operator=( const SIRScriptCodeManager& ) = delete;

	SIRScriptResult configure( uint64_t nTargetId, const SIRScriptProgramSourceAPI& provider ) noexcept;
	SIRScriptResult stage( const SIRScriptCodeArtifact& artifact, SIRScriptCodeHandle *pHandle ) noexcept;
	SIRScriptResult activate( SIRScriptCodeHandle handle ) noexcept;
	SIRScriptResult discard( SIRScriptCodeHandle handle ) noexcept;
	SIRScriptResult retire( SIRScriptCodeHandle handle ) noexcept;
	SIRScriptResult activeRevision( uint64_t nBackendId, uint64_t nProgramId, uint64_t *pRevision ) const noexcept;
	SIRScriptResult shutdown( void ) noexcept;
	SIRScriptCodeStats stats( void ) const noexcept;
	SIRScriptProgramSourceAPI makeProgramSourceAPI( void ) noexcept;

private:
	static constexpr uint32_t MAX_ARTIFACTS = 32;
	static constexpr uint32_t MAX_LEASES = 128;

	static uint32_t nextGeneration( uint32_t nGeneration ) noexcept;
	static bool validView( const SIRScriptProgramView& view, const SIRScriptCodeArtifact& artifact ) noexcept;
	static SIRScriptResult acquireThunk(
		void *pUser,
		uint64_t nBackendId,
		uint64_t nProgramId,
		uint64_t nRevision,
		SIRScriptProgramView *pView,
		uint64_t *pToken
	) noexcept;
	static void releaseThunk( void *pUser, uint64_t nToken ) noexcept;
	bool isOwnerThread( void ) const noexcept;
	int32_t resolve( SIRScriptCodeHandle handle ) const noexcept;
	SIRScriptResult acquire( uint64_t nBackendId, uint64_t nProgramId, uint64_t nRevision, SIRScriptProgramView *pView, uint64_t *pToken ) noexcept;
	void release( uint64_t nToken ) noexcept;
	void destroySlot( uint32_t iSlot ) noexcept;

	const SIRScriptBindingRegistry *m_pRegistry;
	const SIRThreadId m_OwnerThread;
	SIRScriptProgramSourceAPI m_Provider;
	uint64_t m_nTargetId;
	SIRScriptCodeSlot m_szArtifacts[MAX_ARTIFACTS];
	SIRScriptCodeLeaseSlot m_szLeases[MAX_LEASES];
	bool m_bInProvider;
};

#endif // __SIR_SCRIPT_CODE_MANAGER_H__
