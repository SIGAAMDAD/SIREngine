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

#include <Core/Memory/SIRMemoryColdPageStager.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Memory/SIRMemorySegment.h>

SIRMemoryColdPageStager::SIRMemoryColdPageStager( void )
	: m_pRanges( nullptr ),
	  m_nCapacity( 0 ),
	  m_nCount( 0 ),
	  m_pManager( nullptr )
{
}

bool SIRMemoryColdPageStager::init( SIRMemoryManager *pManager, uint32_t nCapacity )
{
	if ( m_pRanges != nullptr || pManager == nullptr || nCapacity == 0 ) {
		return false;
	}
	const uint64_t nBytes = static_cast<uint64_t>( nCapacity ) * sizeof( SIRStageRange );
	SIRStageRange *pRanges = static_cast<SIRStageRange *>( pManager->allocateMetadata( nBytes, alignof( SIRStageRange ) ) );
	if ( pRanges == nullptr ) {
		return false;
	}
	m_pRanges = pRanges;
	m_nCapacity = nCapacity;
	m_pManager = pManager;
	return true;
}

bool SIRMemoryColdPageStager::add( SIRMemorySegment *pSegment, uint64_t nOffset, uint64_t nBytes )
{
	if ( m_pRanges == nullptr || pSegment == nullptr ) {
		return false;
	}
	if ( pSegment->getManager() != m_pManager ) {
		return false;
	}
	if ( m_nCount == m_nCapacity || nBytes == 0 || nOffset > pSegment->getReservedBytes() || nBytes > pSegment->getReservedBytes() - nOffset ||
		 ( ( nOffset | nBytes ) & ( pSegment->getPageSize() - 1 ) ) != 0 ) {
		return false;
	}
	if ( m_nCount != 0 ) {
		const SIRStageRange& prev = m_pRanges[m_nCount - 1];
		if ( prev.pSegment == pSegment && nOffset < prev.nOffset ) {
			return false;
		}
	}
	m_pRanges[m_nCount++] = { pSegment, nOffset, nBytes };
	return true;
}

SIRColdStageReport SIRMemoryColdPageStager::commitStaged( void )
{
	if ( m_pManager == nullptr ) {
		return { 0, 0, 0, UINT32_MAX };
	}
	const SIRColdStageReport result = m_pManager->commitStagedLocked( m_pRanges, m_nCount );
	m_nCount = 0;
	return result;
}

void SIRMemoryColdPageStager::clear( void )
{
	m_nCount = 0;
}
