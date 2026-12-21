/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorFileSystemPanel.h"
#include <Editor/Widgets/Core/SIREditorWidgetTree.h>

void SIREditorFileSystemPanel::drawContents( SIREditorUIFrame& frame ) noexcept
{
	if ( frame.pfnDrawControl != nullptr ) {
		SIREditorControlState state{};
		frame.pfnDrawControl( static_cast<uint32_t>( SIREditorControlKind::FileSystemPanel ), 0, getKey(), nullptr, &state, frame.pContext );
	}
	SIREditorContainerWidget::onDraw( frame );
}

SIREditorFileSystemPanel::SIREditorFileSystemPanel( void ) noexcept
	: SIREditorPanel( "FileSystem" )
{
}
