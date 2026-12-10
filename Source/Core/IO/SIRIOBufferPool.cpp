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

#include <Core/IO/SIRIOBufferPool.h>
#include <stdint.h>

SIRIOBufferPool::SIRIOBufferPool( void ) noexcept
	: m_pStorage( nullptr ),
	  m_nCapacity( 0 ),
	  m_nUsed( 0 ),
	  m_pSlots( nullptr ),
	  m_nSlotCapacity( 0 ),
	  m_nMaxAlignment( 0 ),
	  m_bInitialized( false )
{
}

SIRIOResult SIRIOBufferPool::initialize( const SIRIOBufferPoolConfig& c ) noexcept
{
	if ( m_bInitialized || c.pStorage == nullptr || c.pLeaseStorage == nullptr || c.nLeaseCapacity == 0 || c.nStorageBytes == 0 || c.nMaxAlignment == 0 )
		return SIRIOResult::InvalidArgument;
	m_pStorage = static_cast<uint8_t *>( c.pStorage );
	m_nCapacity = c.nStorageBytes;
	m_pSlots = c.pLeaseStorage;
	m_nSlotCapacity = c.nLeaseCapacity;
	m_nMaxAlignment = c.nMaxAlignment;
	for ( uint32_t i = 0; i < m_nSlotCapacity; ++i )
		m_pSlots[i] = {};
	m_bInitialized = true;
	return SIRIOResult::Ok;
}

SIRIOResult SIRIOBufferPool::acquire( uint64_t nBytes, uint32_t nAlignment, SIRIOBufferLease *pLease ) noexcept
{
	if ( !m_bInitialized || pLease == nullptr || nBytes == 0 || nAlignment == 0 || ( nAlignment & ( nAlignment - 1 ) ) != 0 || nAlignment > m_nMaxAlignment )
		return SIRIOResult::InvalidArgument;
	uint64_t nOffset = 0;
	for ( ;; ) {
		nOffset = ( nOffset + nAlignment - 1 ) & ~( static_cast<uint64_t>( nAlignment ) - 1 );
		uint64_t nNext = nOffset + nBytes;
		if ( nNext > m_nCapacity )
			break;
		bool bMoved = false;
		for ( uint32_t i = 0; i < m_nSlotCapacity; ++i )
			if ( m_pSlots[i].bytes.pData != nullptr ) {
				uint64_t nStart = static_cast<uint64_t>( m_pSlots[i].bytes.pData - m_pStorage );
				uint64_t nEnd = nStart + m_pSlots[i].bytes.nSize;
				if ( nOffset < nEnd && nStart < nNext ) {
					nOffset = nEnd;
					bMoved = true;
					break;
				}
			}
		if ( !bMoved ) {
			for ( uint32_t i = 0; i < m_nSlotCapacity; ++i )
				if ( m_pSlots[i].bytes.pData == nullptr ) {
					m_pSlots[i].handle = { i, m_pSlots[i].handle.nGeneration + 1 };
					m_pSlots[i].bytes = { m_pStorage + nOffset, nBytes };
					*pLease = m_pSlots[i];
					m_nUsed += nBytes;
					return SIRIOResult::Ok;
				}
			return SIRIOResult::OutOfCapacity;
		}
	}
	return SIRIOResult::OutOfCapacity;
}

SIRIOResult SIRIOBufferPool::release( SIRIOBufferHandle h ) noexcept
{
	if ( !m_bInitialized || h.nSlot >= m_nSlotCapacity || m_pSlots[h.nSlot].handle.nGeneration != h.nGeneration || m_pSlots[h.nSlot].bytes.pData == nullptr )
		return SIRIOResult::StaleHandle;
	m_nUsed -= m_pSlots[h.nSlot].bytes.nSize;
	m_pSlots[h.nSlot].bytes = {};
	return SIRIOResult::Ok;
}

uint64_t SIRIOBufferPool::getCapacity( void ) const noexcept
{
	return m_nCapacity;
}

uint64_t SIRIOBufferPool::getUsedBytes( void ) const noexcept
{
	return m_nUsed;
}

SIRIOResult SIRIOBufferPool::shutdown( void ) noexcept
{
	if ( !m_bInitialized )
		return SIRIOResult::Ok;
	for ( uint32_t i = 0; i < m_nSlotCapacity; ++i )
		if ( m_pSlots[i].bytes.pData != nullptr )
			return SIRIOResult::Busy;
	m_bInitialized = false;
	m_pStorage = nullptr;
	m_nCapacity = m_nUsed = 0;
	m_nMaxAlignment = 0;
	return SIRIOResult::Ok;
}
