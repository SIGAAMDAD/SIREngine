#include "SIREditorCompositeWidget.h"
#include <string.h>

SIREditorCompositeWidget::SIREditorCompositeWidget(
	SIREditorControlKind eControl,
	SIREditorLayoutKind eLayout,
	const char *pszLabel,
	uint32_t nColumns
) noexcept
	: m_eControl( eControl ),
	  m_eLayout( eLayout ),
	  m_nColumns( nColumns == 0 ? 1 : nColumns ),
	  m_szLabel{},
	  m_State{}
{
	if ( pszLabel != nullptr ) {
		const size_t nLength = strlen( pszLabel );
		const size_t nCopy = nLength < sizeof( m_szLabel ) - 1 ? nLength : sizeof( m_szLabel ) - 1;
		memcpy( m_szLabel, pszLabel, nCopy );
		m_szLabel[nCopy] = '\0';
	}
}

const char *SIREditorCompositeWidget::getLabel( void ) const noexcept
{
	return m_szLabel;
}

SIREditorLayoutKind SIREditorCompositeWidget::getLayoutKind( void ) const noexcept
{
	return m_eLayout;
}

SIREditorControlState& SIREditorCompositeWidget::getState( void ) noexcept
{
	return m_State;
}

void SIREditorCompositeWidget::onDraw( SIREditorUIFrame& frame ) noexcept
{
	if ( frame.pfnBeginLayout == nullptr || frame.pfnEndScope == nullptr ) {
		if ( frame.pfnDrawControl != nullptr ) {
			frame.pfnDrawControl( static_cast<uint32_t>( m_eControl ), 0, getKey(), nullptr, &m_State, frame.pContext );
		}
		SIREditorContainerWidget::onDraw( frame );
		return;
	}
	const bool bVisible = frame.pfnBeginLayout( getKey(), static_cast<uint32_t>( m_eLayout ), m_nColumns, m_szLabel, frame.pContext );
	if ( bVisible ) {
		if ( frame.pfnDrawControl != nullptr ) {
			frame.pfnDrawControl( static_cast<uint32_t>( m_eControl ), 0, getKey(), nullptr, &m_State, frame.pContext );
		}
		SIREditorContainerWidget::onDraw( frame );
	}
	frame.pfnEndScope( static_cast<uint32_t>( SIREditorWidgetScopeKind::Layout ), frame.pContext );
}
