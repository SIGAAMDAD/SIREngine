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

#ifndef __SIR_EDITOR_IMGUI_SHELL_H__
#define __SIR_EDITOR_IMGUI_SHELL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Editor/Widgets/SIREditorConcreteWidgets.h>
#include <Editor/Widgets/Shell/SIREditorUI.h>
#include <Editor/ContentBrowser/SIREditorContentBrowserModel.h>

struct SIREditorImGuiDomainBindings;
class SIREditorImGuiDomainPanels;

struct SIREditorDemoModel
{
	uint32_t selectedNode;
	SIREditorWorkspaceKind workspace;
	float position[3];
	bool visible;
};

enum class SIREditorImGuiShellResult : uint32_t
{
	Ok = 0,
	InvalidArgument,
	TreeFailure
};

class SIREditorImGuiShell
{
public:
	SIREditorImGuiShell( void ) noexcept;
	SIREditorImGuiShell( const SIREditorImGuiShell& ) = delete;
	SIREditorImGuiShell( SIREditorImGuiShell&& ) = delete;
	~SIREditorImGuiShell( void ) noexcept;

	SIREditorImGuiShellResult initialize(
		SIREditorUI& ui,
		SIREditorDemoModel& model,
		SIREditorContentBrowserModel *pBrowser = nullptr,
		const SIREditorImGuiDomainBindings *pDomains = nullptr
	) noexcept;
	void draw( float fDeltaSeconds ) noexcept;
	[[nodiscard]] SIREditorBrowserResult takeBrowserScanRequest( SIREditorBrowserScanRequest *pRequest ) noexcept;
	[[nodiscard]] SIREditorBrowserResult acceptBrowserListing( const SIREditorBrowserListing& listing ) noexcept;
	void shutdown( void ) noexcept;
	SIREditorDemoModel& getDemoModel( void ) noexcept;

private:
	SIREditorUI *m_pUI;
	SIREditorDemoModel *m_pModel;
	SIREditorContentBrowserModel *m_pBrowser;
	SIREditorImGuiDomainPanels *m_pDomains{};
	bool m_bDockLayoutInitialized;
	bool m_bInitialized;
};

#endif // __SIR_EDITOR_IMGUI_SHELL_H__
