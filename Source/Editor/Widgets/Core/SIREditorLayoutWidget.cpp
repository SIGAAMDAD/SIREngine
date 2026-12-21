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

#include "SIREditorLayoutWidget.h"
#include <Editor/Widgets/Core/SIREditorWidgetFrame.h>

#include <string.h>

SIREditorLayoutWidget::SIREditorLayoutWidget( uint32_t nColumns ) noexcept
	: SIREditorLayoutWidget( nColumns > 1 ? SIREditorLayoutKind::Table : SIREditorLayoutKind::Vertical, nColumns )
{
}

SIREditorLayoutWidget::SIREditorLayoutWidget( SIREditorLayoutKind eLayout, uint32_t nColumns, const char *pszLabel ) noexcept
	: SIREditorScopeWidget( SIREditorWidgetScopeKind::Layout ),
	  m_eLayout( eLayout ),
	  m_nColumns( nColumns == 0 ? 1 : nColumns ),
	  m_szLabel{}
{
	if ( pszLabel != nullptr ) {
		const size_t nLength = strlen( pszLabel );
		const size_t nCopy = nLength < sizeof( m_szLabel ) - 1 ? nLength : sizeof( m_szLabel ) - 1;
		memcpy( m_szLabel, pszLabel, nCopy );
		m_szLabel[nCopy] = '\0';
	}
}

uint32_t SIREditorLayoutWidget::getColumnCount( void ) const noexcept
{
	return m_nColumns;
}

const char *SIREditorLayoutWidget::getLabel( void ) const noexcept
{
	return m_szLabel;
}

void SIREditorLayoutWidget::onDraw( SIREditorUIFrame& frame ) noexcept
{
	if ( frame.pfnBeginLayout == nullptr || frame.pfnEndScope == nullptr ) {
		SIREditorScopeWidget::onDraw( frame );
		return;
	}
	const bool bContentsVisible = frame.pfnBeginLayout( getKey(), static_cast<uint32_t>( m_eLayout ), m_nColumns, m_szLabel, frame.pContext );
	if ( bContentsVisible ) {
		SIREditorContainerWidget::onDraw( frame );
	}
	frame.pfnEndScope( static_cast<uint32_t>( SIREditorWidgetScopeKind::Layout ), frame.pContext );
}
