/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorShell.h"
#include <Editor/Widgets/SIREditorConcreteWidgets.h>

static SIREditorWidgetTreeResult sirEditorAddAction(
	SIREditorWidgetTree& tree,
	SIREditorWidgetHandle parent,
	uint64_t key,
	const char *pszLabel,
	SIREditorActionKind kind
) noexcept
{
	SIREditorWidgetHandle handle = SIREditorWidgetHandle::invalid();
	return tree.create<SIREditorActionWidget>( parent, key, handle, pszLabel, kind );
}

static SIREditorWidgetTreeResult sirEditorAddText(
	SIREditorWidgetTree& tree,
	SIREditorWidgetHandle parent,
	uint64_t key,
	const char *pszLabel,
	SIREditorTextKind kind
) noexcept
{
	SIREditorWidgetHandle handle = SIREditorWidgetHandle::invalid();
	return tree.create<SIREditorTextWidget>( parent, key, handle, pszLabel, kind );
}

static SIREditorWidgetTreeResult sirEditorAddCollection(
	SIREditorWidgetTree& tree,
	SIREditorWidgetHandle parent,
	uint64_t key,
	const char *pszLabel,
	SIREditorCollectionKind kind
) noexcept
{
	SIREditorWidgetHandle handle = SIREditorWidgetHandle::invalid();
	return tree.create<SIREditorCollectionWidget>( parent, key, handle, pszLabel, kind );
}

SIREditorShell::SIREditorShell( void ) noexcept
	: m_pTree( nullptr ),
	  m_Root( SIREditorWidgetHandle::invalid() ),
	  m_Viewport( SIREditorWidgetHandle::invalid() ),
	  m_Children{},
	  m_DocumentTabs( SIREditorWidgetHandle::invalid() ),
	  m_BrowserTabs( SIREditorWidgetHandle::invalid() ),
	  m_BrowserSplit( SIREditorWidgetHandle::invalid() ),
	  m_BrowserCollections( SIREditorWidgetHandle::invalid() ),
	  m_eWorkspace( SIREditorWorkspaceKind::TwoD ),
	  m_bBuilt( false )
{
	for ( uint32_t i = 0; i < 24; ++i ) {
		m_Children[i] = SIREditorWidgetHandle::invalid();
	}
}

SIREditorShell::~SIREditorShell( void ) noexcept
{
	shutdown();
}

