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
#include <Assets/Offline/SIRMeshCooker.h>
#include <cstring>

SIRMeshCache::SIRMeshCache( const SIRContainerAllocator *pAllocator ) noexcept
	: m_pAllocator( pAllocator ),
	  m_pageTable( pAllocator ),
	  m_attributePageTable( pAllocator ),
	  m_meshlets( pAllocator ),
	  m_attributeSets( pAllocator ),
	  m_jointPalette( pAllocator ),
	  m_freeJointPaletteBlocks( pAllocator ),
	  m_assetJointPaletteBlocks( pAllocator ),
	  m_assetHeaders( pAllocator ),
	  m_freeMeshletIndices( pAllocator ),
	  m_freeAssetIndices( pAllocator ),
	  m_physicalSlots( pAllocator ),
	  m_attributeSlots( pAllocator ),
	  m_requests( pAllocator ),
	  m_attributeRequests( pAllocator )
{
}

bool SIRMeshCache::initialize( uint32_t nGlobalMeshlets, uint32_t nPhysicalSlots, uint32_t nRequestCapacity, uint64_t nBudgetBytes ) noexcept
{
	if ( m_bInitialized || !nGlobalMeshlets || !nPhysicalSlots ) {
		return false;
	}
	if ( !nBudgetBytes || nGlobalMeshlets > std::numeric_limits<uint32_t>::max() / SIR_MESH_ATTRIBUTE_VARIANT_COUNT ) {
		return false;
	}

	m_meshlets.tryResize( nGlobalMeshlets );

	if ( m_meshlets.tryResize( nGlobalMeshlets ) != SIRContainerResult::Ok || m_attributeSets.tryResize( nGlobalMeshlets ) != SIRContainerResult::Ok ||
		 m_assetJointPaletteBlocks.tryResize( nGlobalMeshlets ) != SIRContainerResult::Ok ||
		 m_assetHeaders.tryReserve( nGlobalMeshlets ) != SIRContainerResult::Ok ||
		 m_freeJointPaletteBlocks.tryReserve( nGlobalMeshlets ) != SIRContainerResult::Ok ||
		 m_physicalSlots.tryResize( nPhysicalSlots ) != SIRContainerResult::Ok || m_attributeSlots.tryResize( nPhysicalSlots ) != SIRContainerResult::Ok ||
		 m_freeMeshletIndices.tryReserve( nGlobalMeshlets ) != SIRContainerResult::Ok ||
		 m_freeAssetIndices.tryReserve( nGlobalMeshlets ) != SIRContainerResult::Ok ) {
		return false;
	}
	if ( m_pageTable.tryInit( nGlobalMeshlets, nPhysicalSlots ) != SIRContainerResult::Ok ) {
		return false;
	}
	if ( m_attributePageTable.tryInit( nGlobalMeshlets * SIR_MESH_ATTRIBUTE_VARIANT_COUNT, nPhysicalSlots ) != SIRContainerResult::Ok ) {
		m_pageTable.clearAndRelease();
		return false;
	}
	if ( m_requests.tryInitialize( nRequestCapacity ) != SIRContainerResult::Ok ) {
		m_pageTable.clearAndRelease();
		m_attributePageTable.clearAndRelease();
		return false;
	}

	if ( m_attributeRequests.tryInitialize( nRequestCapacity ) != SIRContainerResult::Ok ) {
		m_pageTable.clearAndRelease();
		m_attributePageTable.clearAndRelease();
		return false;
	}

	m_nBudgetBytes = nBudgetBytes;
	m_bInitialized = true;
	return true;
}

