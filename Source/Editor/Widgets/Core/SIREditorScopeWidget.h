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

#ifndef __SIR_EDITOR_SCOPE_WIDGET_H__
#define __SIR_EDITOR_SCOPE_WIDGET_H__

#include <Editor/Widgets/Core/SIREditorContainerWidget.h>

enum class SIREditorWidgetScopeKind : uint32_t
{
	Dockspace = 0,
	MenuBar,
	WindowMenuBar,
	Toolbar,
	StatusBar,
	Dialog,
	Layout
};

class SIREditorScopeWidget : public SIREditorContainerWidget
{
public:
	bool isOpen( void ) const noexcept;
	void setOpen( bool bOpen ) noexcept;

protected:
	explicit SIREditorScopeWidget( SIREditorWidgetScopeKind eKind, bool bOpen = true ) noexcept;
	void onDraw( SIREditorUIFrame& frame ) noexcept override;

private:
	SIREditorWidgetScopeKind m_eKind;
	bool m_bOpen;
};

#endif // __SIR_EDITOR_SCOPE_WIDGET_H__
