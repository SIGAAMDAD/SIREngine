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

#ifndef __SIR_EDITOR_WIDGET_FRAME_H__
#define __SIR_EDITOR_WIDGET_FRAME_H__

#include <Core/SIRPCH.h>
#include <stdint.h>

class SIREditorTheme;
class SIREditorAnimationStore;
class SIREditorServices;

class SIREditorWidgetTree;

typedef void ( *SIREditorPushWidgetIdFn )( uint64_t nKey, void *pContext ) noexcept;
typedef void ( *SIREditorPopWidgetIdFn )( void *pContext ) noexcept;
typedef void ( *SIREditorPushDisabledFn )( void *pContext ) noexcept;
typedef void ( *SIREditorPopDisabledFn )( void *pContext ) noexcept;
typedef bool ( *SIREditorBeginPanelFn )( const char *pszTitle, uint64_t nKey, bool *pOpen, void *pContext ) noexcept;
typedef void ( *SIREditorEndPanelFn )( void *pContext ) noexcept;
typedef bool ( *SIREditorBeginScopeFn )( uint64_t nKey, uint32_t nKind, void *pContext ) noexcept;
typedef void ( *SIREditorEndScopeFn )( uint32_t nKind, void *pContext ) noexcept;
typedef bool ( *SIREditorBeginLayoutFn )( uint64_t nKey, uint32_t nLayoutKind, uint32_t nColumns, const char *pszLabel, void *pContext ) noexcept;
typedef void ( *SIREditorNextLayoutColumnFn )( void *pContext ) noexcept;
// The adapter owns rendering; descriptor is borrowed and must outlive its widget. State is UI-owner storage.
typedef bool ( *SIREditorDrawControlFn )(
	uint32_t nKind,
	uint32_t nVariant,
	uint64_t nWidgetKey,
	const void *pDescriptor,
	void *pState,
	void *pContext
) noexcept;

struct SIREditorUIFrame
{
	SIREditorWidgetTree *pTree;
	float deltaSeconds;
	bool effectiveEnabled;
	void *pContext;
	SIREditorPushWidgetIdFn pfnPushId;
	SIREditorPopWidgetIdFn pfnPopId;
	SIREditorPushDisabledFn pfnPushDisabled;
	SIREditorPopDisabledFn pfnPopDisabled;
	SIREditorBeginPanelFn pfnBeginPanel;
	SIREditorEndPanelFn pfnEndPanel;
	SIREditorBeginScopeFn pfnBeginScope;
	SIREditorEndScopeFn pfnEndScope;
	SIREditorBeginLayoutFn pfnBeginLayout = nullptr;
	SIREditorDrawControlFn pfnDrawControl = nullptr;
	SIREditorNextLayoutColumnFn pfnNextLayoutColumn = nullptr;
	const SIREditorTheme *pTheme = nullptr;
	SIREditorAnimationStore *pAnimations = nullptr;
	SIREditorServices *pServices = nullptr;
};

#endif // __SIR_EDITOR_WIDGET_FRAME_H__