bool SIRMeshCache::registerMesh( const SIRCookedMesh& rCooked, SIRMesh& rMesh ) noexcept
{
	const uint32_t nMeshlets = rCooked.m_meshlets.size();
	if ( !m_bInitialized || rMesh.isRegistered() || !nMeshlets ) {
		return false;
	}
	if ( !rCooked.m_groups.size() || rCooked.m_attributeSets.size() != nMeshlets ) {
		return false;
	}
	const uint32_t nAvailable = m_meshlets.size() - m_nNextMeshlet + m_freeMeshletIndices.size();
	if ( nMeshlets > nAvailable ) {
		return false;
	}

	// All potentially failing allocations happen before any global ID is
	// assigned. Registration is therefore all-or-nothing for cache readers.
	SIRVector<SIRMeshletID> szIDs( m_pAllocator );
	SIRVector<SIRMeshletGroup> szGroups( m_pAllocator );
	if ( szIDs.tryResize( nMeshlets ) != SIRContainerResult::Ok ||
		 szGroups.tryAppendRange( rCooked.m_groups.data(), rCooked.m_groups.size() ) != SIRContainerResult::Ok ) {
		return false;
	}

	// One joint-palette allocation per registered asset. The cached palette
	// outlives the temporary SIRCookedMesh input and is reusable after unload.
	SIRMeshJointPaletteBlock paletteBlock{};
	const uint32_t nPaletteEntries = rCooked.m_jointPalette.size();
	if ( nPaletteEntries != 0 ) {
		uint32_t iReuse = std::numeric_limits<uint32_t>::max();
		for ( uint32_t iBlock = 0; iBlock < m_freeJointPaletteBlocks.size(); ++iBlock ) {
			if ( m_freeJointPaletteBlocks[iBlock].nCount >= nPaletteEntries ) {
				iReuse = iBlock;
				break;
			}
		}
		if ( iReuse != UINT32_MAX ) {
			paletteBlock = m_freeJointPaletteBlocks[iReuse];
			m_freeJointPaletteBlocks[iReuse] = m_freeJointPaletteBlocks.back();
			( void )m_freeJointPaletteBlocks.tryPopBack();
		} else {
			paletteBlock.iStart = m_jointPalette.size();
			paletteBlock.nCount = nPaletteEntries;
			if ( m_jointPalette.tryResize( paletteBlock.iStart + nPaletteEntries ) != SIRContainerResult::Ok ) {
				return false;
			}
		}
		std::memcpy( m_jointPalette.data() + paletteBlock.iStart, rCooked.m_jointPalette.data(), nPaletteEntries * sizeof( uint16_t ) );
	}
	// The header table has room for every possible registered asset, so
	// acquiring a header cannot allocate after palette storage was acquired.
	uint32_t iAsset = m_assetHeaders.size();
	if ( !m_freeAssetIndices.isEmpty() ) {
		iAsset = m_freeAssetIndices.back();
		( void )m_freeAssetIndices.tryPopBack();
		m_assetHeaders[iAsset] = rCooked.m_header;
	} else {
		( void )m_assetHeaders.tryPushBack( rCooked.m_header );
	}
	m_assetJointPaletteBlocks[iAsset] = paletteBlock;

	for ( uint32_t iLocal = 0; iLocal < nMeshlets; ++iLocal ) {
		uint32_t iGlobal = m_nNextMeshlet;
		if ( !m_freeMeshletIndices.isEmpty() ) {
			iGlobal = m_freeMeshletIndices.back();
			( void )m_freeMeshletIndices.tryPopBack();
		} else {
			++m_nNextMeshlet;
		}

		SIRCachedMeshlet& rEntry = m_meshlets[iGlobal];
		const SIRMeshlet& rSource = rCooked.m_meshlets[iLocal];
		rEntry.meshletSource = rSource;
		m_attributeSets[iGlobal] = rCooked.m_attributeSets[iLocal];
		if ( m_attributeSets[iGlobal].nJointPaletteCount != 0 ) {
			m_attributeSets[iGlobal].iJointPaletteOffset += paletteBlock.iStart;
		}
		rEntry.iAssetIndex = iAsset;
		rEntry.iSourceOrdinal = iLocal;

		uint32_t nPayloadBytes = 0;
		for ( uint32_t iStream = 0; iStream < SIR_MESH_STREAM_COUNT; ++iStream ) {
			const uint32_t nElements = iStream == ( uint32_t )SIRMeshStream::Index ? rSource.nTriangleCount * 3u : rSource.nVertexCount;
			rEntry.szUploadOffsets[iStream] = nPayloadBytes;
			nPayloadBytes += nElements * SIRMeshEncodingSize( rSource.szEncodings[iStream] );
		}
		rEntry.nUploadBytes = nPayloadBytes;
		rEntry.bRegistered = true;
		szIDs[iLocal] = { iGlobal, rEntry.nGeneration };
	}

	rMesh.attachRegistration( *this, iAsset, szIDs, szGroups );
	return true;
}

