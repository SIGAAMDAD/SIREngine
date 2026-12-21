/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_UI_H__
#define __SIR_EDITOR_UI_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Editor/Widgets/SIREditorConcreteWidgets.h>
#include <Editor/Widgets/Core/SIREditorWidgetServices.h>
#include <Editor/Services/SIREditorServices.h>

struct SIREditorUIDesc
{
	SIREditorWidgetTreeDesc tree;
	SIREditorAnimationEntry *pAnimationEntries;
	uint32_t nAnimationCapacity;
	SIREditorThemePreset eTheme;
	float fScale;
	bool bEnableServices;
	SIREditorServicesDesc services;
};

enum class SIREditorUIResult : uint32_t
{
	Ok = 0,
	InvalidState,
	InvalidArgument,
	TreeFailure,
	AnimationFailure,
	ServiceFailure,
	ShellFailure
};

class SIREditorUI final
{
public:
	SIREditorUI( void ) noexcept;
	SIREditorUI( const SIREditorUI& ) = delete;
	SIREditorUI( SIREditorUI&& ) = delete;
	~SIREditorUI( void ) noexcept;

	SIREditorUIResult initialize( const SIREditorUIDesc& desc ) noexcept;
	SIREditorUIResult draw( SIREditorUIFrame& frame ) noexcept;
	void shutdown( void ) noexcept;
	bool isInitialized( void ) const noexcept;
	SIREditorWidgetTree& getTree( void ) noexcept;
	SIREditorShell& getShell( void ) noexcept;
	SIREditorTheme& getTheme( void ) noexcept;
	SIREditorAnimationStore& getAnimations( void ) noexcept;
	SIREditorServices& getServices( void ) noexcept;

private:
	SIREditorWidgetTree m_Tree;
	SIREditorShell m_Shell;
	SIREditorTheme m_Theme;
	SIREditorAnimationStore m_Animations;
	SIREditorServices m_Services;
	bool m_bServicesInitialized;
	bool m_bInitialized;
};

#endif // __SIR_EDITOR_UI_H__
