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

#ifndef __SIR_EDITOR_PANEL_H__
#define __SIR_EDITOR_PANEL_H__

#include <Editor/Widgets/Core/SIREditorContainerWidget.h>

class SIREditorPanel : public SIREditorContainerWidget
{
public:
	explicit SIREditorPanel( const char *pszTitle ) noexcept;
	void requestOpen( void ) noexcept;
	void requestClose( void ) noexcept;
	bool isOpen( void ) const noexcept;
	const char *getTitle( void ) const noexcept;
	bool ownsWindowScope( void ) const noexcept override;

protected:
	void onDraw( SIREditorUIFrame& frame ) noexcept final;
	virtual void drawContents( SIREditorUIFrame& frame ) noexcept;

private:
	char m_szTitle[128];
	bool m_bOpen;
};

#endif // __SIR_EDITOR_PANEL_H__
