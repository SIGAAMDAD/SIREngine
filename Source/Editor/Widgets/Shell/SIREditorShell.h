/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_SIREDITORSHELL_H__
#define __SIR_EDITOR_SIREDITORSHELL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Editor/Widgets/Core/SIREditorWidgetTypes.h>
#include <Editor/Widgets/Core/SIREditorWidgetTree.h>

class SIREditorShell
{
public:
	SIREditorShell( void ) noexcept;
	SIREditorShell( const SIREditorShell& ) = delete;
	SIREditorShell( SIREditorShell&& ) = delete;
	~SIREditorShell( void ) noexcept;
	SIREditorShellResult build( SIREditorWidgetTree& tree ) noexcept;
	SIREditorShellResult applyWorkspace( SIREditorWorkspaceKind kind ) noexcept;
	SIREditorWidgetHandle getRoot( void ) const noexcept;
	SIREditorWidgetHandle getDocumentTabs( void ) const noexcept;
	SIREditorWidgetHandle getBrowserTabs( void ) const noexcept;
	SIREditorWidgetHandle getBrowserSplit( void ) const noexcept;
	SIREditorWidgetHandle getBrowserCollections( void ) const noexcept;
	SIREditorWorkspaceKind getWorkspace( void ) const noexcept;
	void shutdown( void ) noexcept;

private:
	SIREditorWidgetTree *m_pTree;
	SIREditorWidgetHandle m_Root;
	SIREditorWidgetHandle m_Viewport;
	SIREditorWidgetHandle m_Children[24];
	SIREditorWidgetHandle m_DocumentTabs;
	SIREditorWidgetHandle m_BrowserTabs;
	SIREditorWidgetHandle m_BrowserSplit;
	SIREditorWidgetHandle m_BrowserCollections;
	SIREditorWorkspaceKind m_eWorkspace;
	bool m_bBuilt;
};

#endif // __SIR_EDITOR_SIREDITORSHELL_H__
