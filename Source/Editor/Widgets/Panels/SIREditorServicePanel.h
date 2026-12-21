/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til
===========================================================================
*/
#ifndef __SIR_EDITOR_SERVICE_PANEL_H__
#define __SIR_EDITOR_SERVICE_PANEL_H__
#include <Core/SIRPCH.h>
// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
// clang-format on
#include <Editor/Widgets/Core/SIREditorWidgetTypes.h>
#include <Editor/Widgets/Core/SIREditorWidgetTree.h>

class SIREditorServicePanel : public SIREditorPanel
{
public:
	SIREditorControlKind getControlKind( void ) const noexcept;

protected:
	SIREditorServicePanel( const char *pszTitle, SIREditorControlKind eKind ) noexcept;
	void drawContents( SIREditorUIFrame& frame ) noexcept override;

private:
	SIREditorControlKind m_eKind;
	SIREditorControlState m_State;
};
#endif
