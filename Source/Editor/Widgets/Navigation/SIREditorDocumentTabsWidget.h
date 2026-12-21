#ifndef __SIR_EDITOR_SIREDITORDOCUMENTTABSWIDGET_H__
#define __SIR_EDITOR_SIREDITORDOCUMENTTABSWIDGET_H__
#include <Editor/Widgets/Core/SIREditorCompositeWidget.h>

class SIREditorDocumentTabsWidget final : public SIREditorCompositeWidget
{
public:
	SIREditorDocumentTabsWidget( void ) noexcept;

protected:
	void onDraw( SIREditorUIFrame& frame ) noexcept override;
};
#endif
