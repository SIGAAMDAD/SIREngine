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

#ifndef __SIRRENDER_COMMAND_LIST_H__
#define __SIRRENDER_COMMAND_LIST_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Device/SIRRenderForwardDeclarations.h"
#include "SIRRenderCommandContext.h"
#include "../Types/SIRRenderOptionalCommandTypes.h"
#include "../Types/SIRAdvancedRenderTypes.h"

class SIRRenderCommandList : public SIRRenderCommandContext
{
public:
	// Recording is CPU-only; GL records replay data and does not issue context commands.
	SIRRenderResult begin( void ) noexcept;
	SIRRenderResult end( void ) noexcept;
	// Never recycle recorded storage while submitted work is still pending.
	SIRRenderResult reset( void ) noexcept;

	SIRRenderCommandState getState( void ) const noexcept
	{
		return m_eState;
	}

protected:
	explicit SIRRenderCommandList( const SIRSharedPtr<SIRRenderDevice>& pDevice, uint32_t nProfile = UINT32_MAX ) noexcept
		: SIRRenderCommandContext( pDevice, nProfile, false )
	{
	}

	virtual SIRRenderResult beginNative( void ) noexcept = 0;
	virtual SIRRenderResult endNative( void ) noexcept = 0;
	virtual SIRRenderResult resetNative( void ) noexcept = 0;
	// Call on native recording failure that may have partially modified recorded work.
	// Native storage must remain resettable; dependency lifetimes end only on safe reset.
	void invalidateRecording( void ) noexcept;
	// Only the submission owner may call these for admission/retirement.
	// A list whose native admission cannot be ruled out must remain pending.
	// All state access is externally synchronized (including getState and reset).
	SIRRenderResult markSubmitted( void ) noexcept;
	SIRRenderResult markRetired( void ) noexcept;

private:
	friend class SIRRenderQueue;
	SIRRenderCommandState m_eState{ SIRRenderCommandState::Idle };
};

#endif // __SIRRENDER_COMMAND_LIST_H__
