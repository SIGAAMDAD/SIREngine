#include "SIREditorBrowserSplitWidget.h"

SIREditorBrowserSplitWidget::SIREditorBrowserSplitWidget( void ) noexcept
	: SIREditorCompositeWidget( SIREditorControlKind::BrowserSplit, SIREditorLayoutKind::Splitter, "Content browser split", 2 ),
	  m_LeftPane( SIREditorWidgetHandle::invalid() ),
	  m_RightPane( SIREditorWidgetHandle::invalid() )
{
}

void SIREditorBrowserSplitWidget::setPanes( SIREditorWidgetHandle left, SIREditorWidgetHandle right ) noexcept
{
	if ( !canMutateState() ) {
		return;
	}
	m_LeftPane = left;
	m_RightPane = right;
}

SIREditorWidgetHandle SIREditorBrowserSplitWidget::getLeftPane( void ) const noexcept
{
	return m_LeftPane;
}

SIREditorWidgetHandle SIREditorBrowserSplitWidget::getRightPane( void ) const noexcept
{
	return m_RightPane;
}

void SIREditorBrowserSplitWidget::onDraw( SIREditorUIFrame& frame ) noexcept
{
	if ( frame.pTree == nullptr || frame.pfnBeginLayout == nullptr || frame.pfnEndScope == nullptr || frame.pfnNextLayoutColumn == nullptr ) {
		SIREditorCompositeWidget::onDraw( frame );
		return;
	}
	const bool bVisible = frame.pfnBeginLayout( getKey(), static_cast<uint32_t>( getLayoutKind() ), 2, getLabel(), frame.pContext );
	if ( bVisible ) {
		SIREditorWidget *pLeft = frame.pTree->resolve( m_LeftPane );
		SIREditorWidget *pRight = frame.pTree->resolve( m_RightPane );
		frame.pfnNextLayoutColumn( frame.pContext );
		if ( pLeft != nullptr ) {
			pLeft->draw( frame );
		}
		frame.pfnNextLayoutColumn( frame.pContext );
		if ( pRight != nullptr ) {
			pRight->draw( frame );
		}
	}
	frame.pfnEndScope( static_cast<uint32_t>( SIREditorWidgetScopeKind::Layout ), frame.pContext );
}
