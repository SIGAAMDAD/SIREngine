/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_SIREDITORVALUEWIDGET_H__
#define __SIR_EDITOR_SIREDITORVALUEWIDGET_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Editor/Widgets/Core/SIREditorBoundWidget.h>

class SIREditorValueWidget final : public SIREditorBoundWidget
{
public:
	explicit SIREditorValueWidget(
		const char *pszLabel = "",
		SIREditorValueKind eKind = static_cast<SIREditorValueKind>( 0 ),
		const SIREditorWidgetDescriptor *pDescriptor = nullptr
	) noexcept;
};

#endif // __SIR_EDITOR_SIREDITORVALUEWIDGET_H__
