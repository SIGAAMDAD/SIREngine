#ifndef __SIR_EDITOR_SIREDITORBROWSERSPLITWIDGET_H__
#define __SIR_EDITOR_SIREDITORBROWSERSPLITWIDGET_H__
#include <Editor/Widgets/Core/SIREditorCompositeWidget.h>

class SIREditorBrowserSplitWidget final : public SIREditorCompositeWidget
{
public:
	SIREditorBrowserSplitWidget( void ) noexcept;
	void setPanes( SIREditorWidgetHandle left, SIREditorWidgetHandle right ) noexcept;
	SIREditorWidgetHandle getLeftPane( void ) const noexcept;
	SIREditorWidgetHandle getRightPane( void ) const noexcept;

protected:
	void onDraw( SIREditorUIFrame& frame ) noexcept override;

private:
	SIREditorWidgetHandle m_LeftPane;
	SIREditorWidgetHandle m_RightPane;
};
#endif
