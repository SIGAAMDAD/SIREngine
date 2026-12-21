/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorSelection.h"
#include <string.h>

SIREditorSelection::SIREditorSelection( void ) noexcept
	: m_pKeys( nullptr ),
	  m_pScratch( nullptr ),
	  m_nProjectEpoch( 0 ),
	  m_nCapacity( 0 ),
	  m_nCount( 0 ),
	  m_pHistory( nullptr ),
	  m_nHistoryCapacity( 0 ),
	  m_nHistoryCount( 0 ),
	  m_nHistoryCursor( 0 ),
	  m_nRevision( 0 )
{
}

SIREditorServiceResult SIREditorSelection::initialize(
	uint64_t nProjectEpoch,
	SIREditorObjectKey *pKeys,
	SIREditorObjectKey *pScratch,
	uint32_t nCapacity,
	SIREditorSelectionSnapshot *pHistory,
	uint32_t nHistoryCapacity
) noexcept
{
	if ( m_pKeys != nullptr || nProjectEpoch == 0 || pKeys == nullptr || pScratch == nullptr || nCapacity == 0 || pHistory == nullptr ||
		 nHistoryCapacity == 0 ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	for ( uint32_t i = 0; i < nHistoryCapacity; ++i ) {
		if ( pHistory[i].pKeys == nullptr || pHistory[i].nCapacity < nCapacity ) {
			return SIREditorServiceResult::InvalidArgument;
		}
	}
	m_pKeys = pKeys;
	m_pScratch = pScratch;
	m_nProjectEpoch = nProjectEpoch;
	m_nCapacity = nCapacity;
	m_nCount = 0;
	m_pHistory = pHistory;
	m_nHistoryCapacity = nHistoryCapacity;
	m_nHistoryCount = 0;
	m_nHistoryCursor = 0;
	m_nRevision = 0;
	memset( m_pKeys, 0, sizeof( *m_pKeys ) * m_nCapacity );
	memset( m_pScratch, 0, sizeof( *m_pScratch ) * m_nCapacity );
	for ( uint32_t i = 0; i < nHistoryCapacity; ++i ) {
		m_pHistory[i].nCount = 0;
		m_pHistory[i].nRevision = 0;
		memset( m_pHistory[i].pKeys, 0, sizeof( *m_pKeys ) * m_nCapacity );
	}
	return SIREditorServiceResult::Ok;
}

void SIREditorSelection::shutdown( void ) noexcept
{
	m_pKeys = nullptr;
	m_pScratch = nullptr;
	m_nProjectEpoch = 0;
	m_nCapacity = 0;
	m_nCount = 0;
	m_pHistory = nullptr;
	m_nHistoryCapacity = 0;
	m_nHistoryCount = 0;
	m_nHistoryCursor = 0;
	m_nRevision = 0;
}

SIREditorServiceResult SIREditorSelection::select( const SIREditorObjectKey *pKeys, uint32_t nCount, SIREditorSelectionMode mode, uint64_t nRevision ) noexcept
{
	if ( m_pKeys == nullptr || ( nCount != 0 && pKeys == nullptr ) || nCount > m_nCapacity ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	uint32_t nStaged = mode == SIREditorSelectionMode::Replace ? 0 : m_nCount;
	if ( nStaged != 0 ) {
		memcpy( m_pScratch, m_pKeys, sizeof( *m_pScratch ) * nStaged );
	}
	for ( uint32_t i = 0; i < nCount; ++i ) {
		if ( pKeys[i].nProjectEpoch != m_nProjectEpoch || pKeys[i].nObjectId == 0 ) {
			return SIREditorServiceResult::Stale;
		}
		int32_t nFound = -1;
		for ( uint32_t j = 0; j < nStaged; ++j ) {
			if ( sameKey( m_pScratch[j], pKeys[i] ) ) {
				nFound = static_cast<int32_t>( j );
				break;
			}
		}
		if ( mode == SIREditorSelectionMode::Toggle && nFound >= 0 ) {
			for ( uint32_t j = static_cast<uint32_t>( nFound ) + 1; j < nStaged; ++j ) {
				m_pScratch[j - 1] = m_pScratch[j];
			}
			--nStaged;
		} else if ( nFound < 0 ) {
			if ( nStaged >= m_nCapacity ) {
				return SIREditorServiceResult::CapacityExceeded;
			}
			m_pScratch[nStaged++] = pKeys[i];
		}
	}
	if ( nStaged != m_nCount || ( nStaged != 0 && memcmp( m_pScratch, m_pKeys, sizeof( *m_pScratch ) * nStaged ) != 0 ) || nRevision != m_nRevision ) {
		memcpy( m_pKeys, m_pScratch, sizeof( *m_pKeys ) * nStaged );
		m_nCount = nStaged;
		m_nRevision = nRevision;
		saveHistory( nRevision );
	}
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorSelection::clear( uint64_t nRevision ) noexcept
{
	return select( nullptr, 0, SIREditorSelectionMode::Replace, nRevision );
}

SIREditorServiceResult SIREditorSelection::navigate( int32_t nDelta ) noexcept
{
	if ( m_pHistory == nullptr || nDelta == 0 || m_nHistoryCount == 0 ) {
		return SIREditorServiceResult::NotFound;
	}
	const int64_t nTarget = static_cast<int64_t>( m_nHistoryCursor ) + nDelta;
	if ( nTarget < 0 || nTarget >= m_nHistoryCount ) {
		return SIREditorServiceResult::NotFound;
	}
	const SIREditorSelectionSnapshot& snapshot = m_pHistory[nTarget];
	if ( snapshot.nCount > m_nCapacity ) {
		return SIREditorServiceResult::CapacityExceeded;
	}
	if ( snapshot.nCount != 0 ) {
		memcpy( m_pKeys, snapshot.pKeys, sizeof( *m_pKeys ) * snapshot.nCount );
	}
	m_nCount = snapshot.nCount;
	m_nRevision = snapshot.nRevision;
	m_nHistoryCursor = static_cast<uint32_t>( nTarget );
	return SIREditorServiceResult::Ok;
}

const SIREditorObjectKey *SIREditorSelection::view( uint32_t *pOutCount, uint64_t *pOutRevision ) const noexcept
{
	if ( pOutCount != nullptr ) {
		*pOutCount = m_nCount;
	}
	if ( pOutRevision != nullptr ) {
		*pOutRevision = m_nRevision;
	}
	return m_pKeys;
}

uint32_t SIREditorSelection::getCount( void ) const noexcept
{
	return m_nCount;
}

bool SIREditorSelection::sameKey( const SIREditorObjectKey& a, const SIREditorObjectKey& b ) const noexcept
{
	return a.nProjectEpoch == b.nProjectEpoch && a.nDocumentId == b.nDocumentId && a.nObjectId == b.nObjectId && a.nGeneration == b.nGeneration &&
		   a.nKind == b.nKind;
}

int32_t SIREditorSelection::findKey( const SIREditorObjectKey& key ) const noexcept
{
	for ( uint32_t i = 0; i < m_nCount; ++i ) {
		if ( sameKey( m_pKeys[i], key ) ) {
			return static_cast<int32_t>( i );
		}
	}
	return -1;
}

void SIREditorSelection::saveHistory( uint64_t nRevision ) noexcept
{
	if ( m_nHistoryCount != 0 && m_nHistoryCursor + 1 < m_nHistoryCount ) {
		m_nHistoryCount = m_nHistoryCursor + 1;
	}
	uint32_t nSlot = 0;
	if ( m_nHistoryCount < m_nHistoryCapacity ) {
		nSlot = m_nHistoryCount++;
	} else {
		for ( uint32_t i = 1; i < m_nHistoryCount; ++i ) {
			SIREditorSelectionSnapshot& destination = m_pHistory[i - 1];
			const SIREditorSelectionSnapshot& source = m_pHistory[i];
			if ( source.nCount != 0 ) {
				memcpy( destination.pKeys, source.pKeys, sizeof( *destination.pKeys ) * source.nCount );
			}
			destination.nCount = source.nCount;
			destination.nRevision = source.nRevision;
		}
		nSlot = m_nHistoryCount - 1;
	}
	SIREditorObjectKey *pCopy = m_pHistory[nSlot].pKeys;
	if ( pCopy == nullptr ) {
		return;
	}
	if ( m_nCount != 0 ) {
		memcpy( pCopy, m_pKeys, sizeof( *pCopy ) * m_nCount );
	}
	m_pHistory[nSlot].nCount = m_nCount;
	m_pHistory[nSlot].nRevision = nRevision;
	m_nHistoryCursor = nSlot;
}
