/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorCommandPalette.h"

const char *SIREditorCommandPalette::getFilter( void ) const noexcept
{
	return m_szFilter;
}

SIREditorCommandPaletteKind SIREditorCommandPalette::getKind( void ) const noexcept
{
	return m_eKind;
}

void SIREditorCommandPalette::onDraw( SIREditorUIFrame& frame ) noexcept
{
	if ( frame.pfnDrawControl != nullptr ) {
		SIREditorControlState state{};
		state.pszText = m_szFilter;
		state.nTextCapacity = static_cast<uint32_t>( sizeof( m_szFilter ) );
		state.nSelectedIndex = m_iSelected;
		frame.pfnDrawControl(
			static_cast<uint32_t>( SIREditorControlKind::CommandPalette ), static_cast<uint32_t>( m_eKind ), getKey(), nullptr, &state, frame.pContext
		);
		m_iSelected = state.nSelectedIndex;
	}
}
