/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorMessageDialog.h"
#include <Editor/Widgets/Core/SIREditorWidgetTree.h>

void SIREditorMessageDialog::onDraw( SIREditorUIFrame& frame ) noexcept
{
	if ( frame.pfnDrawControl != nullptr && isOpen() ) {
		SIREditorControlState state{};
		frame.pfnDrawControl( static_cast<uint32_t>( SIREditorControlKind::MessageDialog ), 0, getKey(), nullptr, &state, frame.pContext );
	}
	SIREditorScopeWidget::onDraw( frame );
}

SIREditorMessageDialog::SIREditorMessageDialog( void ) noexcept
	: SIREditorDialog()
{
}
