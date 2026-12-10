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

#ifndef __SIR_SCRIPT_CACHED_PROGRAM_SOURCE_H__
#define __SIR_SCRIPT_CACHED_PROGRAM_SOURCE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Core/SIRScriptArtifactCache.h>
#include <Scripting/Core/SIRScriptScheduler.h>
#include <Core/Platform/Shared/SIRThread.h>

struct SIRScriptCachedEntryHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
};

struct SIRScriptCachedSourceStats
{
	uint64_t nResidentBytes;
	uint64_t nPeakResidentBytes;
	uint32_t nRegisteredArtifacts;
	uint32_t nResidentArtifacts;
	uint32_t nActiveLeases;
};

struct SIRScriptCachedSourceEntry
{
	SIRScriptCachedArtifact descriptor;
	SIRScriptPayloadAllocation allocation;
	uint32_t nGeneration;
	uint32_t nPins;
	bool bOccupied;
};

struct SIRScriptCachedSourceLease
{
	uint32_t nGeneration;
	uint32_t iEntry;
	bool bOccupied;
};

// Owner-thread bridge between verified on-disk artifacts and immutable program
// source leases. The caller supplies an engine-owned, individually reclaimable
// allocator. No implicit heap fallback, executable mapping, or JIT machinery.
// Keep this provider and its cache/allocator alive until code-manager shutdown.
class SIRScriptCachedProgramSource
{
public:
	SIRScriptCachedProgramSource( void ) noexcept;
	~SIRScriptCachedProgramSource( void ) noexcept;
	SIRScriptCachedProgramSource( const SIRScriptCachedProgramSource& ) = delete;
	SIRScriptCachedProgramSource& operator=( const SIRScriptCachedProgramSource& ) = delete;

	SIRScriptResult configure( SIRScriptArtifactCache *pCache, const SIRScriptPayloadAllocatorAPI& allocator, uint64_t nMaximumResidentBytes ) noexcept;
	SIRScriptResult registerArtifact( const SIRScriptCachedArtifact& descriptor, SIRScriptCachedEntryHandle *pHandle ) noexcept;
	SIRScriptResult unregisterArtifact( SIRScriptCachedEntryHandle handle ) noexcept;
	SIRScriptResult shutdown( void ) noexcept;
	SIRScriptCachedSourceStats stats( void ) const noexcept;
	SIRScriptProgramSourceAPI makeProgramSourceAPI( void ) noexcept;

private:
	static constexpr uint32_t MAX_ENTRIES = 32;
	static constexpr uint32_t MAX_LEASES = 128;

	static uint32_t nextGeneration( uint32_t nGeneration ) noexcept;
	static bool validDescriptor( const SIRScriptCachedArtifact& descriptor ) noexcept;
	static bool sameDescriptor( const SIRScriptCachedArtifact& a, const SIRScriptCachedArtifact& b ) noexcept;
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
	SIRScriptResult acquire( uint64_t nBackendId, uint64_t nProgramId, uint64_t nRevision, SIRScriptProgramView *pView, uint64_t *pToken ) noexcept;
	void release( uint64_t nToken ) noexcept;
	void releaseEntry( uint32_t iEntry ) noexcept;

	SIRScriptArtifactCache *m_pCache;
	SIRScriptPayloadAllocatorAPI m_Allocator;
	const SIRThreadId m_OwnerThread;
	uint64_t m_nMaximumResidentBytes;
	uint64_t m_nResidentBytes;
	uint64_t m_nPeakResidentBytes;
	SIRScriptCachedSourceEntry m_szEntries[MAX_ENTRIES];
	SIRScriptCachedSourceLease m_szLeases[MAX_LEASES];
	bool m_bInAllocator;
};

#endif // __SIR_SCRIPT_CACHED_PROGRAM_SOURCE_H__
