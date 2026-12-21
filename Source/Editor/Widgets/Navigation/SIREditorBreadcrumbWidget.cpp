/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorBreadcrumbWidget.h"
#include <string.h>

bool SIREditorBreadcrumbWidget::setPath( const SIRVFSPath& path ) noexcept
{
	if ( !path.isValid() ) {
		return false;
	}
	m_Path = path;
	const SIRStringView view = path.getView();
	const uint32_t nLength = view.getSize() < sizeof( m_szPath ) - 1 ? view.getSize() : static_cast<uint32_t>( sizeof( m_szPath ) - 1 );
	memcpy( m_szPath, view.getData(), nLength );
	m_szPath[nLength] = '\0';
	return true;
}

const SIRVFSPath& SIREditorBreadcrumbWidget::getPath( void ) const noexcept
{
	return m_Path;
}

SIREditorBreadcrumbKind SIREditorBreadcrumbWidget::getKind( void ) const noexcept
{
	return m_eKind;
}

void SIREditorBreadcrumbWidget::onDraw( SIREditorUIFrame& frame ) noexcept
{
	SIREditorControlState& state = getState();
	state.pszText = m_szPath;
	SIREditorBoundWidget::onDraw( frame );
}
