/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til
===========================================================================
*/

/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_SHORTCUT_MANAGER_H__
#define __SIR_EDITOR_SHORTCUT_MANAGER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIREditorServiceTypes.h"
#include "SIREditorCommandRegistry.h"
#include <thread>

class SIREditorShortcutManager final
{
public:
	SIREditorShortcutManager( void ) noexcept;
	SIREditorServiceResult initialize( SIREditorShortcutBinding *pBindings, uint32_t nCapacity, SIREditorCommandRegistry *pCommands ) noexcept;
	void shutdown( void ) noexcept;
	SIREditorServiceResult bind( const SIREditorShortcutBinding& binding ) noexcept;
	SIREditorServiceResult unbind( const char *pszCommandKey, SIREditorCommandScope eScope ) noexcept;
	SIREditorServiceResult dispatch(
		const SIREditorKeyEvent& event,
		uint64_t nSequence,
		const SIREditorActionContext& context,
		SIREditorActionReceipt& receipt
	) noexcept;
	const SIREditorShortcutBinding *getBindings( void ) const noexcept;
	uint32_t getCount( void ) const noexcept;

private:
	int32_t findBinding( uint16_t nKey, uint16_t nModifiers, SIREditorCommandScope eScope ) const noexcept;
	SIREditorShortcutBinding *m_pBindings;
	uint32_t m_nCapacity;
	uint32_t m_nCount;
	SIREditorCommandRegistry *m_pCommands;
	std::thread::id m_OwnerThread;
};

#endif // __SIR_EDITOR_SHORTCUT_MANAGER_H__
