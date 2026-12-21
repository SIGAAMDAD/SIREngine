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

#include "SIREditorPanel.h"
#include <Editor/Widgets/Core/SIREditorWidgetFrame.h>

#include <string.h>

SIREditorPanel::SIREditorPanel( const char *pszTitle ) noexcept
	: m_szTitle{},
	  m_bOpen( true )
{
	if ( pszTitle != nullptr ) {
		const size_t nLength = strlen( pszTitle );
		const size_t nCopy = nLength < sizeof( m_szTitle ) - 1 ? nLength : sizeof( m_szTitle ) - 1;
		memcpy( m_szTitle, pszTitle, nCopy );
		m_szTitle[nCopy] = '\0';
	}
}

void SIREditorPanel::requestOpen( void ) noexcept
{
	if ( canMutateState() ) {
		m_bOpen = true;
	}
}

void SIREditorPanel::requestClose( void ) noexcept
{
	if ( canMutateState() ) {
		m_bOpen = false;
	}
}

bool SIREditorPanel::isOpen( void ) const noexcept
{
	return m_bOpen;
}

const char *SIREditorPanel::getTitle( void ) const noexcept
{
	return m_szTitle;
}

bool SIREditorPanel::ownsWindowScope( void ) const noexcept
{
	return true;
}

void SIREditorPanel::onDraw( SIREditorUIFrame& frame ) noexcept
{
	if ( !m_bOpen ) {
		return;
	}
	const bool bOwnsPanelScope = frame.pfnBeginPanel != nullptr && frame.pfnEndPanel != nullptr;
	const bool bContentsVisible = bOwnsPanelScope ? frame.pfnBeginPanel( m_szTitle, getKey(), &m_bOpen, frame.pContext ) : true;
	if ( bContentsVisible && m_bOpen ) {
		const bool bHasIdScope = frame.pfnPushId != nullptr && frame.pfnPopId != nullptr;
		if ( bHasIdScope ) {
			frame.pfnPushId( getKey(), frame.pContext );
		}
		drawContents( frame );
		if ( bHasIdScope ) {
			frame.pfnPopId( frame.pContext );
		}
	}
	if ( bOwnsPanelScope ) {
		frame.pfnEndPanel( frame.pContext );
	}
}

void SIREditorPanel::drawContents( SIREditorUIFrame& frame ) noexcept
{
	SIREditorContainerWidget::onDraw( frame );
}