bool SIRMeshCache::unregisterMesh( SIRMesh& rMesh ) noexcept
{
	if ( !rMesh.isOwnedByCache( *this ) ) {
		return false;
	}

	// The owner must have retired GPU use and committed all evictions first.
	// This is one boundary check per ID, not repeated checks on hot-path reads.
	for ( const SIRMeshletID id : rMesh.getMeshletIDs() ) {
		if ( m_pageTable.getStagedEntry( id.iIndex ) != std::numeric_limits<uint32_t>::max() ||
			 m_pageTable.getPublishedEntry( id.iIndex ) != std::numeric_limits<uint32_t>::max() ) {
			return false;
		}
		if ( m_meshlets[id.iIndex].iReservedSlot != std::numeric_limits<uint32_t>::max() ) {
			return false;
		}
		const uint32_t nFirstKey = id.iIndex * SIR_MESH_ATTRIBUTE_VARIANT_COUNT;
		for ( uint32_t iVariant = 0; iVariant < SIR_MESH_ATTRIBUTE_VARIANT_COUNT; ++iVariant ) {
			const uint32_t iKey = nFirstKey + iVariant;
			if ( m_attributePageTable.getStagedEntry( iKey ) != std::numeric_limits<uint32_t>::max() ||
				 m_attributePageTable.getPublishedEntry( iKey ) != std::numeric_limits<uint32_t>::max() ) {
				return false;
			}
		}
		for ( const SIRMeshAttributeSlot& rSlot : m_attributeSlots ) {
			if ( rSlot.iVariantKey >= nFirstKey && rSlot.iVariantKey - nFirstKey < SIR_MESH_ATTRIBUTE_VARIANT_COUNT ) {
				return false;
			}
		}
	}

	for ( const SIRMeshletID id : rMesh.getMeshletIDs() ) {
		SIRCachedMeshlet& rEntry = m_meshlets[id.iIndex];
		rEntry.bRegistered = false;
		m_attributeSets[id.iIndex] = SIRMeshletAttributes{};
		++rEntry.nGeneration;
		if ( rEntry.nGeneration == 0 ) {
			++rEntry.nGeneration;
		}
		( void )m_freeMeshletIndices.tryPushBack( id.iIndex );
	}
	const uint32_t iAsset = rMesh.getAssetIndex();
	const SIRMeshJointPaletteBlock paletteBlock = m_assetJointPaletteBlocks[iAsset];
	if ( paletteBlock.nCount != 0 ) {
		( void )m_freeJointPaletteBlocks.tryPushBack( paletteBlock );
		m_assetJointPaletteBlocks[iAsset] = {};
	}
	( void )m_freeAssetIndices.tryPushBack( iAsset );
	rMesh.detachRegistration();
	return true;
}

const SIRCachedMeshlet *SIRMeshCache::getMeshlet( SIRMeshletID id ) const noexcept
{
	if ( !m_bInitialized || id.iIndex >= m_nNextMeshlet ) {
		return nullptr;
	}
	const SIRCachedMeshlet& rEntry = m_meshlets[id.iIndex];
	return rEntry.bRegistered && rEntry.nGeneration == id.nGeneration ? &rEntry : nullptr;
}

const SIRMeshHeader *SIRMeshCache::getAssetHeader( SIRMeshletID id ) const noexcept
{
	const SIRCachedMeshlet *pEntry = getMeshlet( id );
	return pEntry ? m_assetHeaders.data() + pEntry->iAssetIndex : nullptr;
}

