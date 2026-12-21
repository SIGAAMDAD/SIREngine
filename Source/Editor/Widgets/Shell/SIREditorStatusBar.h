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

#ifndef __SIR_EDITOR_STATUS_BAR_H__
#define __SIR_EDITOR_STATUS_BAR_H__

#include <Editor/Widgets/Core/SIREditorScopeWidget.h>

enum class SIREditorStatusBarKind : uint32_t
{
	StatusBar = 0,
	BreadcrumbStatus,
	ProgressStatus
};

class SIREditorStatusBar final : public SIREditorScopeWidget
{
public:
	explicit SIREditorStatusBar( SIREditorStatusBarKind eKind = SIREditorStatusBarKind::StatusBar ) noexcept;
	SIREditorStatusBarKind getKind( void ) const noexcept;

private:
	SIREditorStatusBarKind m_eKind;
};

#endif // __SIR_EDITOR_STATUS_BAR_H__
