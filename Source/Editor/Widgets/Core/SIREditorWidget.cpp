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

#include "SIREditorWidget.h"
#include <Editor/Widgets/Core/SIREditorWidgetTree.h>

SIREditorWidgetHandle SIREditorWidgetHandle::invalid( void ) noexcept
{
	return { UINT32_MAX, 0 };
}

bool SIREditorWidgetHandle::isValid( void ) const noexcept
{
	return nSlot != UINT32_MAX && nGeneration != 0;
}

SIREditorWidget::SIREditorWidget( void ) noexcept
	: m_Handle( SIREditorWidgetHandle::invalid() ),
	  m_pOwnerTree( nullptr ),
	  m_nKey( 0 ),
	  m_bVisible( true ),
	  m_bEnabled( true )
{
}

SIREditorWidgetHandle SIREditorWidget::getHandle( void ) const noexcept
{
	return m_Handle;
}

uint64_t SIREditorWidget::getKey( void ) const noexcept
{
	return m_nKey;
}

bool SIREditorWidget::isVisible( void ) const noexcept
{
	return m_bVisible;
}

bool SIREditorWidget::isEnabled( void ) const noexcept
{
	return m_bEnabled;
}

bool SIREditorWidget::canMutateState( void ) const noexcept
{
	return m_pOwnerTree != nullptr && m_pOwnerTree->canMutateWidget();
}

void SIREditorWidget::draw( SIREditorUIFrame& frame ) noexcept
{
	if ( !m_bVisible ) {
		return;
	}
	const bool bPreviousEnabled = frame.effectiveEnabled;
	frame.effectiveEnabled = bPreviousEnabled && m_bEnabled;
	const bool bHasIdScope = !ownsWindowScope() && frame.pfnPushId != nullptr && frame.pfnPopId != nullptr;
	const bool bHasDisabledScope = !canContainChildren() && !frame.effectiveEnabled && frame.pfnPushDisabled != nullptr && frame.pfnPopDisabled != nullptr;
	if ( bHasIdScope ) {
		frame.pfnPushId( m_nKey, frame.pContext );
	}
	if ( bHasDisabledScope ) {
		frame.pfnPushDisabled( frame.pContext );
	}
	onDraw( frame );
	if ( bHasDisabledScope ) {
		frame.pfnPopDisabled( frame.pContext );
	}
	if ( bHasIdScope ) {
		frame.pfnPopId( frame.pContext );
	}
	frame.effectiveEnabled = bPreviousEnabled;
}

void SIREditorWidget::setVisible( bool bVisible ) noexcept
{
	if ( m_pOwnerTree != nullptr && m_pOwnerTree->canMutateWidget() ) {
		m_bVisible = bVisible;
	}
}

void SIREditorWidget::setEnabled( bool bEnabled ) noexcept
{
	if ( m_pOwnerTree != nullptr && m_pOwnerTree->canMutateWidget() ) {
		m_bEnabled = bEnabled;
	}
}

bool SIREditorWidget::canContainChildren( void ) const noexcept
{
	return false;
}

bool SIREditorWidget::ownsWindowScope( void ) const noexcept
{
	return false;
}

void SIREditorWidget::update( float fDeltaSeconds ) noexcept
{
	static_cast<void>( fDeltaSeconds );
}
