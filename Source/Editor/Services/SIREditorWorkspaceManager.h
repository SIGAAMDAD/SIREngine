/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_WORKSPACEMANAGER_H__
#define __SIR_EDITOR_WORKSPACEMANAGER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/VFS/SIRVirtualFileSystem.h>
#include "SIREditorPersistenceTypes.h"

struct SIREditorWorkspacePreset
{
	char szStableId[SIR_EDITOR_STABLE_ID_BYTES];
	// Caller-owned blob storage; initialize the workspace descriptor slots with
	// these buffers before manager initialization so imported presets can fit.
	uint8_t *pLayoutBytes;
	uint32_t nLayoutCapacity;
	uint32_t nLayoutBytes;
	bool bOccupied;
};

// The adapter may bridge ImGui's in-memory ini snapshot or another dock model.
// Its bytes must encode stable panel IDs only; apply must leave the old layout
// intact when it returns false.
typedef bool ( *SIREditorCaptureLayoutFn )( void *pContext, uint8_t *pBytes, uint32_t nCapacity, uint32_t *pWritten ) noexcept;
typedef bool ( *SIREditorApplyLayoutFn )( void *pContext, const uint8_t *pBytes, uint32_t nBytes ) noexcept;
typedef bool ( *SIREditorResetLayoutFn )( void *pContext ) noexcept;
typedef bool ( *SIREditorMaximizePanelFn )( void *pContext, const char *pszStablePanelId ) noexcept;

struct SIREditorWorkspaceManagerDesc
{
	SIRVirtualFileSystem *pVFS;
	SIREditorWorkspacePreset *pPresets;
	uint32_t nPresetCapacity;
	uint8_t *pLayoutScratch;
	uint32_t nLayoutScratchCapacity;
	uint8_t *pIoBuffer;
	uint32_t nIoBufferCapacity;
	void *pAdapterContext;
	SIREditorCaptureLayoutFn pfnCaptureLayout;
	SIREditorApplyLayoutFn pfnApplyLayout;
	SIREditorResetLayoutFn pfnResetLayout;
	SIREditorMaximizePanelFn pfnMaximizePanel;
};

class SIREditorWorkspaceManager final
{
public:
	SIREditorWorkspaceManager( void ) noexcept;
	SIREditorWorkspaceManager( const SIREditorWorkspaceManager& ) = delete;
	SIREditorWorkspaceManager( SIREditorWorkspaceManager&& ) = delete;
	~SIREditorWorkspaceManager( void ) noexcept;

	SIREditorPersistenceResult initialize( const SIREditorWorkspaceManagerDesc& desc ) noexcept;
	void shutdown( void ) noexcept;
	SIREditorPersistenceResult registerPreset( const char *pszStableId, uint8_t *pLayoutBytes, uint32_t nLayoutCapacity ) noexcept;
	SIREditorPersistenceResult activate( const char *pszStableId ) noexcept;
	SIREditorPersistenceResult capture( const char *pszStableId ) noexcept;
	SIREditorPersistenceResult restore( const char *pszStableId ) noexcept;
	SIREditorPersistenceResult importPreset( const SIRVFSPath& path, char *pszImportedId, uint32_t nIdCapacity ) noexcept;
	SIREditorPersistenceResult exportPreset( const char *pszStableId, const SIRVFSPath& path ) noexcept;
	SIREditorPersistenceResult maximize( const char *pszStablePanelId ) noexcept;
	SIREditorPersistenceResult restoreMaximized( void ) noexcept;
	SIREditorPersistenceResult reset( void ) noexcept;
	const char *getActiveId( void ) const noexcept;
	const char *getMaximizedPanelId( void ) const noexcept;
	uint32_t getPresetCount( void ) const noexcept;
	const SIREditorWorkspacePreset *getPreset( uint32_t nIndex ) const noexcept;
	bool isInitialized( void ) const noexcept;

private:
	SIREditorWorkspacePreset *findPreset( const char *pszStableId ) noexcept;
	const SIREditorWorkspacePreset *findPreset( const char *pszStableId ) const noexcept;
	SIREditorPersistenceResult readFile( const SIRVFSPath& path, uint32_t *pBytes ) noexcept;
	SIREditorPersistenceResult makeTemporaryPath( const SIRVFSPath& destination, SIRVFSPath& temporary ) const noexcept;
	static bool validStableId( const char *pszId, uint32_t nMaximum ) noexcept;
	static bool copyText( char *pDestination, uint32_t nCapacity, const char *pszSource ) noexcept;

	SIRVirtualFileSystem *m_pVFS;
	SIREditorWorkspacePreset *m_pPresets;
	uint32_t m_nPresetCapacity;
	uint32_t m_nPresetCount;
	uint8_t *m_pLayoutScratch;
	uint32_t m_nLayoutScratchCapacity;
	uint8_t *m_pIoBuffer;
	uint32_t m_nIoBufferCapacity;
	void *m_pAdapterContext;
	SIREditorCaptureLayoutFn m_pfnCaptureLayout;
	SIREditorApplyLayoutFn m_pfnApplyLayout;
	SIREditorResetLayoutFn m_pfnResetLayout;
	SIREditorMaximizePanelFn m_pfnMaximizePanel;
	char m_szActiveId[SIR_EDITOR_STABLE_ID_BYTES];
	char m_szMaximizedPanelId[SIR_EDITOR_STABLE_ID_BYTES];
	bool m_bInitialized;
};

#endif // __SIR_EDITOR_WORKSPACEMANAGER_H__
