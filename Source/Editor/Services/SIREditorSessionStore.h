/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_SESSIONSTORE_H__
#define __SIR_EDITOR_SESSIONSTORE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/VFS/SIRVirtualFileSystem.h>
#include "SIREditorPersistenceTypes.h"

constexpr uint32_t SIR_EDITOR_SESSION_KEY_BYTES = 128;
constexpr uint32_t SIR_EDITOR_SESSION_COMMAND_BYTES = 64;

struct SIREditorSessionCommandBinding
{
	char szCommandKey[SIR_EDITOR_SESSION_COMMAND_BYTES];
	uint16_t nKey;
	uint16_t nModifiers;
	uint8_t nScope;
	bool bRepeatable;
};

struct SIREditorSessionStableKey
{
	char szKey[SIR_EDITOR_SESSION_KEY_BYTES];
};

struct SIREditorSessionPanelPresentation
{
	char szPanelId[SIR_EDITOR_STABLE_ID_BYTES];
	char szSelectedTabId[SIR_EDITOR_STABLE_ID_BYTES];
	bool bOpen;
	bool bCollapsed;
};

// All pointers are caller-owned bounded arrays. Records contain stable keys only;
// widget handles, pointers, process IDs and transient job IDs have no wire fields.
struct SIREditorSessionSettings
{
	uint64_t nProjectFingerprint;
	SIREditorSessionCommandBinding *pBindings;
	uint32_t nBindingCount;
	uint32_t nBindingCapacity;
	SIREditorSessionStableKey *pWorkspaces;
	uint32_t nWorkspaceCount;
	uint32_t nWorkspaceCapacity;
	SIREditorSessionStableKey *pOpenDocuments;
	uint32_t nOpenDocumentCount;
	uint32_t nOpenDocumentCapacity;
	SIREditorSessionStableKey *pSelection;
	uint32_t nSelectionCount;
	uint32_t nSelectionCapacity;
	SIREditorSessionPanelPresentation *pPanels;
	uint32_t nPanelCount;
	uint32_t nPanelCapacity;
	SIREditorSessionStableKey *pRecent;
	uint32_t nRecentCount;
	uint32_t nRecentCapacity;
	SIREditorSessionStableKey *pRecoveryReferences;
	uint32_t nRecoveryReferenceCount;
	uint32_t nRecoveryReferenceCapacity;
};

struct SIREditorSessionStoreDesc
{
	SIRVirtualFileSystem *pVFS;
	SIRVFSPath path;
	uint64_t nProjectFingerprint;
	uint8_t *pReadBuffer;
	uint32_t nReadBufferCapacity;
	uint8_t *pWriteBuffer;
	uint32_t nWriteBufferCapacity;
	SIREditorSessionCommandBinding *pBindingScratch;
	uint32_t nBindingScratchCapacity;
	SIREditorSessionStableKey *pWorkspaceScratch;
	uint32_t nWorkspaceScratchCapacity;
	SIREditorSessionStableKey *pOpenDocumentScratch;
	uint32_t nOpenDocumentScratchCapacity;
	SIREditorSessionStableKey *pSelectionScratch;
	uint32_t nSelectionScratchCapacity;
	SIREditorSessionPanelPresentation *pPanelScratch;
	uint32_t nPanelScratchCapacity;
	SIREditorSessionStableKey *pRecentScratch;
	uint32_t nRecentScratchCapacity;
	SIREditorSessionStableKey *pRecoveryReferenceScratch;
	uint32_t nRecoveryReferenceScratchCapacity;
};

class SIREditorSessionStore final
{
public:
	SIREditorSessionStore( void ) noexcept;
	SIREditorSessionStore( const SIREditorSessionStore& ) = delete;
	SIREditorSessionStore( SIREditorSessionStore&& ) = delete;
	~SIREditorSessionStore( void ) noexcept;

	SIREditorPersistenceResult initialize( const SIREditorSessionStoreDesc& desc ) noexcept;
	void shutdown( void ) noexcept;
	SIREditorPersistenceResult load( SIREditorSessionSettings& settings ) noexcept;
	SIREditorPersistenceResult save( const SIREditorSessionSettings& settings ) noexcept;
	SIREditorPersistenceResult encodeToBuffer( const SIREditorSessionSettings& settings, uint32_t *pBytes ) noexcept;
	SIREditorPersistenceResult decodeFromBuffer( const uint8_t *pBytes, uint32_t nBytes, SIREditorSessionSettings& settings ) noexcept;
	void markDirty( void ) noexcept;
	bool isDirty( void ) const noexcept;
	bool isInitialized( void ) const noexcept;

private:
	SIREditorPersistenceResult readCurrentFile( uint32_t *pBytes ) noexcept;
	SIREditorPersistenceResult decode( const uint8_t *pBytes, uint32_t nBytes, bool bApply, SIREditorSessionSettings *pSettings ) noexcept;
	SIREditorPersistenceResult encode( const SIREditorSessionSettings& settings, uint32_t *pBytes ) noexcept;
	SIREditorPersistenceResult makeTemporaryPath( SIRVFSPath& temporary ) const noexcept;

	SIRVirtualFileSystem *m_pVFS;
	SIRVFSPath m_Path;
	uint64_t m_nProjectFingerprint;
	uint8_t *m_pReadBuffer;
	uint32_t m_nReadBufferCapacity;
	uint8_t *m_pWriteBuffer;
	uint32_t m_nWriteBufferCapacity;
	SIREditorSessionCommandBinding *m_pBindingScratch;
	uint32_t m_nBindingScratchCapacity;
	SIREditorSessionStableKey *m_pWorkspaceScratch;
	uint32_t m_nWorkspaceScratchCapacity;
	SIREditorSessionStableKey *m_pOpenDocumentScratch;
	uint32_t m_nOpenDocumentScratchCapacity;
	SIREditorSessionStableKey *m_pSelectionScratch;
	uint32_t m_nSelectionScratchCapacity;
	SIREditorSessionPanelPresentation *m_pPanelScratch;
	uint32_t m_nPanelScratchCapacity;
	SIREditorSessionStableKey *m_pRecentScratch;
	uint32_t m_nRecentScratchCapacity;
	SIREditorSessionStableKey *m_pRecoveryReferenceScratch;
	uint32_t m_nRecoveryReferenceScratchCapacity;
	bool m_bInitialized;
	bool m_bDirty;
};

#endif // __SIR_EDITOR_SESSIONSTORE_H__
