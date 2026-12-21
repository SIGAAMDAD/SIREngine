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

#ifndef __SIR_EDITOR_TOOLBAR_H__
#define __SIR_EDITOR_TOOLBAR_H__

#include <Editor/Widgets/Core/SIREditorScopeWidget.h>

enum class SIREditorToolbarKind : uint32_t
{
	Toolbar = 0,
	ToolbarGroup,
	WorkspaceBar,
	ViewportToolbar,
	PlaybackToolbar
};

class SIREditorToolbar final : public SIREditorScopeWidget
{
public:
	explicit SIREditorToolbar( SIREditorToolbarKind eKind = SIREditorToolbarKind::Toolbar ) noexcept;
	SIREditorToolbarKind getKind( void ) const noexcept;

private:
	SIREditorToolbarKind m_eKind;
};

#endif // __SIR_EDITOR_TOOLBAR_H__
