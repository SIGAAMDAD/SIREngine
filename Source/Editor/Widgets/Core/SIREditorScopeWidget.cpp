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

#include "SIREditorScopeWidget.h"
#include <Editor/Widgets/Core/SIREditorWidgetFrame.h>

SIREditorScopeWidget::SIREditorScopeWidget( SIREditorWidgetScopeKind eKind, bool bOpen ) noexcept
	: SIREditorContainerWidget(),
	  m_eKind( eKind ),
	  m_bOpen( bOpen )
{
}

bool SIREditorScopeWidget::isOpen( void ) const noexcept
{
	return m_bOpen;
}

void SIREditorScopeWidget::setOpen( bool bOpen ) noexcept
{
	if ( canMutateState() ) {
		m_bOpen = bOpen;
	}
}

void SIREditorScopeWidget::onDraw( SIREditorUIFrame& frame ) noexcept
{
	if ( !m_bOpen ) {
		return;
	}
	const bool bScoped = frame.pfnBeginScope != nullptr && frame.pfnEndScope != nullptr;
	const bool bContentsVisible = !bScoped || frame.pfnBeginScope( getKey(), static_cast<uint32_t>( m_eKind ), frame.pContext );
	if ( bContentsVisible ) {
		SIREditorContainerWidget::onDraw( frame );
	}
	if ( bScoped ) {
		frame.pfnEndScope( static_cast<uint32_t>( m_eKind ), frame.pContext );
	}
}
