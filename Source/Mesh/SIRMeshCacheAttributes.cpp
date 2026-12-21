/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIRMeshCache.h"

static uint32_t variantKey( SIRMeshletID id, SIRMeshAttributeSelection selection ) noexcept
{
	return id.iIndex * SIR_MESH_ATTRIBUTE_VARIANT_COUNT + SIRMeshAttributeVariantIndex( selection.eSemantic, selection.eQuality );
}

bool SIRMeshCache::stageAttribute( SIRMeshletID id, SIRMeshAttributeSelection selection, uint32_t iSlot, uint64_t nOffset ) noexcept
{
	const SIRCachedMeshlet *pMeshlet = getMeshlet( id );
	if ( pMeshlet == nullptr || iSlot >= m_attributeSlots.size() ) {
		return false;
	}
	const uint32_t iKey = variantKey( id, selection );
	if ( iKey >= m_attributePageTable.getVirtualPageCount() ) {
		return false;
	}
	const SIRMeshAttributeRange range =
		SIRMeshGetAttributeRange( m_attributeSets[id.iIndex], pMeshlet->meshletSource.nVertexCount, selection.eSemantic, selection.eQuality );
	if ( range.nSize == 0 || m_attributeSlots[iSlot].iVariantKey != std::numeric_limits<uint32_t>::max() ||
		 m_attributePageTable.getStagedEntry( iKey ) != std::numeric_limits<uint32_t>::max() ) {
		return false;
	}
	if ( nOffset > m_nBudgetBytes || range.nSize > m_nBudgetBytes - nOffset ) {
		return false;
	}

	// Both geometry and attribute slots share the SAME physical byte budget.
	for ( const SIRMeshCacheSlot& rSlot : m_physicalSlots ) {
		if ( rSlot.iMeshletIndex == UINT32_MAX ) {
			continue;
		}
		if ( nOffset < rSlot.nPhysicalOffset + rSlot.nSize && rSlot.nPhysicalOffset < nOffset + range.nSize ) {
			return false;
		}
	}
	for ( const SIRMeshAttributeSlot& rSlot : m_attributeSlots ) {
		if ( rSlot.iVariantKey == UINT32_MAX ) {
			continue;
		}
		if ( nOffset < rSlot.nPhysicalOffset + rSlot.nSize && rSlot.nPhysicalOffset < nOffset + range.nSize ) {
			return false;
		}
	}
	if ( m_attributePageTable.stageMap( iKey, iSlot ) != SIRContainerResult::Ok ) {
		return false;
	}
	m_attributeSlots[iSlot] = { nOffset, range.nSize, iKey };
	return true;
}

bool SIRMeshCache::stageAttributeSuballocated( SIRMeshletID id, SIRMeshAttributeSelection selection, uint32_t iSlot, uint64_t& rnOffset ) noexcept
{
	const SIRCachedMeshlet *pMeshlet = getMeshlet( id );
	if ( pMeshlet == nullptr ) {
		return false;
	}
	const SIRMeshAttributeRange range =
		SIRMeshGetAttributeRange( m_attributeSets[id.iIndex], pMeshlet->meshletSource.nVertexCount, selection.eSemantic, selection.eQuality );
	if ( range.nSize == 0 ) {
		return false;
	}
	constexpr uint64_t ALIGNMENT = 16;
	uint64_t nCursor = 0;
	for ( ;; ) {
		const uint64_t nCandidate = ( nCursor + ALIGNMENT - 1 ) & ~( ALIGNMENT - 1 );
		if ( nCandidate > m_nBudgetBytes || range.nSize > m_nBudgetBytes - nCandidate ) {
			return false;
		}
		bool bCollision = false;
		for ( const SIRMeshCacheSlot& rSlot : m_physicalSlots ) {
			if ( rSlot.iMeshletIndex == UINT32_MAX ) {
				continue;
			}
			if ( nCandidate < rSlot.nPhysicalOffset + rSlot.nSize && rSlot.nPhysicalOffset < nCandidate + range.nSize ) {
				nCursor = rSlot.nPhysicalOffset + rSlot.nSize;
				bCollision = true;
				break;
			}
		}
		if ( !bCollision ) {
			for ( const SIRMeshAttributeSlot& rSlot : m_attributeSlots ) {
				if ( rSlot.iVariantKey == UINT32_MAX ) {
					continue;
				}
				if ( nCandidate < rSlot.nPhysicalOffset + rSlot.nSize && rSlot.nPhysicalOffset < nCandidate + range.nSize ) {
					nCursor = rSlot.nPhysicalOffset + rSlot.nSize;
					bCollision = true;
					break;
				}
			}
		}
		if ( bCollision ) {
			continue;
		}
		if ( !stageAttribute( id, selection, iSlot, nCandidate ) ) {
			return false;
		}
		rnOffset = nCandidate;
		return true;
	}
}

bool SIRMeshCache::stageAttributeEviction( SIRMeshletID id, SIRMeshAttributeSelection selection ) noexcept
{
	if ( getMeshlet( id ) == nullptr ) {
		return false;
	}
	const uint32_t iKey = variantKey( id, selection );
	return iKey < m_attributePageTable.getVirtualPageCount() && m_attributePageTable.stageUnmap( iKey );
}

bool SIRMeshCache::tryResolveAttribute( SIRMeshletID id, SIRMeshAttributeSelection selection, SIRMeshAttributeBinding& rBinding ) const noexcept
{
	const SIRCachedMeshlet *pMeshlet = getMeshlet( id );
	if ( pMeshlet == nullptr ) {
		return false;
	}
	const uint32_t iKey = variantKey( id, selection );
	uint32_t iSlot = UINT32_MAX;
	if ( !m_attributePageTable.find( iKey, iSlot ) ) {
		return false;
	}
	const SIRMeshAttributeRange range =
		SIRMeshGetAttributeRange( m_attributeSets[id.iIndex], pMeshlet->meshletSource.nVertexCount, selection.eSemantic, selection.eQuality );
	const SIRMeshAttributeSlot& rSlot = m_attributeSlots[iSlot];
	rBinding = { id, rSlot.nPhysicalOffset, range.nSize, range.eEncoding };
	return true;
}

const SIRGPUPageTable& SIRMeshCache::getAttributePageTable( void ) const noexcept
{
	return m_attributePageTable;
}

SIRSpan<const SIRMeshAttributeSlot> SIRMeshCache::getAttributeSlots( void ) const noexcept
{
	return SIRSpan<const SIRMeshAttributeSlot>( m_attributeSlots.data(), m_attributeSlots.size() );
}

SIRMeshAttributeGPUSlot SIRMeshCache::getAttributeGPUSlot( uint32_t iSlot ) const noexcept
{
	const SIRMeshAttributeSlot& rSlot = m_attributeSlots[iSlot];
	return { static_cast<uint32_t>( rSlot.nPhysicalOffset ), static_cast<uint32_t>( rSlot.nPhysicalOffset >> 32 ), rSlot.nSize, 0 };
}

SIRContainerResult SIRMeshCache::enqueueAttributeRequests( const SIRMeshAttributeRequest *pRequests, uint32_t nCount ) noexcept
{
	return m_bInitialized ? m_attributeRequests.tryEnqueueBatch( pRequests, nCount ) : SIRContainerResult::InvalidArgument;
}

SIRContainerResult SIRMeshCache::dequeueAttributeRequests( SIRMeshAttributeRequest *pRequests, uint32_t nCount ) noexcept
{
	return m_bInitialized ? m_attributeRequests.tryDequeueBatch( pRequests, nCount ) : SIRContainerResult::InvalidArgument;
}