SIREditorShellResult SIREditorShell::build( SIREditorWidgetTree& tree ) noexcept
{
	if ( m_bBuilt ) {
		return SIREditorShellResult::InvalidState;
	}
	if ( tree.getRoot().isValid() ) {
		if ( tree.getLiveCount() != 1 || tree.resolve( tree.getRoot() ) == nullptr || !tree.resolve( tree.getRoot() )->canContainChildren() ) {
			return SIREditorShellResult::InvalidState;
		}
		m_Root = tree.getRoot();
	} else {
		const SIREditorWidgetTreeResult rootResult = tree.createRoot<SIREditorRootWidget>( UINT64_C( 0x5349520000000001 ), m_Root );
		if ( rootResult != SIREditorWidgetTreeResult::Ok ) {
			return rootResult == SIREditorWidgetTreeResult::CapacityExceeded ? SIREditorShellResult::CapacityExceeded : SIREditorShellResult::TreeFailure;
		}
	}
	m_pTree = &tree;
	SIREditorWidgetHandle created[24];
	for ( uint32_t i = 0; i < 24; ++i ) {
		created[i] = SIREditorWidgetHandle::invalid();
	}
	uint32_t nCreated = 0;
	SIREditorWidgetTreeResult result = tree.create<SIREditorMenuBar>( m_Root, UINT64_C( 0x5349520000000002 ), created[nCreated] );
	if ( result == SIREditorWidgetTreeResult::Ok ) {
		++nCreated;
	}
	if ( result == SIREditorWidgetTreeResult::Ok ) {
		result = tree.create<SIREditorToolbar>( m_Root, UINT64_C( 0x5349520000000003 ), created[nCreated] );
		if ( result == SIREditorWidgetTreeResult::Ok ) {
			++nCreated;
		}
	}
	if ( result == SIREditorWidgetTreeResult::Ok ) {
		result = tree.create<SIREditorDockspaceWidget>( m_Root, UINT64_C( 0x5349520000000004 ), created[nCreated] );
		if ( result == SIREditorWidgetTreeResult::Ok ) {
			++nCreated;
		}
	}
	if ( result == SIREditorWidgetTreeResult::Ok ) {
		result = tree.create<SIREditorSceneTreePanel>( m_Root, UINT64_C( 0x5349520000000005 ), created[nCreated] );
		if ( result == SIREditorWidgetTreeResult::Ok ) {
			++nCreated;
		}
	}
	if ( result == SIREditorWidgetTreeResult::Ok ) {
		result = tree.create<SIREditorContentBrowserPanel>( m_Root, UINT64_C( 0x5349520000000006 ), created[nCreated] );
		if ( result == SIREditorWidgetTreeResult::Ok ) {
			++nCreated;
		}
	}
	if ( result == SIREditorWidgetTreeResult::Ok ) {
		result = tree.create<SIREditorViewportPanel>( m_Root, UINT64_C( 0x5349520000000007 ), created[nCreated] );
		if ( result == SIREditorWidgetTreeResult::Ok ) {
			m_Viewport = created[nCreated];
			++nCreated;
		}
	}
	if ( result == SIREditorWidgetTreeResult::Ok ) {
		result = tree.create<SIREditorInspectorPanel>( m_Root, UINT64_C( 0x5349520000000008 ), created[nCreated] );
		if ( result == SIREditorWidgetTreeResult::Ok ) {
			++nCreated;
		}
	}
	if ( result == SIREditorWidgetTreeResult::Ok ) {
		result = tree.create<SIREditorBottomPanel>( m_Root, UINT64_C( 0x5349520000000009 ), created[nCreated] );
		if ( result == SIREditorWidgetTreeResult::Ok ) {
			++nCreated;
		}
	}
	if ( result == SIREditorWidgetTreeResult::Ok ) {
		result = tree.create<SIREditorStatusBar>( m_Root, UINT64_C( 0x534952000000000A ), created[nCreated] );
		if ( result == SIREditorWidgetTreeResult::Ok ) {
			++nCreated;
		}
	}
	if ( result == SIREditorWidgetTreeResult::Ok ) {
		result = tree.create<SIREditorLayoutWidget>( m_Root, UINT64_C( 0x534952000000000B ), created[nCreated], SIREditorLayoutKind::Vertical, 1 );
		if ( result == SIREditorWidgetTreeResult::Ok ) {
			++nCreated;
		}
	}
	if ( result == SIREditorWidgetTreeResult::Ok ) {
		result = tree.create<SIREditorSearchResultsPanel>( m_Root, UINT64_C( 0x534952000000000C ), created[nCreated] );
		if ( result == SIREditorWidgetTreeResult::Ok ) {
			++nCreated;
		}
	}
	if ( result == SIREditorWidgetTreeResult::Ok ) {
		result = tree.create<SIREditorUndoHistoryPanel>( m_Root, UINT64_C( 0x534952000000000D ), created[nCreated] );
		if ( result == SIREditorWidgetTreeResult::Ok ) {
			++nCreated;
		}
	}
	if ( result == SIREditorWidgetTreeResult::Ok ) {
		result = tree.create<SIREditorNotificationPanel>( m_Root, UINT64_C( 0x534952000000000E ), created[nCreated] );
		if ( result == SIREditorWidgetTreeResult::Ok ) {
			++nCreated;
		}
	}
	if ( result == SIREditorWidgetTreeResult::Ok ) {
		result = tree.create<SIREditorTaskMonitorPanel>( m_Root, UINT64_C( 0x534952000000000F ), created[nCreated] );
		if ( result == SIREditorWidgetTreeResult::Ok ) {
			++nCreated;
		}
	}
	if ( result == SIREditorWidgetTreeResult::Ok ) {
		result = tree.create<SIREditorAssetAuditPanel>( m_Root, UINT64_C( 0x5349520000000010 ), created[nCreated] );
		if ( result == SIREditorWidgetTreeResult::Ok ) {
			++nCreated;
		}
	}
	if ( result == SIREditorWidgetTreeResult::Ok ) {
		result = tree.create<SIREditorSystemInspectorPanel>( m_Root, UINT64_C( 0x5349520000000011 ), created[nCreated] );
		if ( result == SIREditorWidgetTreeResult::Ok ) {
			++nCreated;
		}
	}
	if ( result == SIREditorWidgetTreeResult::Ok ) {
		result = tree.create<SIREditorDocumentTabsWidget>( m_Root, UINT64_C( 0x5349520000000012 ), created[nCreated] );
		if ( result == SIREditorWidgetTreeResult::Ok ) {
			m_DocumentTabs = created[nCreated];
			++nCreated;
		}
	}
	if ( result != SIREditorWidgetTreeResult::Ok ) {
		while ( nCreated > 0 ) {
			--nCreated;
			tree.destroySubtree( created[nCreated] );
		}
		m_pTree = nullptr;
		m_Root = SIREditorWidgetHandle::invalid();
		m_Viewport = SIREditorWidgetHandle::invalid();
		return result == SIREditorWidgetTreeResult::CapacityExceeded ? SIREditorShellResult::CapacityExceeded : SIREditorShellResult::TreeFailure;
	}
	for ( uint32_t i = 0; i < nCreated; ++i ) {
		m_Children[i] = created[i];
	}
	SIREditorWidgetTreeResult nested = SIREditorWidgetTreeResult::Ok;
	SIREditorWidgetHandle menuHandles[5];
	for ( uint32_t i = 0; i < 5; ++i ) {
		menuHandles[i] = SIREditorWidgetHandle::invalid();
	}
	static const char *const menuNames[] = { "Scene", "Project", "Debug", "Editor", "Help" };
	for ( uint32_t i = 0; i < 5 && nested == SIREditorWidgetTreeResult::Ok; ++i ) {
		nested =
			tree.create<SIREditorLayoutWidget>( m_Children[0], UINT64_C( 0x5349520010000000 ) + i, menuHandles[i], SIREditorLayoutKind::Menu, 1, menuNames[i] );
	}
	static const char *const menuItems[14] = { "New Scene",
		"Open Scene",
		"Save Scene",
		"Save Scene As",
		"Close Scene",
		"Project Settings",
		"Import Assets",
		"Quit",
		"Debugger",
		"Profiler",
		"Editor Settings",
		"Theme Editor",
		"Reset Layout",
		"About" };
	const uint32_t menuItemCounts[5] = { 5, 3, 2, 3, 1 };
	uint32_t nMenuItem = 0;
	for ( uint32_t iMenu = 0; iMenu < 5 && nested == SIREditorWidgetTreeResult::Ok; ++iMenu ) {
		for ( uint32_t iItem = 0; iItem < menuItemCounts[iMenu] && nested == SIREditorWidgetTreeResult::Ok; ++iItem ) {
			nested =
				sirEditorAddAction( tree, menuHandles[iMenu], UINT64_C( 0x5349520011000000 ) + nMenuItem, menuItems[nMenuItem], SIREditorActionKind::MenuItem );
			++nMenuItem;
		}
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle help = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorHelpWidget>( menuHandles[4], UINT64_C( 0x5349520011000010 ), help );
	}
	static const char *const workspaceNames[] = { "2D", "3D", "Script", "Assets", "Play", "Pause", "Stop" };
	for ( uint32_t i = 0; i < 7 && nested == SIREditorWidgetTreeResult::Ok; ++i ) {
		nested = sirEditorAddAction(
			tree,
			m_Children[1],
			UINT64_C( 0x5349520020000000 ) + i,
			workspaceNames[i],
			i < 4 ? SIREditorActionKind::SegmentedControl : SIREditorActionKind::PlaybackButton
		);
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle palette = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorCommandPalette>( m_Children[1], UINT64_C( 0x5349520020000010 ), palette );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		nested = sirEditorAddText( tree, m_Children[3], UINT64_C( 0x5349520030000001 ), "Search scene", SIREditorTextKind::SearchField );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle sceneTree = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorSceneTreeWidget>( m_Children[3], UINT64_C( 0x5349520030000002 ), sceneTree );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle documentsPage = SIREditorWidgetHandle::invalid();
		nested =
			tree.create<SIREditorLayoutWidget>( m_DocumentTabs, UINT64_C( 0x5349520012000001 ), documentsPage, SIREditorLayoutKind::TabPage, 1, "Documents" );
		if ( nested == SIREditorWidgetTreeResult::Ok ) {
			SIREditorWidgetHandle unavailable = SIREditorWidgetHandle::invalid();
			nested = tree.create<SIREditorDisplayWidget>(
				documentsPage, UINT64_C( 0x5349520012000002 ), unavailable, "Document service unavailable", SIREditorDisplayKind::StatusIndicator, nullptr
			);
		}
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		nested = tree.create<SIREditorBrowserTabsWidget>( m_Children[4], UINT64_C( 0x5349520040000010 ), m_BrowserTabs );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		nested = sirEditorAddAction( tree, m_Children[4], UINT64_C( 0x5349520040000001 ), "Back", SIREditorActionKind::HistoryButton );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		nested = sirEditorAddAction( tree, m_Children[4], UINT64_C( 0x5349520040000002 ), "Forward", SIREditorActionKind::HistoryButton );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		nested = sirEditorAddAction( tree, m_Children[4], UINT64_C( 0x5349520040000003 ), "Refresh", SIREditorActionKind::Button );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle breadcrumb = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorBreadcrumbWidget>( m_Children[4], UINT64_C( 0x5349520040000004 ), breadcrumb );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		nested = sirEditorAddText( tree, m_Children[4], UINT64_C( 0x5349520040000005 ), "Filter assets", SIREditorTextKind::SearchField );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle rename = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorBulkRenameDialog>( m_Children[4], UINT64_C( 0x5349520040000013 ), rename );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		nested = tree.create<SIREditorBrowserSplitWidget>( m_Children[4], UINT64_C( 0x5349520040000011 ), m_BrowserSplit );
	}
	SIREditorWidgetHandle browserLeft = SIREditorWidgetHandle::invalid();
	SIREditorWidgetHandle browserRight = SIREditorWidgetHandle::invalid();
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		nested =
			tree.create<SIREditorLayoutWidget>( m_BrowserSplit, UINT64_C( 0x5349520041000001 ), browserLeft, SIREditorLayoutKind::Vertical, 1, "Locations" );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		nested = tree.create<SIREditorLayoutWidget>( m_BrowserSplit, UINT64_C( 0x5349520041000002 ), browserRight, SIREditorLayoutKind::Vertical, 1, "Items" );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		static_cast<SIREditorBrowserSplitWidget *>( tree.resolve( m_BrowserSplit ) )->setPanes( browserLeft, browserRight );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		nested = tree.create<SIREditorBrowserCollectionsWidget>( browserLeft, UINT64_C( 0x5349520040000012 ), m_BrowserCollections );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle pins = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorPinnedLocationsWidget>( browserLeft, UINT64_C( 0x5349520040000008 ), pins );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle folders = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorFolderTreeWidget>( browserLeft, UINT64_C( 0x5349520040000007 ), folders );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle items = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorContentItemsWidget>( browserRight, UINT64_C( 0x5349520040000009 ), items );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		nested = sirEditorAddAction( tree, m_Children[5], UINT64_C( 0x5349520050000001 ), "Select", SIREditorActionKind::ToggleButton );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		nested = sirEditorAddAction( tree, m_Children[5], UINT64_C( 0x5349520050000002 ), "Translate", SIREditorActionKind::RadioButton );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		nested = sirEditorAddAction( tree, m_Children[5], UINT64_C( 0x5349520050000003 ), "Rotate", SIREditorActionKind::RadioButton );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		nested = sirEditorAddAction( tree, m_Children[5], UINT64_C( 0x5349520050000004 ), "Scale", SIREditorActionKind::RadioButton );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle matrix = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorPropertyMatrixWidget>( m_Children[6], UINT64_C( 0x5349520060000002 ), matrix );
	}
	SIREditorWidgetHandle bottomTabs = SIREditorWidgetHandle::invalid();
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		nested = tree.create<SIREditorLayoutWidget>( m_Children[7], UINT64_C( 0x5349520070000010 ), bottomTabs, SIREditorLayoutKind::TabBar, 1, "Bottom tabs" );
	}
	SIREditorWidgetHandle bottomPages[5]{};
	static const char *const bottomTabNames[5] = { "Output", "Debugger", "Animation", "Audio", "Profiler" };
	for ( uint32_t i = 0; i < 5 && nested == SIREditorWidgetTreeResult::Ok; ++i ) {
		nested = tree.create<SIREditorLayoutWidget>(
			bottomTabs, UINT64_C( 0x5349520071000000 ) + i, bottomPages[i], SIREditorLayoutKind::TabPage, 1, bottomTabNames[i]
		);
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle log = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorLogWidget>( bottomPages[0], UINT64_C( 0x5349520072000001 ), log, "Output log", SIREditorLogKind::LogViewer, nullptr );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle stack = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorCodeWidget>( bottomPages[1], UINT64_C( 0x5349520073000001 ), stack, "Call stack", SIREditorCodeKind::CallStack, nullptr );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle variables = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorDisplayWidget>(
			bottomPages[1], UINT64_C( 0x5349520073000002 ), variables, "Debugger variables provider unavailable", SIREditorDisplayKind::Label, nullptr
		);
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle timeline = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorTimelineWidget>(
			bottomPages[2], UINT64_C( 0x5349520074000001 ), timeline, "Animation timeline", SIREditorTimelineKind::Sequencer, nullptr
		);
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle waveform = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorPlotWidget>( bottomPages[3], UINT64_C( 0x5349520075000001 ), waveform, "Waveform", SIREditorPlotKind::Waveform, nullptr );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle fader = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorValueWidget>( bottomPages[3], UINT64_C( 0x5349520075000002 ), fader, "Fader", SIREditorValueKind::Fader, nullptr );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle frameTime = SIREditorWidgetHandle::invalid();
		nested =
			tree.create<SIREditorPlotWidget>( bottomPages[4], UINT64_C( 0x5349520076000001 ), frameTime, "Frame time", SIREditorPlotKind::FrameTime, nullptr );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle memory = SIREditorWidgetHandle::invalid();
		nested =
			tree.create<SIREditorPlotWidget>( bottomPages[4], UINT64_C( 0x5349520076000002 ), memory, "Memory usage", SIREditorPlotKind::MemoryUsage, nullptr );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle threads = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorPlotWidget>(
			bottomPages[4], UINT64_C( 0x5349520076000003 ), threads, "Thread timeline", SIREditorPlotKind::ThreadTimeline, nullptr
		);
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle display = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorDisplayWidget>(
			m_Children[8], UINT64_C( 0x5349520080000001 ), display, "No project open", SIREditorDisplayKind::StatusIndicator, nullptr
		);
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle settings = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorSettingsDialog>( m_Children[9], UINT64_C( 0x5349520090000001 ), settings );
		if ( nested == SIREditorWidgetTreeResult::Ok ) {
			SIREditorWidgetHandle shortcuts = SIREditorWidgetHandle::invalid();
			nested = tree.create<SIREditorShortcutSettingsWidget>( settings, UINT64_C( 0x5349520091000001 ), shortcuts );
		}
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle picker = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorPickerDialog>( m_Children[9], UINT64_C( 0x5349520090000002 ), picker );
	}
	if ( nested == SIREditorWidgetTreeResult::Ok ) {
		SIREditorWidgetHandle message = SIREditorWidgetHandle::invalid();
		nested = tree.create<SIREditorMessageDialog>( m_Children[9], UINT64_C( 0x5349520090000003 ), message );
	}
	if ( nested != SIREditorWidgetTreeResult::Ok ) {
		for ( uint32_t i = nCreated; i > 0; --i ) {
			if ( tree.resolve( m_Children[i - 1] ) != nullptr ) {
				tree.destroySubtree( m_Children[i - 1] );
			}
			m_Children[i - 1] = SIREditorWidgetHandle::invalid();
		}
		m_pTree = nullptr;
		m_Root = SIREditorWidgetHandle::invalid();
		m_Viewport = SIREditorWidgetHandle::invalid();
		m_DocumentTabs = m_BrowserTabs = m_BrowserSplit = m_BrowserCollections = SIREditorWidgetHandle::invalid();
		return nested == SIREditorWidgetTreeResult::CapacityExceeded ? SIREditorShellResult::CapacityExceeded : SIREditorShellResult::TreeFailure;
	}
	m_bBuilt = true;
	return SIREditorShellResult::Ok;
}

