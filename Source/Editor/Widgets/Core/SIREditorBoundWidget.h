/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_SIREDITORBOUNDWIDGET_H__
#define __SIR_EDITOR_SIREDITORBOUNDWIDGET_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIREditorWidgetTypes.h"

class SIREditorBoundWidget : public SIREditorWidget
{
public:
	SIREditorBoundWidget(
		SIREditorControlKind eControl,
		uint32_t nVariant,
		const char *pszLabel,
		const SIREditorWidgetDescriptor *pDescriptor,
		SIREditorControlState state = {}
	) noexcept;
	const char *getLabel( void ) const noexcept;
	uint32_t getVariant( void ) const noexcept;
	SIREditorControlState& getState( void ) noexcept;
	const SIREditorControlState& getState( void ) const noexcept;

protected:
	void onDraw( SIREditorUIFrame& frame ) noexcept override;

private:
	SIREditorControlKind m_eControl;
	char m_szLabel[96];
	uint32_t m_nVariant;
	const SIREditorWidgetDescriptor *m_pDescriptor;
	SIREditorControlState m_State;
};

#endif // __SIR_EDITOR_SIREDITORBOUNDWIDGET_H__
