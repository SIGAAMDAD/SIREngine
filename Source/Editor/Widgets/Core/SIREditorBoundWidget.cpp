/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorBoundWidget.h"
#include <string.h>

const char *SIREditorBoundWidget::getLabel( void ) const noexcept
{
	return m_szLabel;
}

uint32_t SIREditorBoundWidget::getVariant( void ) const noexcept
{
	return m_nVariant;
}

SIREditorControlState& SIREditorBoundWidget::getState( void ) noexcept
{
	return m_State;
}

const SIREditorControlState& SIREditorBoundWidget::getState( void ) const noexcept
{
	return m_State;
}

void SIREditorBoundWidget::onDraw( SIREditorUIFrame& frame ) noexcept
{
	if ( frame.pfnDrawControl != nullptr ) {
		frame.pfnDrawControl( static_cast<uint32_t>( m_eControl ), m_nVariant, getKey(), m_pDescriptor, &m_State, frame.pContext );
	}
}

SIREditorBoundWidget::SIREditorBoundWidget(
	SIREditorControlKind eControl,
	uint32_t nVariant,
	const char *pszLabel,
	const SIREditorWidgetDescriptor *pDescriptor,
	SIREditorControlState state
) noexcept
	: m_eControl( eControl ),
	  m_szLabel{},
	  m_nVariant( nVariant ),
	  m_pDescriptor( pDescriptor ),
	  m_State( state )
{
	if ( pszLabel != nullptr ) {
		const size_t nLength = strlen( pszLabel );
		const size_t nCopy = nLength < sizeof( m_szLabel ) - 1 ? nLength : sizeof( m_szLabel ) - 1;
		memcpy( m_szLabel, pszLabel, nCopy );
		m_szLabel[nCopy] = '\0';
	}
}