SIRSpan<const SIRCachedMeshlet> SIRMeshCache::getGlobalMeshlets( void ) const noexcept
{
	return SIRSpan<const SIRCachedMeshlet>( m_meshlets.data(), m_nNextMeshlet );
}

bool SIRMeshCache::getGPUDescriptor( SIRMeshletID id, SIRMeshletGPUDescriptor& rOutput ) const noexcept
{
	const SIRCachedMeshlet *pEntry = getMeshlet( id );
	if ( pEntry == nullptr ) {
		return false;
	}

	SIRMeshletGPUDescriptor result{};
	result.iAssetIndex = pEntry->iAssetIndex;
	result.iMaterial = pEntry->meshletSource.iMaterial;
	result.nVertexCount = pEntry->meshletSource.nVertexCount;
	result.nTriangleCount = pEntry->meshletSource.nTriangleCount;
	result.fRadius = pEntry->meshletSource.fRadius;
	for ( uint32_t i = 0; i < SIR_MESH_STREAM_COUNT; ++i ) {
		result.szStreamOffsets[i] = pEntry->szUploadOffsets[i];
		result.nPackedEncodings |= uint32_t( pEntry->meshletSource.szEncodings[i] ) << ( 5u * i );
	}
	for ( uint32_t i = 0; i < 3; ++i ) {
		result.gridOrigin[i] = pEntry->meshletSource.gridOrigin[i];
		result.center[i] = pEntry->meshletSource.center[i];
	}
	rOutput = result;
	return true;
}

bool SIRMeshCache::getGPUAssetHeader( SIRMeshletID id, SIRMeshGPUAssetHeader& rOutput ) const noexcept
{
	const SIRMeshHeader *pHeader = getAssetHeader( id );
	if ( pHeader == nullptr ) {
		return false;
	}
	SIRMeshGPUAssetHeader result{};
	for ( uint32_t i = 0; i < 3; ++i ) {
		result.gridOrigin[i] = pHeader->gridOrigin[i];
		result.gridStep[i] = pHeader->gridStep[i];
	}
	for ( uint32_t i = 0; i < 2; ++i ) {
		result.uvMin[i] = pHeader->uvMin[i];
		result.uvMax[i] = pHeader->uvMax[i];
	}
	rOutput = result;
	return true;
}

SIRMeshletGPUSlot SIRMeshCache::getGPUSlot( uint32_t iSlot ) const noexcept
{
	const SIRMeshCacheSlot& rSlot = m_physicalSlots[iSlot];
	return { uint32_t( rSlot.nPhysicalOffset ),
		uint32_t( rSlot.nPhysicalOffset >> 32 ),
		rSlot.nSize,
		rSlot.iMeshletIndex == UINT32_MAX ? 0 : m_meshlets[rSlot.iMeshletIndex].nGeneration };
}

bool SIRMeshCache::buildMeshletUpload( SIRMeshletID id, const SIRCookedMesh& rSource, SIRVector<uint8_t>& rOutput ) const noexcept
{
	const SIRCachedMeshlet *pEntry = getMeshlet( id );
	if ( pEntry == nullptr ) {
		return false;
	}
	if ( rOutput.tryResize( pEntry->nUploadBytes ) != SIRContainerResult::Ok ) {
		return false;
	}

	// The caller supplies the decoded bytes belonging to the registered
	// source mesh. Each source range may cross any number of I/O page cuts.
	for ( uint32_t iStream = 0; iStream < SIR_MESH_STREAM_COUNT; ++iStream ) {
		const SIRMeshStreamRange& rStream = m_assetHeaders[pEntry->iAssetIndex].szStreams[iStream];
		const uint32_t nStart = rStream.nOffset + pEntry->meshletSource.szOffsets[iStream];
		const uint32_t nEnd = iStream + 1 == SIR_MESH_STREAM_COUNT ? pEntry->nUploadBytes : pEntry->szUploadOffsets[iStream + 1];
		const uint32_t nLength = nEnd - pEntry->szUploadOffsets[iStream];
		if ( uint64_t( nStart ) + nLength > rSource.m_payload.size() ) {
			return false;
		}
		std::memcpy( rOutput.data() + pEntry->szUploadOffsets[iStream], rSource.m_payload.data() + nStart, nLength );
	}
	return true;
}

