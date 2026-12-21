/*
===========================================================================
SIREngine MPLv2 Source Code
===========================================================================
*/
#ifndef __SIR_EDITOR_SIREDITORCOMPOSITEWIDGET_H__
#define __SIR_EDITOR_SIREDITORCOMPOSITEWIDGET_H__

#include <Core/SIRPCH.h>
#include "SIREditorWidgetTypes.h"
#include "SIREditorWidgetTree.h"

class SIREditorCompositeWidget : public SIREditorContainerWidget
{
public:
	SIREditorCompositeWidget( SIREditorControlKind eControl, SIREditorLayoutKind eLayout, const char *pszLabel, uint32_t nColumns = 1 ) noexcept;
	const char *getLabel( void ) const noexcept;
	SIREditorLayoutKind getLayoutKind( void ) const noexcept;
	SIREditorControlState& getState( void ) noexcept;

protected:
	void onDraw( SIREditorUIFrame& frame ) noexcept override;

private:
	SIREditorControlKind m_eControl;
	SIREditorLayoutKind m_eLayout;
	uint32_t m_nColumns;
	char m_szLabel[96];
	SIREditorControlState m_State;
};

#endif
