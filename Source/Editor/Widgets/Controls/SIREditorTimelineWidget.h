/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_SIREDITORTIMELINEWIDGET_H__
#define __SIR_EDITOR_SIREDITORTIMELINEWIDGET_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Editor/Widgets/Core/SIREditorBoundWidget.h>

class SIREditorTimelineWidget final : public SIREditorBoundWidget
{
public:
	explicit SIREditorTimelineWidget(
		const char *pszLabel = "",
		SIREditorTimelineKind eKind = static_cast<SIREditorTimelineKind>( 0 ),
		const SIREditorWidgetDescriptor *pDescriptor = nullptr
	) noexcept;
};

#endif // __SIR_EDITOR_SIREDITORTIMELINEWIDGET_H__