bool SIRMeshCache::stageMeshlet( SIRMeshletID id, uint32_t iSlot, uint64_t nOffset ) noexcept
{
	const SIRCachedMeshlet *pEntry = getMeshlet( id );
	if ( pEntry == nullptr || iSlot >= m_physicalSlots.size() ) {
		return false;
	}
	const uint32_t nBytes = pEntry->nUploadBytes;
	if ( !nBytes || nOffset > m_nBudgetBytes || nBytes > m_nBudgetBytes - nOffset ) {
		return false;
	}
	if ( m_physicalSlots[iSlot].iMeshletIndex != UINT32_MAX || m_pageTable.getStagedEntry( id.iIndex ) != UINT32_MAX ) {
		return false;
	}

	// Only the allocator path scans existing slots. Shader reads resolve in
	// constant time through the published meshlet-index -> physical slot table.
	for ( const SIRMeshCacheSlot& rSlot : m_physicalSlots ) {
		if ( rSlot.iMeshletIndex == UINT32_MAX ) {
			continue;
		}
		if ( nOffset < rSlot.nPhysicalOffset + rSlot.nSize && rSlot.nPhysicalOffset < nOffset + nBytes ) {
			return false;
		}
	}
	for ( const SIRMeshAttributeSlot& rSlot : m_attributeSlots ) {
		if ( rSlot.iVariantKey == UINT32_MAX ) {
			continue;
		}
		if ( nOffset < rSlot.nPhysicalOffset + rSlot.nSize && rSlot.nPhysicalOffset < nOffset + nBytes ) {
			return false;
		}
	}
	if ( m_pageTable.stageMap( id.iIndex, iSlot ) != SIRContainerResult::Ok ) {
		return false;
	}
	m_physicalSlots[iSlot] = { nOffset, nBytes, id.iIndex };
	m_meshlets[id.iIndex].iReservedSlot = iSlot;
	return true;
}

bool SIRMeshCache::stageMeshletSuballocated( SIRMeshletID id, uint32_t iSlot, uint64_t& rnOffset ) noexcept
{
	const SIRCachedMeshlet *pEntry = getMeshlet( id );
	if ( pEntry == nullptr ) {
		return false;
	}

	constexpr uint64_t ALLOCATION_ALIGNMENT = 16;
	uint64_t nCursor = 0;
	for ( ;; ) {
		const uint64_t nCandidate = ( nCursor + ALLOCATION_ALIGNMENT - 1 ) & ~( ALLOCATION_ALIGNMENT - 1 );
		if ( nCandidate > m_nBudgetBytes || pEntry->nUploadBytes > m_nBudgetBytes - nCandidate ) {
			return false;
		}

		bool bCollision = false;
		for ( const SIRMeshCacheSlot& rSlot : m_physicalSlots ) {
			if ( rSlot.iMeshletIndex == UINT32_MAX ) {
				continue;
			}
			if ( nCandidate < rSlot.nPhysicalOffset + rSlot.nSize && rSlot.nPhysicalOffset < nCandidate + pEntry->nUploadBytes ) {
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
				if ( nCandidate < rSlot.nPhysicalOffset + rSlot.nSize && rSlot.nPhysicalOffset < nCandidate + pEntry->nUploadBytes ) {
					nCursor = rSlot.nPhysicalOffset + rSlot.nSize;
					bCollision = true;
					break;
				}
			}
		}
		if ( bCollision ) {
			continue;
		}
		if ( !stageMeshlet( id, iSlot, nCandidate ) ) {
			return false;
		}
		rnOffset = nCandidate;
		return true;
	}
}

bool SIRMeshCache::stageEviction( SIRMeshletID id ) noexcept
{
	return getMeshlet( id ) != nullptr && m_pageTable.stageUnmap( id.iIndex );
}

