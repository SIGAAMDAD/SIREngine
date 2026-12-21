/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorContentBrowserPanel.h"
#include <Editor/Widgets/Core/SIREditorWidgetTree.h>

void SIREditorContentBrowserPanel::drawContents( SIREditorUIFrame& frame ) noexcept
{
	SIREditorContainerWidget::onDraw( frame );
}

SIREditorContentBrowserPanel::SIREditorContentBrowserPanel( void ) noexcept
	: SIREditorPanel( "FileSystem" )
{
}
