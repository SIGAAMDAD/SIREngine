/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_NOTIFICATION_CENTER_H__
#define __SIR_EDITOR_NOTIFICATION_CENTER_H__
#include <Core/SIRPCH.h>
// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
// clang-format on
#include "SIREditorServiceTypes.h"
#include "SIREditorCommandRegistry.h"
#include <thread>

class SIREditorNotificationCenter final
{
public:
	SIREditorNotificationCenter( void ) noexcept;
	SIREditorServiceResult initialize( SIREditorNotification *pRecords, uint32_t nCapacity, SIREditorCommandRegistry *pCommands ) noexcept;
	void shutdown( void ) noexcept;
	SIREditorServiceResult publish(
		uint64_t nFrame,
		uint32_t nSeverity,
		const char *pszText,
		const char *pszActionA,
		const char *pszActionB,
		uint64_t *pOutId
	) noexcept;
	SIREditorServiceResult dismiss( uint64_t nId ) noexcept;
	SIREditorServiceResult invoke(
		uint64_t nId,
		uint32_t nActionIndex,
		const SIREditorActionContext& context,
		uint64_t nSequence,
		SIREditorActionReceipt& receipt
	) noexcept;
	const SIREditorNotification *getRecords( void ) const noexcept;
	uint32_t getCount( void ) const noexcept;
	uint32_t getCapacity( void ) const noexcept;

private:
	SIREditorNotification *find( uint64_t nId ) noexcept;
	SIREditorNotification *m_pRecords;
	uint32_t m_nCapacity;
	uint32_t m_nCount;
	uint64_t m_nNextId;
	SIREditorCommandRegistry *m_pCommands;
	std::thread::id m_OwnerThread;
};
#endif