void SIRMeshCache::rollback( void ) noexcept
{
	if ( !m_bInitialized ) {
		return;
	}
	for ( uint32_t iSlot = 0; iSlot < m_physicalSlots.size(); ++iSlot ) {
		const uint32_t iMeshlet = m_physicalSlots[iSlot].iMeshletIndex;
		if ( iMeshlet != UINT32_MAX && m_pageTable.getPublishedEntry( iMeshlet ) != iSlot ) {
			m_meshlets[iMeshlet].iReservedSlot = m_pageTable.getPublishedEntry( iMeshlet );
			m_physicalSlots[iSlot] = {};
		}
	}
	for ( uint32_t iSlot = 0; iSlot < m_attributeSlots.size(); ++iSlot ) {
		const uint32_t iKey = m_attributeSlots[iSlot].iVariantKey;
		if ( iKey != UINT32_MAX && m_attributePageTable.getPublishedEntry( iKey ) != iSlot ) {
			m_attributeSlots[iSlot] = {};
		}
	}
	m_pageTable.rollback();
	m_attributePageTable.rollback();
}

bool SIRMeshCache::acknowledgePublication( void ) noexcept
{
	if ( !m_bInitialized ) {
		return false;
	}
	// Publication is an explicit fence-confirmed event; old slots are
	// reclaimed only after the caller guarantees all readers are retired.
	for ( uint32_t iDirty = 0; iDirty < m_pageTable.getDirtyCount(); ++iDirty ) {
		const uint32_t iMeshlet = m_pageTable.getDirtyPageIds()[iDirty];
		const uint32_t iOldSlot = m_pageTable.getPublishedEntry( iMeshlet );
		const uint32_t iNewSlot = m_pageTable.getStagedEntry( iMeshlet );
		if ( iOldSlot != UINT32_MAX && iOldSlot != iNewSlot ) {
			m_physicalSlots[iOldSlot] = {};
		}
		if ( iNewSlot == UINT32_MAX ) {
			m_meshlets[iMeshlet].iReservedSlot = UINT32_MAX;
		}
		if ( iOldSlot == UINT32_MAX && iNewSlot == UINT32_MAX ) {
			for ( SIRMeshCacheSlot& rSlot : m_physicalSlots ) {
				if ( rSlot.iMeshletIndex == iMeshlet ) {
					rSlot = {};
				}
			}
		}
	}
	for ( uint32_t iDirty = 0; iDirty < m_attributePageTable.getDirtyCount(); ++iDirty ) {
		const uint32_t iKey = m_attributePageTable.getDirtyPageIds()[iDirty];
		const uint32_t iOldSlot = m_attributePageTable.getPublishedEntry( iKey );
		const uint32_t iNewSlot = m_attributePageTable.getStagedEntry( iKey );
		if ( iOldSlot != UINT32_MAX && iOldSlot != iNewSlot ) {
			m_attributeSlots[iOldSlot] = {};
		}
		if ( iOldSlot == UINT32_MAX && iNewSlot == UINT32_MAX ) {
			for ( SIRMeshAttributeSlot& rSlot : m_attributeSlots ) {
				if ( rSlot.iVariantKey == iKey ) {
					rSlot = {};
				}
			}
		}
	}
	return m_pageTable.commit() == SIRContainerResult::Ok && m_attributePageTable.commit() == SIRContainerResult::Ok;
}

bool SIRMeshCache::tryResolveMeshlet( SIRMeshletID id, SIRMeshletBinding& rBinding ) const noexcept
{
	const SIRCachedMeshlet *pMeshlet = getMeshlet( id );
	if ( pMeshlet == nullptr ) {
		return false;
	}
	uint32_t iSlot = UINT32_MAX;
	if ( !m_pageTable.find( id.iIndex, iSlot ) ) {
		return false;
	}

	const SIRMeshCacheSlot& rSlot = m_physicalSlots[iSlot];
	SIRMeshletBinding binding{};
	for ( uint32_t iStream = 0; iStream < SIR_MESH_STREAM_COUNT; ++iStream ) {
		binding.szOffsets[iStream] = rSlot.nPhysicalOffset + pMeshlet->szUploadOffsets[iStream];
	}
	binding.meshletID = id;
	binding.iAssetIndex = pMeshlet->iAssetIndex;
	binding.iMaterial = pMeshlet->meshletSource.iMaterial;
	rBinding = binding;
	return true;
}