SIREditorShellResult SIREditorShell::applyWorkspace( SIREditorWorkspaceKind kind ) noexcept
{
	if ( !m_bBuilt || m_pTree == nullptr || kind > SIREditorWorkspaceKind::Assets ) {
		return SIREditorShellResult::InvalidState;
	}
	SIREditorViewportPanel *pViewport = static_cast<SIREditorViewportPanel *>( m_pTree->resolve( m_Viewport ) );
	if ( pViewport == nullptr ) {
		return SIREditorShellResult::TreeFailure;
	}
	m_eWorkspace = kind;
	pViewport->setWorkspace( kind );
	return SIREditorShellResult::Ok;
}

SIREditorWidgetHandle SIREditorShell::getRoot( void ) const noexcept
{
	return m_Root;
}

SIREditorWidgetHandle SIREditorShell::getDocumentTabs( void ) const noexcept
{
	return m_DocumentTabs;
}

SIREditorWidgetHandle SIREditorShell::getBrowserTabs( void ) const noexcept
{
	return m_BrowserTabs;
}

SIREditorWidgetHandle SIREditorShell::getBrowserSplit( void ) const noexcept
{
	return m_BrowserSplit;
}

SIREditorWidgetHandle SIREditorShell::getBrowserCollections( void ) const noexcept
{
	return m_BrowserCollections;
}

SIREditorWorkspaceKind SIREditorShell::getWorkspace( void ) const noexcept
{
	return m_eWorkspace;
}

void SIREditorShell::shutdown( void ) noexcept
{
	if ( m_pTree != nullptr && m_bBuilt ) {
		for ( uint32_t i = 24; i > 0; --i ) {
			if ( m_Children[i - 1].isValid() && m_pTree->resolve( m_Children[i - 1] ) != nullptr ) {
				m_pTree->destroySubtree( m_Children[i - 1] );
			}
			m_Children[i - 1] = SIREditorWidgetHandle::invalid();
		}
	}
	m_pTree = nullptr;
	m_Root = SIREditorWidgetHandle::invalid();
	m_Viewport = SIREditorWidgetHandle::invalid();
	m_DocumentTabs = m_BrowserTabs = m_BrowserSplit = m_BrowserCollections = SIREditorWidgetHandle::invalid();
	m_eWorkspace = SIREditorWorkspaceKind::TwoD;
	m_bBuilt = false;
}
