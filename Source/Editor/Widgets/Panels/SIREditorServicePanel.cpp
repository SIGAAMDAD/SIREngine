#include "SIREditorServicePanel.h"

SIREditorServicePanel::SIREditorServicePanel( const char *pszTitle, SIREditorControlKind eKind ) noexcept
	: SIREditorPanel( pszTitle ),
	  m_eKind( eKind ),
	  m_State{}
{
}

SIREditorControlKind SIREditorServicePanel::getControlKind( void ) const noexcept
{
	return m_eKind;
}

void SIREditorServicePanel::drawContents( SIREditorUIFrame& frame ) noexcept
{
	if ( frame.pfnDrawControl != nullptr ) {
		frame.pfnDrawControl( static_cast<uint32_t>( m_eKind ), 0, getKey(), nullptr, &m_State, frame.pContext );
	}
}
