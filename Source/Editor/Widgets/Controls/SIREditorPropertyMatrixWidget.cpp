#include "SIREditorPropertyMatrixWidget.h"

SIREditorPropertyMatrixWidget::SIREditorPropertyMatrixWidget( const char *pszLabel, const SIREditorWidgetDescriptor *pDescriptor ) noexcept
	: SIREditorBoundWidget( SIREditorControlKind::PropertyMatrix, 0, pszLabel, pDescriptor )
{
}
