/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorNotificationCenter.h"
#include <string.h>

static bool sirEditorNoticeCopy( char *pszDst, size_t nCapacity, const char *pszSrc ) noexcept
{
	if ( pszSrc == nullptr ) {
		if ( nCapacity != 0 ) {
			pszDst[0] = '\0';
		}
		return true;
	}
	const size_t nLength = strlen( pszSrc );
	if ( nLength >= nCapacity ) {
		return false;
	}
	memcpy( pszDst, pszSrc, nLength + 1 );
	return true;
}

SIREditorNotificationCenter::SIREditorNotificationCenter( void ) noexcept
	: m_pRecords( nullptr ),
	  m_nCapacity( 0 ),
	  m_nCount( 0 ),
	  m_nNextId( 1 ),
	  m_pCommands( nullptr ),
	  m_OwnerThread()
{
}

SIREditorServiceResult SIREditorNotificationCenter::initialize(
	SIREditorNotification *pRecords,
	uint32_t nCapacity,
	SIREditorCommandRegistry *pCommands
) noexcept
{
	if ( m_pRecords != nullptr || pRecords == nullptr || nCapacity == 0 || ( pCommands != nullptr && pCommands->getRecords() == nullptr ) ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	m_pRecords = pRecords;
	m_nCapacity = nCapacity;
	m_nCount = 0;
	m_nNextId = 1;
	m_pCommands = pCommands;
	m_OwnerThread = std::this_thread::get_id();
	memset( pRecords, 0, sizeof( *pRecords ) * nCapacity );
	return SIREditorServiceResult::Ok;
}

void SIREditorNotificationCenter::shutdown( void ) noexcept
{
	if ( m_pRecords != nullptr && m_nCapacity != 0 ) {
		memset( m_pRecords, 0, sizeof( *m_pRecords ) * m_nCapacity );
	}
	m_pRecords = nullptr;
	m_nCapacity = 0;
	m_nCount = 0;
	m_nNextId = 1;
	m_pCommands = nullptr;
	m_OwnerThread = std::thread::id();
}

SIREditorServiceResult SIREditorNotificationCenter::publish(
	uint64_t nFrame,
	uint32_t nSeverity,
	const char *pszText,
	const char *pszActionA,
	const char *pszActionB,
	uint64_t *pOutId
) noexcept
{
	if ( m_pRecords == nullptr || pszText == nullptr || pOutId == nullptr ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	if ( std::this_thread::get_id() != m_OwnerThread ) {
		return SIREditorServiceResult::Forbidden;
	}
	uint32_t nSlot = m_nCapacity;
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		if ( !m_pRecords[i].bOccupied ) {
			nSlot = i;
			break;
		}
	}
	if ( nSlot == m_nCapacity ) {
		return SIREditorServiceResult::CapacityExceeded;
	}
	if ( pszActionB != nullptr && pszActionA == nullptr ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	if ( m_nNextId == 0 || ( pszActionA != nullptr && m_pCommands != nullptr && m_pCommands->find( pszActionA ) == nullptr ) ||
		 ( pszActionB != nullptr && m_pCommands != nullptr && m_pCommands->find( pszActionB ) == nullptr ) ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	SIREditorNotification record = {};
	record.nId = m_nNextId++;
	record.nCreatedFrame = nFrame;
	record.nSeverity = nSeverity;
	if ( !sirEditorNoticeCopy( record.szText, sizeof( record.szText ), pszText ) ||
		 !sirEditorNoticeCopy( record.szActionKeys[0], sizeof( record.szActionKeys[0] ), pszActionA ) ||
		 !sirEditorNoticeCopy( record.szActionKeys[1], sizeof( record.szActionKeys[1] ), pszActionB ) ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	record.nActionCount = ( pszActionA != nullptr ? 1u : 0u ) + ( pszActionB != nullptr ? 1u : 0u );
	record.bOccupied = true;
	m_pRecords[nSlot] = record;
	++m_nCount;
	*pOutId = record.nId;
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorNotificationCenter::dismiss( uint64_t nId ) noexcept
{
	if ( m_pRecords == nullptr ) {
		return SIREditorServiceResult::InvalidState;
	}
	if ( std::this_thread::get_id() != m_OwnerThread ) {
		return SIREditorServiceResult::Forbidden;
	}
	SIREditorNotification *pRecord = find( nId );
	if ( pRecord == nullptr ) {
		return SIREditorServiceResult::NotFound;
	}
	pRecord->bDismissed = true;
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorNotificationCenter::invoke(
	uint64_t nId,
	uint32_t nActionIndex,
	const SIREditorActionContext& context,
	uint64_t nSequence,
	SIREditorActionReceipt& receipt
) noexcept
{
	if ( m_pRecords == nullptr ) {
		return SIREditorServiceResult::InvalidState;
	}
	if ( std::this_thread::get_id() != m_OwnerThread ) {
		return SIREditorServiceResult::Forbidden;
	}
	SIREditorNotification *pRecord = find( nId );
	if ( pRecord == nullptr || nActionIndex >= pRecord->nActionCount || m_pCommands == nullptr ) {
		return SIREditorServiceResult::NotFound;
	}
	const char *pszKey = pRecord->szActionKeys[nActionIndex];
	SIREditorActionRequest request = {};
	memcpy( request.szCommandKey, pszKey, strlen( pszKey ) + 1 );
	request.nSequence = nSequence;
	request.nProjectEpoch = context.nProjectEpoch;
	request.nExpectedRevision = context.nViewRevision;
	return m_pCommands->dispatch( request, context, receipt );
}

const SIREditorNotification *SIREditorNotificationCenter::getRecords( void ) const noexcept
{
	return m_pRecords != nullptr && std::this_thread::get_id() == m_OwnerThread ? m_pRecords : nullptr;
}

uint32_t SIREditorNotificationCenter::getCount( void ) const noexcept
{
	return m_pRecords != nullptr && std::this_thread::get_id() == m_OwnerThread ? m_nCount : 0;
}

uint32_t SIREditorNotificationCenter::getCapacity( void ) const noexcept
{
	return m_pRecords != nullptr && std::this_thread::get_id() == m_OwnerThread ? m_nCapacity : 0;
}

SIREditorNotification *SIREditorNotificationCenter::find( uint64_t nId ) noexcept
{
	if ( m_pRecords == nullptr || std::this_thread::get_id() != m_OwnerThread ) {
		return nullptr;
	}
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		if ( m_pRecords[i].bOccupied && m_pRecords[i].nId == nId ) {
			return m_pRecords + i;
		}
	}
	return nullptr;
}
