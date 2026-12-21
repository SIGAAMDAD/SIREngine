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

#ifndef __SIR_EDITOR_LAYOUT_WIDGET_H__
#define __SIR_EDITOR_LAYOUT_WIDGET_H__

#include <Editor/Widgets/Core/SIREditorScopeWidget.h>

enum class SIREditorLayoutKind : uint32_t
{
	Vertical = 0,
	Horizontal,
	Grid,
	Flow,
	Table,
	ScrollArea,
	ChildWindow,
	Splitter,
	CollapsingSection,
	Accordion,
	GroupBox,
	TabBar,
	TabPage,
	Menu,
	ContextMenu,
	PopupHost,
	Overlay,
	PropertyRow,
	PropertyCategory
};

class SIREditorLayoutWidget final : public SIREditorScopeWidget
{
public:
	SIREditorLayoutWidget( uint32_t nColumns ) noexcept;
	SIREditorLayoutWidget( SIREditorLayoutKind eLayout, uint32_t nColumns, const char *pszLabel = "" ) noexcept;
	uint32_t getColumnCount( void ) const noexcept;
	const char *getLabel( void ) const noexcept;

protected:
	void onDraw( SIREditorUIFrame& frame ) noexcept override;

private:
	SIREditorLayoutKind m_eLayout;
	uint32_t m_nColumns;
	char m_szLabel[64];
};

#endif // __SIR_EDITOR_LAYOUT_WIDGET_H__
