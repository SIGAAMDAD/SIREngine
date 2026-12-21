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

#include <Core/IO/SIRIORequestPlanner.h>

SIRIORequestPlanner::SIRIORequestPlanner( void ) noexcept
	: m_pPending( nullptr ),
	  m_nCount( 0 ),
	  m_nCapacity( 0 ),
	  m_nNextGeneration( 0 ),
	  m_nBuiltCount( 0 ),
	  m_nMergeGap( 0 ),
	  m_nMaxMerged( 0 ),
	  m_bInitialized( false ),
	  m_bBuilt( false )
{
	memset( m_aSelectedIndices, 0, sizeof( m_aSelectedIndices ) );
}

SIRIOResult SIRIORequestPlanner::initialize( const SIRIOPlannerConfig& c ) noexcept
{
	if ( m_bInitialized || c.pPending == nullptr || c.nPendingCapacity == 0 ) {
		return SIRIOResult::InvalidArgument;
	}

	m_pPending = c.pPending;
	m_nCapacity = c.nPendingCapacity;
	m_nMergeGap = c.nMaxMergeGap;
	m_nMaxMerged = c.nMaxMergedBytes;
	m_nCount = 0;
	m_bBuilt = false;
	m_bInitialized = true;

	return SIRIOResult::Ok;
}

SIRIOResult SIRIORequestPlanner::enqueue( const SIRIOPlanInput& i ) noexcept
{
	if ( !m_bInitialized || i.pSource == nullptr || i.nBytes == 0 ) {
		return SIRIOResult::InvalidArgument;
	}
	if ( m_nCount == m_nCapacity ) {
		return SIRIOResult::OutOfCapacity;
	}

	m_pPending[m_nCount++] = i;
	return SIRIOResult::Ok;
}

SIRIOResult SIRIORequestPlanner::buildBatch( const SIRIOBatchBudget& b, SIRIOPlannedBatch *p ) noexcept
{
	if ( !m_bInitialized || p == nullptr || p->pRanges == nullptr || p->nCapacity == 0 || m_bBuilt || b.nBytes == 0 || b.nRequests == 0 ) {
		return SIRIOResult::InvalidArgument;
	}
	uint64_t nBytes = 0;
	uint32_t n = 0;
	for ( uint32_t i = 0; i < m_nCount && n < p->nCapacity && n < b.nRequests; ++i ) {
		uint64_t nRequest = m_pPending[i].nBytes;
		if ( nRequest > m_nMaxMerged || nRequest > b.nBytes - nBytes )
			continue;
		p->pRanges[n++] = { m_pPending[i].pSource, m_pPending[i].nOffset, nRequest, m_pPending[i].nWorkId, m_pPending[i].nSchedulingDomain };
		m_aSelectedIndices[n - 1] = i;
		nBytes += nRequest;
	}
	if ( n == 0 )
		return SIRIOResult::NotReady;
	p->nCount = n;
	p->handle = { 0, ++m_nNextGeneration };
	m_nBuiltCount = n;
	m_bBuilt = true;
	return SIRIOResult::Ok;
}

SIRIOResult SIRIORequestPlanner::commitBatch( SIRIOHandle h ) noexcept
{
	if ( !m_bBuilt || h.nGeneration != m_nNextGeneration )
		return SIRIOResult::StaleHandle;
	if ( m_nBuiltCount > m_nCount )
		return SIRIOResult::StaleHandle;

	// Remove selected entries by moving unselected entries forward
	uint32_t nWriteIndex = 0;
	for ( uint32_t i = 0; i < m_nCount; ++i ) {
		bool bSelected = false;
		for ( uint32_t j = 0; j < m_nBuiltCount; ++j ) {
			if ( m_aSelectedIndices[j] == i ) {
				bSelected = true;
				break;
			}
		}
		if ( !bSelected ) {
			if ( nWriteIndex != i ) {
				m_pPending[nWriteIndex] = m_pPending[i];
			}
			++nWriteIndex;
		}
	}
	m_nCount = nWriteIndex;
	m_nBuiltCount = 0;
	m_bBuilt = false;
	return SIRIOResult::Ok;
}

SIRIOResult SIRIORequestPlanner::discardBatch( SIRIOHandle h ) noexcept
{
	if ( !m_bBuilt || h.nGeneration != m_nNextGeneration )
		return SIRIOResult::StaleHandle;
	m_nBuiltCount = 0;
	m_bBuilt = false;
	return SIRIOResult::Ok;
}

void SIRIORequestPlanner::reset( void ) noexcept
{
	m_nCount = 0;
	m_bBuilt = false;
}
