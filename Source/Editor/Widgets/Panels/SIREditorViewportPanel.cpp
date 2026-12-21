/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorViewportPanel.h"
#include <Editor/Widgets/Core/SIREditorWidgetTree.h>

void SIREditorViewportPanel::setWorkspace( SIREditorWorkspaceKind kind ) noexcept
{
	m_eWorkspace = kind;
}

SIREditorWorkspaceKind SIREditorViewportPanel::getWorkspace( void ) const noexcept
{
	return m_eWorkspace;
}

void SIREditorViewportPanel::drawContents( SIREditorUIFrame& frame ) noexcept
{
	if ( frame.pfnDrawControl != nullptr ) {
		SIREditorControlState state{};
		state.nSelectedIndex = static_cast<uint32_t>( m_eWorkspace );
		frame.pfnDrawControl( static_cast<uint32_t>( SIREditorControlKind::ViewportPanel ), 0, getKey(), nullptr, &state, frame.pContext );
	}
	SIREditorContainerWidget::onDraw( frame );
}

SIREditorViewportPanel::SIREditorViewportPanel( void ) noexcept
	: SIREditorPanel( "Viewport" ),
	  m_eWorkspace( SIREditorWorkspaceKind::TwoD )
{
}
