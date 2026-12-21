/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_SERVICES_H__
#define __SIR_EDITOR_SERVICES_H__
#include <Core/SIRPCH.h>
// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
// clang-format on
#include "SIREditorCommandRegistry.h"
#include "SIREditorShortcutManager.h"
#include "SIREditorSearchService.h"
#include "SIREditorSelection.h"
#include "SIREditorNotificationCenter.h"
#include "SIREditorTaskMonitor.h"
#include "SIREditorWorkspaceManager.h"
#include "SIREditorSessionStore.h"
#include "SIREditorAssetAuditService.h"
#include "SIREditorDocumentManager.h"
#include "SIREditorRecoveryStore.h"
#include "SIREditorClipboard.h"
#include "SIREditorHistory.h"

struct SIREditorServicesDesc
{
	uint64_t nProjectEpoch;
	SIREditorCommandRecord *pCommands;
	uint32_t nCommandCapacity;
	SIREditorShortcutBinding *pShortcuts;
	uint32_t nShortcutCapacity;
	SIREditorSearchHit *pSearchHits;
	uint32_t nSearchCapacity;
	SIREditorObjectKey *pSelection;
	SIREditorObjectKey *pSelectionScratch;
	uint32_t nSelectionCapacity;
	SIREditorSelectionSnapshot *pSelectionHistory;
	uint32_t nSelectionHistoryCapacity;
	SIREditorNotification *pNotifications;
	uint32_t nNotificationCapacity;
	SIREditorTaskStatus *pTasks;
	uint32_t nTaskCapacity;
	SIREditorTaskCancelFn pfnCancelTask;
	void *pTaskUser;
	bool bEnablePersistence;
	SIREditorWorkspaceManagerDesc workspace;
	SIREditorSessionStoreDesc session;
	bool bEnableAssetAudit{};
	SIREditorAssetAuditDesc assetAudit{};
	bool bEnableDocumentManager{};
	SIREditorDocumentManagerDesc documentManager{};
	bool bEnableRecoveryStore{};
	SIREditorRecoveryStoreDesc recoveryStore{};
	bool bEnableClipboard{};
	SIREditorClipboardDesc clipboard{};
	bool bEnableHistory{};
	SIREditorHistoryDesc history{};
};

class SIREditorServices final
{
public:
	SIREditorServices( void ) noexcept;
	SIREditorServices( const SIREditorServices& ) = delete;
	SIREditorServices( SIREditorServices&& ) = delete;
	~SIREditorServices( void ) noexcept;
	SIREditorServiceResult initialize( const SIREditorServicesDesc& desc ) noexcept;
	SIREditorServiceResult beginFrame( const SIREditorActionContext& context ) noexcept;
	uint64_t nextActionSequence( void ) noexcept;
	void endFrame( void ) noexcept;
	void shutdown( void ) noexcept;
	bool isInitialized( void ) const noexcept;
	bool isPersistenceInitialized( void ) const noexcept;
	bool isAssetAuditInitialized( void ) const noexcept;
	bool isDocumentManagerInitialized( void ) const noexcept;
	bool isRecoveryStoreInitialized( void ) const noexcept;
	bool isClipboardInitialized( void ) const noexcept;
	bool isHistoryInitialized( void ) const noexcept;
	const SIREditorActionContext *getFrameContext( void ) const noexcept;
	SIREditorCommandRegistry& getCommands( void ) noexcept;
	SIREditorShortcutManager& getShortcuts( void ) noexcept;
	SIREditorSearchService& getSearch( void ) noexcept;
	SIREditorSelection& getSelection( void ) noexcept;
	SIREditorNotificationCenter& getNotifications( void ) noexcept;
	SIREditorTaskMonitor& getTasks( void ) noexcept;
	SIREditorWorkspaceManager& getWorkspaces( void ) noexcept;
	SIREditorSessionStore& getSession( void ) noexcept;
	SIREditorAssetAuditService& getAssetAudit( void ) noexcept;
	SIREditorDocumentManager& getDocumentManager( void ) noexcept;
	SIREditorRecoveryStore& getRecoveryStore( void ) noexcept;
	SIREditorClipboard& getClipboard( void ) noexcept;
	SIREditorHistory& getHistory( void ) noexcept;

private:
	SIREditorCommandRegistry m_Commands;
	SIREditorShortcutManager m_Shortcuts;
	SIREditorSearchService m_Search;
	SIREditorSelection m_Selection;
	SIREditorNotificationCenter m_Notifications;
	SIREditorTaskMonitor m_Tasks;
	SIREditorWorkspaceManager m_Workspaces;
	SIREditorSessionStore m_Session;
	SIREditorAssetAuditService m_AssetAudit;
	SIREditorDocumentManager m_DocumentManager;
	SIREditorRecoveryStore m_RecoveryStore;
	SIREditorClipboard m_Clipboard;
	SIREditorHistory m_History;
	SIREditorActionContext m_FrameContext;
	bool m_bInitialized;
	bool m_bInFrame;
	uint64_t m_nNextActionSequence;
	bool m_bPersistenceInitialized;
	bool m_bAssetAuditInitialized;
	bool m_bDocumentManagerInitialized;
	bool m_bRecoveryStoreInitialized;
	bool m_bClipboardInitialized;
	bool m_bHistoryInitialized;
};
#endif
