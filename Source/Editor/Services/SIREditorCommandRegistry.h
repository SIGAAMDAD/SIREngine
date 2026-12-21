/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_COMMAND_REGISTRY_H__
#define __SIR_EDITOR_COMMAND_REGISTRY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIREditorServiceTypes.h"
#include <thread>

class SIREditorCommandRegistry final
{
public:
	SIREditorCommandRegistry( void ) noexcept;
	SIREditorCommandRegistry( const SIREditorCommandRegistry& ) = delete;
	SIREditorCommandRegistry( SIREditorCommandRegistry&& ) = delete;
	~SIREditorCommandRegistry() noexcept;

	SIREditorServiceResult initialize( uint64_t nProjectEpoch, SIREditorCommandRecord *pRecords, uint32_t nCapacity ) noexcept;
	void shutdown( void ) noexcept;
	SIREditorServiceResult registerCommand( const SIREditorCommandDesc& desc ) noexcept;
	SIREditorServiceResult unregisterOwner( uint64_t nOwnerId ) noexcept;
	SIREditorServiceResult setAvailability( const char *pszCommandKey, bool bEnabled, const char *pszReason, bool bChecked ) noexcept;
	SIREditorServiceResult dispatch( const SIREditorActionRequest& request, const SIREditorActionContext& context, SIREditorActionReceipt& receipt ) noexcept;
	const SIREditorCommandRecord *find( const char *pszCommandKey ) const noexcept;
	const SIREditorCommandRecord *getRecords( void ) const noexcept;
	uint32_t getCount( void ) const noexcept;
	uint32_t getCapacity( void ) const noexcept;
	uint64_t getProjectEpoch( void ) const noexcept;

private:
	SIREditorCommandRecord *findMutable( const char *pszCommandKey ) noexcept;
	uint32_t findFree( void ) const noexcept;

	SIREditorCommandRecord *m_pRecords;
	uint32_t m_nCapacity;
	uint32_t m_nCount;
	uint64_t m_nProjectEpoch;
	uint64_t m_nLastSequence;
	bool m_bInitialized;
	std::thread::id m_OwnerThread;
};

#endif // __SIR_EDITOR_COMMAND_REGISTRY_H__
