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

#ifndef __SIR_EXTERNALFREEHEADERS_H__
#define __SIR_EXTERNALFREEHEADERS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Base/SIRBitOps.h>

// Opt-in external storage for free headers occupying an otherwise free OS
// page. Live headers and unaligned free headers remain in-band. The owner
// must remove a consumed header from this table before reusing its offset.
template <typename T>
class SIRExternalFreeHeaders
{
public:
	static uint64_t getRequiredMetadataBytes( uint64_t nBytes, uint64_t nPageBytes )
	{
		return nPageBytes == 0 ? 0 : nBytes / nPageBytes * sizeof( Entry );
	}

	bool enable( SIRMemorySegment *pSegment )
	{
		if ( m_pEntries != nullptr ) {
			return m_pSegment == pSegment;
		}
		const uint64_t nPage = pSegment->getPageSize();
		const uint64_t nBytes = getRequiredMetadataBytes( pSegment->getReservedBytes(), nPage );
		Entry *pEntries = static_cast<Entry *>( pSegment->getManager()->allocateRecyclableMetadata( nBytes, pSegment->getDomain() ) );
		if ( pEntries == nullptr ) {
			return false;
		}
		m_pSegment = pSegment;
		m_pEntries = pEntries;
		m_nPageBytes = nPage;
		m_nPageMask = nPage - 1;
		m_nPageShift = SIRBitOps::firstBit( nPage );
		return true;
	}

	T *get( uint64_t nOffset, T *pInBand ) const
	{
		Entry *pEntry = lookup( nOffset );
		return pEntry != nullptr && pEntry->bActive ? &pEntry->Header : pInBand;
	}

	bool canEvacuate( uint64_t nOffset, uint32_t nSize ) const
	{
		return lookup( nOffset ) != nullptr && nSize >= m_nPageBytes;
	}

	bool evacuate( uint64_t nOffset, uint32_t nSize, const T& header )
	{
		Entry *pEntry = lookup( nOffset );
		if ( pEntry == nullptr || nSize < m_nPageBytes || pEntry->bActive ) {
			return true;
		}
		pEntry->Header = header;
		if ( !m_pSegment->decommit( nOffset, m_nPageBytes ) ) {
			return false;
		}
		pEntry->bActive = true;
		return true;
	}

	T *materialize( uint64_t nOffset, T *pInBand )
	{
		// The allocation path must commit the header page first.
		Entry *pEntry = lookup( nOffset );
		if ( pEntry != nullptr && pEntry->bActive ) {
			*pInBand = pEntry->Header;
			pEntry->bActive = false;
		}
		return pInBand;
	}

	void discard( uint64_t nOffset )
	{
		Entry *pEntry = lookup( nOffset );
		if ( pEntry != nullptr ) {
			pEntry->bActive = false;
		}
	}

	bool reset( void )
	{
		if ( m_pEntries != nullptr && !m_pSegment->getManager()->releaseRecyclableMetadata(
				 m_pEntries, getRequiredMetadataBytes( m_pSegment->getReservedBytes(), m_nPageBytes ), m_pSegment->getDomain() ) ) {
			return false;
		}
		m_pSegment = nullptr;
		m_pEntries = nullptr;
		return true;
	}

private:
	struct Entry
	{
		T Header;
		bool bActive;
	};

	Entry *lookup( uint64_t nOffset ) const
	{
		if ( m_pEntries == nullptr || ( nOffset & m_nPageMask ) != 0 ) {
			return nullptr;
		}
		return m_pEntries + ( nOffset >> m_nPageShift );
	}

	SIRMemorySegment *m_pSegment = nullptr;
	Entry *m_pEntries = nullptr;
	uint64_t m_nPageBytes = 0;
	uint64_t m_nPageMask = 0;
	uint32_t m_nPageShift = 0;
};

#endif // __SIR_EXTERNALFREEHEADERS_H__
