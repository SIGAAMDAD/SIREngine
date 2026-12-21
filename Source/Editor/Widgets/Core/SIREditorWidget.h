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

#ifndef __SIR_EDITOR_WIDGET_H__
#define __SIR_EDITOR_WIDGET_H__

#include <Core/SIRPCH.h>
#include <stdint.h>

struct SIREditorWidgetHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;

	static SIREditorWidgetHandle invalid( void ) noexcept;
	bool isValid( void ) const noexcept;
};

struct SIREditorUIFrame;
class SIREditorWidgetTree;

class SIREditorWidget
{
public:
	SIREditorWidget( const SIREditorWidget& ) = delete;
	SIREditorWidget( SIREditorWidget&& ) = delete;
	virtual ~SIREditorWidget( void ) noexcept = default;
	virtual void update( float fDeltaSeconds ) noexcept;
	void draw( SIREditorUIFrame& frame ) noexcept;

	SIREditorWidgetHandle getHandle( void ) const noexcept;
	uint64_t getKey( void ) const noexcept;
	bool isVisible( void ) const noexcept;
	bool isEnabled( void ) const noexcept;
	void setVisible( bool bVisible ) noexcept;
	void setEnabled( bool bEnabled ) noexcept;
	virtual bool canContainChildren( void ) const noexcept;
	virtual bool ownsWindowScope( void ) const noexcept;

protected:
	SIREditorWidget( void ) noexcept;
	bool canMutateState( void ) const noexcept;
	virtual void onDraw( SIREditorUIFrame& frame ) noexcept = 0;

private:
	friend class SIREditorWidgetTree;
	SIREditorWidgetHandle m_Handle;
	SIREditorWidgetTree *m_pOwnerTree;
	uint64_t m_nKey;
	bool m_bVisible;
	bool m_bEnabled;
};

#endif // __SIR_EDITOR_WIDGET_H__