bool SIRMeshCache::tryResolveMeshlet( const SIRMesh& rMesh, uint32_t iLocalMeshlet, SIRMeshletBinding& rBinding ) const noexcept
{
	return rMesh.isOwnedByCache( *this ) && tryResolveMeshlet( rMesh.getMeshletID( iLocalMeshlet ), rBinding );
}

SIRContainerResult SIRMeshCache::enqueueRequests( const SIRMeshletRequest *pRequests, uint32_t nCount ) noexcept
{
	return m_bInitialized ? m_requests.tryEnqueueBatch( pRequests, nCount ) : SIRContainerResult::ContainerInvalidArgument;
}

SIRContainerResult SIRMeshCache::dequeueRequests( SIRMeshletRequest *pRequests, uint32_t nCount ) noexcept
{
	return m_bInitialized ? m_requests.tryDequeueBatch( pRequests, nCount ) : SIRContainerResult::ContainerInvalidArgument;
}

const SIRGPUPageTable& SIRMeshCache::getPageTable( void ) const noexcept
{
	return m_pageTable;
}

SIRSpan<const SIRMeshCacheSlot> SIRMeshCache::getPhysicalSlots( void ) const noexcept
{
	return SIRSpan<const SIRMeshCacheSlot>( m_physicalSlots.data(), m_physicalSlots.size() );
}

uint64_t SIRMeshCache::getPublishedVersion( void ) const noexcept
{
	return m_pageTable.getPublishedVersion();
}

const SIRMeshletAttributes *SIRMeshCache::getAttributeTable( SIRMeshletID id ) const noexcept
{
	const SIRCachedMeshlet *pMeshlet = getMeshlet( id );
	return pMeshlet ? &m_attributeSets[id.iIndex] : nullptr;
}

SIRSpan<const uint16_t> SIRMeshCache::getJointPalette( SIRMeshletID id ) const noexcept
{
	const SIRMeshletAttributes *pSet = getAttributeTable( id );
	if ( pSet == nullptr || pSet->nJointPaletteCount == 0 ) {
		return {};
	}
	return SIRSpan<const uint16_t>( m_jointPalette.data() + pSet->iJointPaletteOffset, pSet->nJointPaletteCount );
}

bool SIRMeshCache::buildAttributeUpload(
	SIRMeshletID id,
	const SIRCookedMesh& rSource,
	SIRMeshAttributeSelection selection,
	SIRVector<uint8_t>& rOutput
) const noexcept
{
	const SIRCachedMeshlet *pMeshlet = getMeshlet( id );
	if ( pMeshlet == nullptr ) {
		return false;
	}
	const uint32_t iSemantic = static_cast<uint32_t>( selection.eSemantic );
	const uint32_t iQuality = static_cast<uint32_t>( selection.eQuality );
	if ( iSemantic >= SIR_MESH_ATTRIBUTE_SEMANTICS || iQuality >= SIR_MESH_ATTRIBUTE_QUALITIES ) {
		return false;
	}
	const SIRMeshAttributeRange rRange =
		SIRMeshGetAttributeRange( m_attributeSets[id.iIndex], pMeshlet->meshletSource.nVertexCount, selection.eSemantic, selection.eQuality );
	if ( rRange.nSize == 0 || uint64_t( rRange.nOffset ) + rRange.nSize > rSource.m_attributePayload.size() ) {
		return false;
	}
	if ( rOutput.tryResize( rRange.nSize ) != SIRContainerResult::Ok ) {
		return false;
	}
	std::memcpy( rOutput.data(), rSource.m_attributePayload.data() + rRange.nOffset, rRange.nSize );
	return true;
}
