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

#include "SIREditorShortcutManager.h"

#include <string.h>

static bool sirEditorIsShortcutCommandKeyValid( const SIREditorShortcutBinding& binding ) noexcept
{
	return binding.szCommandKey[0] != '\0' && memchr( binding.szCommandKey, '\0', sizeof( binding.szCommandKey ) ) != nullptr;
}

SIREditorShortcutManager::SIREditorShortcutManager( void ) noexcept
	: m_pBindings( nullptr ),
	  m_nCapacity( 0 ),
	  m_nCount( 0 ),
	  m_pCommands( nullptr ),
	  m_OwnerThread()
{
}

SIREditorServiceResult SIREditorShortcutManager::initialize(
	SIREditorShortcutBinding *pBindings,
	uint32_t nCapacity,
	SIREditorCommandRegistry *pCommands
) noexcept
{
	if ( m_pBindings != nullptr || pBindings == nullptr || nCapacity == 0 || pCommands == nullptr || pCommands->getRecords() == nullptr ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	m_pBindings = pBindings;
	m_nCapacity = nCapacity;
	m_nCount = 0;
	m_pCommands = pCommands;
	memset( pBindings, 0, sizeof( *pBindings ) * nCapacity );
	m_OwnerThread = std::this_thread::get_id();
	return SIREditorServiceResult::Ok;
}

void SIREditorShortcutManager::shutdown( void ) noexcept
{
	if ( m_pBindings != nullptr ) {
		memset( m_pBindings, 0, sizeof( *m_pBindings ) * m_nCapacity );
	}
	m_pBindings = nullptr;
	m_nCapacity = 0;
	m_nCount = 0;
	m_pCommands = nullptr;
	m_OwnerThread = std::thread::id();
}

SIREditorServiceResult SIREditorShortcutManager::bind( const SIREditorShortcutBinding& binding ) noexcept
{
	if ( m_pBindings == nullptr || m_pCommands == nullptr ) {
		return SIREditorServiceResult::InvalidState;
	}
	if ( std::this_thread::get_id() != m_OwnerThread ) {
		return SIREditorServiceResult::Forbidden;
	}
	if ( !sirEditorIsShortcutCommandKeyValid( binding ) || binding.nKey == 0 || m_pCommands->find( binding.szCommandKey ) == nullptr ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	const int32_t nExisting = findBinding( binding.nKey, binding.nModifiers, binding.eScope );
	if ( nExisting >= 0 ) {
		const SIREditorShortcutBinding& existing = m_pBindings[nExisting];
		if ( !sirEditorIsShortcutCommandKeyValid( existing ) ) {
			return SIREditorServiceResult::InvalidState;
		}
		if ( strcmp( existing.szCommandKey, binding.szCommandKey ) != 0 ) {
			return SIREditorServiceResult::Conflict;
		}
	}
	for ( uint32_t i = 0; i < m_nCount; ++i ) {
		SIREditorShortcutBinding& existing = m_pBindings[i];
		if ( existing.eScope != binding.eScope ) {
			continue;
		}
		if ( !sirEditorIsShortcutCommandKeyValid( existing ) ) {
			return SIREditorServiceResult::InvalidState;
		}
		if ( strcmp( existing.szCommandKey, binding.szCommandKey ) == 0 ) {
			existing = binding;
			return SIREditorServiceResult::Ok;
		}
	}
	if ( m_nCount >= m_nCapacity ) {
		return SIREditorServiceResult::CapacityExceeded;
	}
	m_pBindings[m_nCount++] = binding;
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorShortcutManager::unbind( const char *pszCommandKey, SIREditorCommandScope eScope ) noexcept
{
	if ( m_pBindings == nullptr || pszCommandKey == nullptr ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	if ( std::this_thread::get_id() != m_OwnerThread ) {
		return SIREditorServiceResult::Forbidden;
	}
	for ( uint32_t i = 0; i < m_nCount; ++i ) {
		const SIREditorShortcutBinding& binding = m_pBindings[i];
		if ( binding.eScope != eScope ) {
			continue;
		}
		if ( !sirEditorIsShortcutCommandKeyValid( binding ) ) {
			return SIREditorServiceResult::InvalidState;
		}
		if ( strcmp( binding.szCommandKey, pszCommandKey ) == 0 ) {
			for ( uint32_t j = i + 1; j < m_nCount; ++j ) {
				m_pBindings[j - 1] = m_pBindings[j];
			}
			memset( m_pBindings + --m_nCount, 0, sizeof( *m_pBindings ) );
			return SIREditorServiceResult::Ok;
		}
	}
	return SIREditorServiceResult::NotFound;
}

SIREditorServiceResult SIREditorShortcutManager::dispatch(
	const SIREditorKeyEvent& event,
	uint64_t nSequence,
	const SIREditorActionContext& context,
	SIREditorActionReceipt& receipt
) noexcept
{
	if ( m_pBindings == nullptr || m_pCommands == nullptr ) {
		return SIREditorServiceResult::InvalidState;
	}
	if ( std::this_thread::get_id() != m_OwnerThread ) {
		return SIREditorServiceResult::Forbidden;
	}
	if ( !event.bPressed ) {
		return SIREditorServiceResult::NotFound;
	}
	if ( event.bTextCapture ) {
		return SIREditorServiceResult::Forbidden;
	}
	SIREditorCommandScope priorities[5];
	uint32_t nPriorityCount = 0;
	if ( event.bModalCapture ) {
		priorities[nPriorityCount++] = SIREditorCommandScope::Modal;
	} else if ( event.bFocusedWidgetCapture ) {
		priorities[nPriorityCount++] = SIREditorCommandScope::FocusedWidget;
	} else if ( event.bPanelCapture ) {
		priorities[nPriorityCount++] = SIREditorCommandScope::Panel;
		priorities[nPriorityCount++] = SIREditorCommandScope::Workspace;
		priorities[nPriorityCount++] = SIREditorCommandScope::Global;
	} else {
		priorities[nPriorityCount++] = SIREditorCommandScope::Workspace;
		priorities[nPriorityCount++] = SIREditorCommandScope::Global;
	}
	for ( uint32_t i = 0; i < nPriorityCount; ++i ) {
		const int32_t nIndex = findBinding( event.nKey, event.nModifiers, priorities[i] );
		if ( nIndex < 0 ) {
			continue;
		}
		const SIREditorShortcutBinding& binding = m_pBindings[nIndex];
		if ( !sirEditorIsShortcutCommandKeyValid( binding ) ) {
			return SIREditorServiceResult::InvalidState;
		}
		if ( event.bRepeat && !binding.bRepeatable ) {
			return SIREditorServiceResult::Cancelled;
		}
		SIREditorActionRequest request = {};
		static_assert( sizeof( request.szCommandKey ) >= sizeof( binding.szCommandKey ), "Shortcut command keys must fit action requests" );
		memcpy( request.szCommandKey, binding.szCommandKey, sizeof( binding.szCommandKey ) );
		request.nSequence = nSequence;
		request.nProjectEpoch = context.nProjectEpoch;
		request.nExpectedRevision = context.nViewRevision;
		return m_pCommands->dispatch( request, context, receipt );
	}
	return SIREditorServiceResult::NotFound;
}

const SIREditorShortcutBinding *SIREditorShortcutManager::getBindings( void ) const noexcept
{
	return m_pBindings != nullptr && std::this_thread::get_id() == m_OwnerThread ? m_pBindings : nullptr;
}

uint32_t SIREditorShortcutManager::getCount( void ) const noexcept
{
	return m_pBindings != nullptr && std::this_thread::get_id() == m_OwnerThread ? m_nCount : 0;
}

int32_t SIREditorShortcutManager::findBinding( uint16_t nKey, uint16_t nModifiers, SIREditorCommandScope eScope ) const noexcept
{
	if ( m_pBindings == nullptr || std::this_thread::get_id() != m_OwnerThread ) {
		return -1;
	}
	for ( uint32_t i = 0; i < m_nCount; ++i ) {
		if ( m_pBindings[i].nKey == nKey && m_pBindings[i].nModifiers == nModifiers && m_pBindings[i].eScope == eScope ) {
			return static_cast<int32_t>( i );
		}
	}
	return -1;
}
