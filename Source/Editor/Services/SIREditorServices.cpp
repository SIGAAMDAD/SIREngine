/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorServices.h"

SIREditorServices::SIREditorServices( void ) noexcept
	: m_Commands(),
	  m_Shortcuts(),
	  m_Search(),
	  m_Selection(),
	  m_Notifications(),
	  m_Tasks(),
	  m_Workspaces(),
	  m_Session(),
	  m_AssetAudit(),
	  m_DocumentManager(),
	  m_RecoveryStore(),
	  m_Clipboard(),
	  m_History(),
	  m_FrameContext{},
	  m_bInitialized( false ),
	  m_bInFrame( false ),
	  m_nNextActionSequence( 1 ),
	  m_bPersistenceInitialized( false ),
	  m_bAssetAuditInitialized( false ),
	  m_bDocumentManagerInitialized( false ),
	  m_bRecoveryStoreInitialized( false ),
	  m_bClipboardInitialized( false ),
	  m_bHistoryInitialized( false )
{
}

SIREditorServices::~SIREditorServices( void ) noexcept
{
	shutdown();
}

SIREditorServiceResult SIREditorServices::initialize( const SIREditorServicesDesc& desc ) noexcept
{
	if ( m_bInitialized ) {
		return SIREditorServiceResult::InvalidState;
	}
	if ( m_Commands.initialize( desc.nProjectEpoch, desc.pCommands, desc.nCommandCapacity ) != SIREditorServiceResult::Ok ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	if ( m_Shortcuts.initialize( desc.pShortcuts, desc.nShortcutCapacity, &m_Commands ) != SIREditorServiceResult::Ok ||
		 m_Search.initialize( desc.nProjectEpoch, desc.pSearchHits, desc.nSearchCapacity ) != SIREditorServiceResult::Ok ||
		 m_Selection.initialize(
			 desc.nProjectEpoch, desc.pSelection, desc.pSelectionScratch, desc.nSelectionCapacity, desc.pSelectionHistory, desc.nSelectionHistoryCapacity
		 ) != SIREditorServiceResult::Ok ||
		 m_Notifications.initialize( desc.pNotifications, desc.nNotificationCapacity, &m_Commands ) != SIREditorServiceResult::Ok ||
		 m_Tasks.initialize( desc.pTasks, desc.nTaskCapacity, desc.pfnCancelTask, desc.pTaskUser ) != SIREditorServiceResult::Ok ) {
		shutdown();
		return SIREditorServiceResult::InvalidArgument;
	}
	if ( desc.bEnablePersistence ) {
		if ( m_Workspaces.initialize( desc.workspace ) != SIREditorPersistenceResult::Ok ||
			 m_Session.initialize( desc.session ) != SIREditorPersistenceResult::Ok ) {
			shutdown();
			return SIREditorServiceResult::InvalidArgument;
		}
		m_bPersistenceInitialized = true;
	}
	if ( desc.bEnableAssetAudit ) {
		if ( m_AssetAudit.initialize( desc.assetAudit ) != SIREditorAssetAuditResult::Ok ) {
			shutdown();
			return SIREditorServiceResult::InvalidArgument;
		}
		m_bAssetAuditInitialized = true;
	}
	if ( desc.bEnableDocumentManager ) {
		if ( m_DocumentManager.initialize( desc.documentManager ) != SIREditorPersistenceResult::Ok ) {
			shutdown();
			return SIREditorServiceResult::InvalidArgument;
		}
		m_bDocumentManagerInitialized = true;
	}
	if ( desc.bEnableRecoveryStore ) {
		if ( m_RecoveryStore.initialize( desc.recoveryStore ) != SIREditorPersistenceResult::Ok ) {
			shutdown();
			return SIREditorServiceResult::InvalidArgument;
		}
		m_bRecoveryStoreInitialized = true;
	}
	if ( desc.bEnableClipboard ) {
		if ( m_Clipboard.initialize( desc.clipboard ) != SIREditorPersistenceResult::Ok ) {
			shutdown();
			return SIREditorServiceResult::InvalidArgument;
		}
		m_bClipboardInitialized = true;
	}
	if ( desc.bEnableHistory ) {
		if ( m_History.initialize( desc.history ) != SIREditorPersistenceResult::Ok ) {
			shutdown();
			return SIREditorServiceResult::InvalidArgument;
		}
		m_bHistoryInitialized = true;
	}
	m_nNextActionSequence = 1;
	m_bInitialized = true;
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorServices::beginFrame( const SIREditorActionContext& context ) noexcept
{
	if ( !m_bInitialized || m_bInFrame ) {
		return SIREditorServiceResult::InvalidState;
	}
	if ( context.nProjectEpoch != m_Commands.getProjectEpoch() || ( context.nSelectedCount != 0 && context.pSelected == nullptr ) ) {
		return SIREditorServiceResult::Stale;
	}
	m_FrameContext = context;
	m_bInFrame = true;
	return SIREditorServiceResult::Ok;
}

void SIREditorServices::endFrame( void ) noexcept
{
	m_bInFrame = false;
	m_FrameContext = {};
}

uint64_t SIREditorServices::nextActionSequence( void ) noexcept
{
	if ( !m_bInitialized || m_nNextActionSequence == 0 ) {
		return 0;
	}
	return m_nNextActionSequence++;
}

void SIREditorServices::shutdown( void ) noexcept
{
	m_History.shutdown();
	m_bHistoryInitialized = false;
	m_Clipboard.shutdown();
	m_bClipboardInitialized = false;
	m_RecoveryStore.shutdown();
	m_bRecoveryStoreInitialized = false;
	m_DocumentManager.shutdown();
	m_bDocumentManagerInitialized = false;
	m_AssetAudit.shutdown();
	m_bAssetAuditInitialized = false;
	m_Session.shutdown();
	m_Workspaces.shutdown();
	m_bPersistenceInitialized = false;
	m_Tasks.shutdown();
	m_Notifications.shutdown();
	m_Selection.shutdown();
	m_Search.shutdown();
	m_Shortcuts.shutdown();
	m_Commands.shutdown();
	m_FrameContext = {};
	m_bInFrame = false;
	m_bInitialized = false;
	m_nNextActionSequence = 1;
}

bool SIREditorServices::isInitialized( void ) const noexcept
{
	return m_bInitialized;
}

bool SIREditorServices::isPersistenceInitialized( void ) const noexcept
{
	return m_bInitialized && m_bPersistenceInitialized;
}

bool SIREditorServices::isAssetAuditInitialized( void ) const noexcept
{
	return m_bInitialized && m_bAssetAuditInitialized;
}

bool SIREditorServices::isDocumentManagerInitialized( void ) const noexcept
{
	return m_bInitialized && m_bDocumentManagerInitialized;
}

bool SIREditorServices::isRecoveryStoreInitialized( void ) const noexcept
{
	return m_bInitialized && m_bRecoveryStoreInitialized;
}

bool SIREditorServices::isClipboardInitialized( void ) const noexcept
{
	return m_bInitialized && m_bClipboardInitialized;
}

bool SIREditorServices::isHistoryInitialized( void ) const noexcept
{
	return m_bInitialized && m_bHistoryInitialized;
}

const SIREditorActionContext *SIREditorServices::getFrameContext( void ) const noexcept
{
	return m_bInFrame ? &m_FrameContext : nullptr;
}

SIREditorCommandRegistry& SIREditorServices::getCommands( void ) noexcept
{
	return m_Commands;
}

SIREditorShortcutManager& SIREditorServices::getShortcuts( void ) noexcept
{
	return m_Shortcuts;
}

SIREditorSearchService& SIREditorServices::getSearch( void ) noexcept
{
	return m_Search;
}

SIREditorSelection& SIREditorServices::getSelection( void ) noexcept
{
	return m_Selection;
}

SIREditorNotificationCenter& SIREditorServices::getNotifications( void ) noexcept
{
	return m_Notifications;
}

SIREditorTaskMonitor& SIREditorServices::getTasks( void ) noexcept
{
	return m_Tasks;
}

SIREditorWorkspaceManager& SIREditorServices::getWorkspaces( void ) noexcept
{
	return m_Workspaces;
}

SIREditorSessionStore& SIREditorServices::getSession( void ) noexcept
{
	return m_Session;
}

SIREditorAssetAuditService& SIREditorServices::getAssetAudit( void ) noexcept
{
	return m_AssetAudit;
}

SIREditorDocumentManager& SIREditorServices::getDocumentManager( void ) noexcept
{
	return m_DocumentManager;
}

SIREditorRecoveryStore& SIREditorServices::getRecoveryStore( void ) noexcept
{
	return m_RecoveryStore;
}

SIREditorClipboard& SIREditorServices::getClipboard( void ) noexcept
{
	return m_Clipboard;
}

SIREditorHistory& SIREditorServices::getHistory( void ) noexcept
{
	return m_History;
}
