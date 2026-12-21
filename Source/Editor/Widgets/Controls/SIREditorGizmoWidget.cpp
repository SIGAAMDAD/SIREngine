/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorGizmoWidget.h"
#include <Editor/Widgets/Core/SIREditorBoundWidget.h>

SIREditorGizmoWidget::SIREditorGizmoWidget( const char *pszLabel, SIREditorGizmoKind eKind, const SIREditorWidgetDescriptor *pDescriptor ) noexcept
	: SIREditorBoundWidget( SIREditorControlKind::Gizmo, static_cast<uint32_t>( eKind ), pszLabel, pDescriptor )
{
}
