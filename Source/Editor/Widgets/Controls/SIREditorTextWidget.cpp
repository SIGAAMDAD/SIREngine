/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorTextWidget.h"
#include <string.h>

bool SIREditorTextWidget::setText( const char *pszText ) noexcept
{
	if ( pszText == nullptr ) {
		return false;
	}
	const size_t nLength = strlen( pszText );
	if ( nLength >= sizeof( m_szBuffer ) ) {
		return false;
	}
	memcpy( m_szBuffer, pszText, nLength + 1 );
	return true;
}

const char *SIREditorTextWidget::getText( void ) const noexcept
{
	return m_szBuffer;
}

void SIREditorTextWidget::onDraw( SIREditorUIFrame& frame ) noexcept
{
	SIREditorControlState& state = getState();
	state.pszText = m_szBuffer;
	state.nTextCapacity = static_cast<uint32_t>( sizeof( m_szBuffer ) );
	state.nSelectedIndex = static_cast<uint32_t>( m_eKind );
	SIREditorBoundWidget::onDraw( frame );
}
