#include "SIREditorDocumentTabsWidget.h"

SIREditorDocumentTabsWidget::SIREditorDocumentTabsWidget( void ) noexcept
	: SIREditorCompositeWidget( SIREditorControlKind::DocumentTabs, SIREditorLayoutKind::TabBar, "Documents" )
{
}

void SIREditorDocumentTabsWidget::onDraw( SIREditorUIFrame& frame ) noexcept
{
	if ( frame.pfnDrawControl == nullptr ) {
		SIREditorCompositeWidget::onDraw( frame );
		return;
	}
	if ( frame.pfnBeginLayout == nullptr || frame.pfnEndScope == nullptr ) {
		frame.pfnDrawControl( static_cast<uint32_t>( SIREditorControlKind::DocumentTabs ), 0, getKey(), nullptr, &getState(), frame.pContext );
		return;
	}
	const bool bVisible = frame.pfnBeginLayout( getKey(), static_cast<uint32_t>( getLayoutKind() ), 1, getLabel(), frame.pContext );
	if ( bVisible ) {
		frame.pfnDrawControl( static_cast<uint32_t>( SIREditorControlKind::DocumentTabs ), 0, getKey(), nullptr, &getState(), frame.pContext );
	}
	frame.pfnEndScope( static_cast<uint32_t>( SIREditorWidgetScopeKind::Layout ), frame.pContext );
}
