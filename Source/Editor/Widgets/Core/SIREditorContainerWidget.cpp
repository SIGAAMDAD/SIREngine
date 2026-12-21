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

#include "SIREditorContainerWidget.h"
#include <Editor/Widgets/Core/SIREditorWidgetTree.h>

SIREditorContainerWidget::SIREditorContainerWidget( void ) noexcept
	: SIREditorWidget()
{
}

bool SIREditorContainerWidget::canContainChildren( void ) const noexcept
{
	return true;
}

void SIREditorContainerWidget::onDraw( SIREditorUIFrame& frame ) noexcept
{
	if ( frame.pTree != nullptr ) {
		frame.pTree->drawChildren( getHandle(), frame );
	}
}
