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

#include <Core/Strings/Storage/SIRArenaString.h>
#include <Core/Algorithms/SIRStringOps.h>

SIRStringArena::SIRStringArena( char *pStorage, uint32_t nCapacity ) noexcept
	: m_pStorage( pStorage ),
	  m_nCapacity( pStorage == nullptr ? 0 : nCapacity )
{
}

SIRArenaString::SIRArenaString( void ) noexcept
	: SIRString( max_size(), getDefaultAllocator(), SIRStringEncoding::Raw, 64, true )
{
}

SIRArenaString::SIRArenaString( SIRStringPool& rPool ) noexcept
	: SIRArenaString()
{
	SIR_CHECK( tryBindPool( rPool ) );
}

SIRStringArena::SIRStringArena( SIRStringPool& rPool ) noexcept
	: m_pPool( &rPool )
{
	SIR_CHECK( rPool.isInitialized() && rPool.getScope() == SIRStringPoolScope::ScopedBlob );
}

uint32_t SIRStringArena::getUsedBytes( void ) const noexcept
{
	return m_pPool ? m_pPool->getStats().nDynamicTextBytes : m_nUsed;
}

bool SIRStringArena::trySave( SIRStringView view, SIRArenaString& rOutput ) noexcept
{
	if ( !m_pPool || ( rOutput.getPool() && rOutput.getPool() != m_pPool ) ) {
		return false;
	}
	SIRArenaString candidate( *m_pPool );
	return candidate.tryAssign( view ) && rOutput.tryAssign( candidate );
}

bool SIRStringArena::tryReset( void ) noexcept
{
	if ( m_pPool ) {
		return m_pPool->retireScope();
	}
	m_nUsed = 0;
	return true;
}

void SIRStringArena::reset( void ) noexcept
{
	SIR_CHECK( tryReset() );
}

bool SIRStringArena::trySaveRelative( SIRStringView view, SIROffsetString& rOutput ) noexcept
{
	// Offset records are serialization descriptors, not runtime string owners.
	if ( !m_pStorage || view.size() >= m_nCapacity - m_nUsed ) {
		return false;
	}
	if ( !SIRStringOps::copyTerminated( view, m_pStorage + m_nUsed, m_nCapacity - m_nUsed ) ) {
		return false;
	}
	rOutput = SIROffsetString( m_nUsed, view.size() );
	m_nUsed += view.size() + 1;
	return true;
}

SIRStringView SIRStringArena::getTable( void ) const noexcept
{
	return { m_pStorage, m_nUsed };
}

bool SIRStringArena::tryGenerate( uint32_t nBytes, void ( *pfnWrite )( char *, uint32_t ) noexcept, SIRArenaString& rOutput ) noexcept
{
	if ( !m_pPool || !pfnWrite || nBytes == UINT32_MAX ) {
		return false;
	}
	char szScratch[256];
	void *pScratch = szScratch;
	const SIRContainerAllocator *pAllocator = m_pPool->getStorageAllocator();
	if ( nBytes >= sizeof( szScratch ) && !SIRRawStorage::tryAllocate( pAllocator, static_cast<size_t>( nBytes ) + 1, alignof( char ), &pScratch ) ) {
		return false;
	}
	char *pText = static_cast<char *>( pScratch );
	pfnWrite( pText, nBytes );
	pText[nBytes] = '\0';
	const bool bResult = trySave( { pText, nBytes }, rOutput );
	if ( pScratch != szScratch ) {
		SIRRawStorage::deallocate( pAllocator, pScratch, static_cast<size_t>( nBytes ) + 1, alignof( char ) );
	}
	return bResult;
}

SIRStringArenaSlabSource::SIRStringArenaSlabSource( char *pStorage, uint32_t nCapacity ) noexcept
	: m_pStorage( pStorage ),
	  m_nCapacity( pStorage == nullptr ? 0 : nCapacity )
{
}

bool SIRStringArenaSlabSource::tryAcquire( uint32_t nBytes, SIRStringArenaSlab& slab ) noexcept
{
	if ( nBytes == 0 || m_pStorage == nullptr ) {
		return false;
	}
	uint32_t nUsed = m_nUsed.load( std::memory_order_relaxed );
	do {
		if ( nBytes > m_nCapacity - nUsed ) {
			return false;
		}
	} while ( !m_nUsed.compare_exchange_weak( nUsed, nUsed + nBytes, std::memory_order_relaxed, std::memory_order_relaxed ) );
	slab = { m_pStorage + nUsed, nBytes };
	return true;
}

void SIRStringArenaSlabSource::reset( void ) noexcept
{
	m_nUsed.store( 0, std::memory_order_relaxed );
}
