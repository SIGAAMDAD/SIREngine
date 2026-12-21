/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorPinnedLocationsWidget.h"
#include <Editor/Widgets/Core/SIREditorBoundWidget.h>

SIREditorPinnedLocationsWidget::SIREditorPinnedLocationsWidget( void ) noexcept
	: SIREditorBoundWidget( SIREditorControlKind::PinnedLocations, 0, "Pinned", nullptr )
{
}
