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

#include <Renderer/Frame/Execution/SIRRenderFramePlanCache.h>

// Compare exact, padding-free field encodings rather than trusting a hash.
// Short-circuit mismatches; raw pointers and native backing IDs are excluded.
template <bool Store>
class SIRRenderFrameKeyWriter
{
public:
	explicit SIRRenderFrameKeyWriter( uint8_t *pBytes ) noexcept
		: m_pBytes( pBytes )
	{
	}

	template <typename T>
	SIR_FORCEINLINE void field( const T& rValue ) noexcept
	{
		static_assert( std::is_arithmetic<T>::value || std::is_enum<T>::value, "Serialize scalar fields only" );
		if constexpr ( Store ) {
			memcpy( m_pBytes + m_nOffset, &rValue, sizeof( T ) );
		} else {
			m_bValid &= memcmp( m_pBytes + m_nOffset, &rValue, sizeof( T ) ) == 0;
		}
		m_nOffset += sizeof( T );
	}

	bool valid( void ) const noexcept
	{
		return m_bValid;
	}

	size_t size( void ) const noexcept
	{
		return m_nOffset;
	}

private:
	uint8_t *m_pBytes;
	size_t m_nOffset = 0;
	bool m_bValid = true;
};

static_assert( sizeof( bool ) == 1 && sizeof( float ) == 4, "Frame key encoding sizes" );
static_assert( SIR_RENDER_FRAME_MAX_PASSES <= 32 && SIR_RENDER_FRAME_MAX_RESOURCES <= 64, "Frame key capacity" );

static uint8_t capabilityFlags( const SIRRenderFrameCapabilities& rCaps ) noexcept
{
	return uint8_t( rCaps.m_bRenderingScopes ) | uint8_t( rCaps.m_bFuseScopes << 1 ) | uint8_t( rCaps.m_bForwardResources << 2 ) |
		   uint8_t( rCaps.m_bForwardSubresources << 3 ) | uint8_t( rCaps.m_bAsyncCompute << 4 ) | uint8_t( rCaps.m_bSubresourceBarriers << 5 );
}

template <bool Store>
static SIR_FORCEINLINE void rangeKey( SIRRenderFrameKeyWriter<Store>& rKey, const SIRRenderFrameSubresource& rRange ) noexcept
{
	rKey.field( rRange.m_iMip );
	rKey.field( rRange.m_iLayer );
}

template <bool Store>
static SIR_FORCEINLINE void resourceKey( SIRRenderFrameKeyWriter<Store>& rKey, const SIRRenderFrameResource& rResource ) noexcept
{
	rKey.field( rResource.m_desc.m_nBytes );
	rKey.field( rResource.m_desc.m_nAlignment );
	rKey.field( rResource.m_desc.m_nCompatibilityKey );
	rKey.field( rResource.m_texture.m_nFormat );
	rKey.field( rResource.m_texture.m_nWidth );
	rKey.field( rResource.m_texture.m_nHeight );
	rKey.field( rResource.m_texture.m_nLayers );
	rKey.field( rResource.m_texture.m_nMipLevels );
	rKey.field( rResource.m_texture.m_nSamples );
	rKey.field( rResource.m_texture.m_eAspect );
	rKey.field( bool( rResource.m_nImported ) );
	rKey.field( rResource.m_iCurrent );
	rKey.field( rResource.m_eImportMode );
	rKey.field( rResource.m_bExported );
	rKey.field( rResource.m_bPresent );
}

template <bool Store>
static SIR_FORCEINLINE void accessKey( SIRRenderFrameKeyWriter<Store>& rKey, const SIRRenderFrameAccess& rAccess ) noexcept
{
	rKey.field( rAccess.m_nUsage );
	rKey.field( rAccess.m_handle );
	rKey.field( rAccess.m_iResource );
	rKey.field( rAccess.m_eMode );
	rKey.field( rAccess.m_bAttachment );
	if ( rAccess.m_bAttachment ) {
		rangeKey( rKey, rAccess.m_attachment.m_range );
		rKey.field( rAccess.m_attachment.m_eLoad );
		for ( uint32_t i = 0; i < 4; ++i ) {
			rKey.field( rAccess.m_attachment.m_szClear[i] );
		}
		rKey.field( rAccess.m_attachment.m_nClearStencil );
	}
}

template <bool Store>
static SIR_FORCEINLINE void transferKey( SIRRenderFrameKeyWriter<Store>& rKey, const SIRRenderFrameTransferPlan& rTransfer ) noexcept
{
	rKey.field( rTransfer.m_iSource );
	if ( rTransfer.m_iSource != SIR_RENDER_FRAME_INVALID ) {
		rKey.field( rTransfer.m_iDestination );
		rKey.field( rTransfer.m_iProducer );
		rKey.field( rTransfer.m_desc.m_eOperation );
		rKey.field( rTransfer.m_desc.m_eFilter );
		rangeKey( rKey, rTransfer.m_desc.m_source );
		rangeKey( rKey, rTransfer.m_desc.m_destination );
		rKey.field( rTransfer.m_desc.m_nShaderOperation );
		rKey.field( rTransfer.m_desc.m_bAllowRetarget );
	}
}

template <bool Store>
bool SIRRenderFramePlanCache::key( const SIRRenderFrameGraph& rGraph ) noexcept
{
	SIRRenderFrameKeyWriter<Store> keyWriter( m_szKey );
	keyWriter.field( rGraph.m_nPasses );
	keyWriter.field( rGraph.m_nResources );
	keyWriter.field( rGraph.m_nVersions );
	keyWriter.field( rGraph.m_nAccesses );
	keyWriter.field( rGraph.m_nRoots );
	keyWriter.field( rGraph.m_nSideEffects );
	keyWriter.field( rGraph.m_bTyped );
	for ( uint16_t i = 0; keyWriter.valid() && i < rGraph.m_nPasses; ++i ) {
		const SIRRenderFramePass& rPass = rGraph.m_szPasses[i];
		keyWriter.field( rPass.m_nInputs );
		keyWriter.field( rPass.m_iFirstAccess );
		keyWriter.field( rPass.m_nAccesses );
		keyWriter.field( rPass.m_eQueue );
		transferKey( keyWriter, rGraph.m_szTransfers[i] );
	}
	for ( uint16_t i = 0; keyWriter.valid() && i < rGraph.m_nResources; ++i ) {
		resourceKey( keyWriter, rGraph.m_szResources[i] );
	}
	for ( uint16_t i = 0; keyWriter.valid() && i < rGraph.m_nVersions; ++i ) {
		keyWriter.field( rGraph.m_szVersions[i].m_iResource );
		keyWriter.field( rGraph.m_szVersions[i].m_iProducer );
	}
	for ( uint16_t i = 0; keyWriter.valid() && i < rGraph.m_nAccesses; ++i ) {
		accessKey( keyWriter, rGraph.m_szAccesses[i] );
	}
	if constexpr ( Store ) {
		m_nKeyBytes = uint32_t( keyWriter.size() );
	}
	return keyWriter.valid() && keyWriter.size() == m_nKeyBytes;
}

bool SIRRenderFramePlanCache::matches( const SIRRenderFrameGraph& rGraph, const SIRRenderFrameCapabilities& rCaps, uint64_t nRevision ) noexcept
{
	if ( !m_bValid || nRevision != m_nRevision || rCaps.m_pScore != m_pScore ) {
		return false;
	}
	return rCaps.m_pData == m_pCapabilityIdentity && rCaps.m_nCostRevision == m_nCostRevision && capabilityFlags( rCaps ) == m_nFlags && key<false>( rGraph );
}

void SIRRenderFramePlanCache::capture( const SIRRenderFrameGraph& rGraph, const SIRRenderFrameCapabilities& rCaps, uint64_t nRevision ) noexcept
{
	for ( uint16_t i = 0; i < rGraph.m_nResources; ++i ) {
		const SIRRenderFrameResource& rResource = rGraph.m_szResources[i];
		m_szResources[i] = { rResource.m_nUsage, rResource.m_iFirst, rResource.m_iLast, rResource.m_iSlot, rResource.m_iPhysical, rResource.m_physicalRange };
	}
	for ( uint16_t i = 0; i < rGraph.m_nAccesses; ++i ) {
		m_szUsage[i] = rGraph.m_szAccesses[i].m_nUsage;
	}
	memcpy( m_szSlots, rGraph.m_szSlots, rGraph.m_nSlots * sizeof( m_szSlots[0] ) );
	memcpy( m_szTransfers, rGraph.m_szTransfers, rGraph.m_nPasses * sizeof( m_szTransfers[0] ) );
	memcpy( m_szScopes, rGraph.m_szScopes, rGraph.m_nScopes * sizeof( m_szScopes[0] ) );
	memcpy( m_szInstructions, rGraph.m_szInstructions, rGraph.m_nInstructions * sizeof( m_szInstructions[0] ) );
	memcpy( m_szPassScopes, rGraph.m_szPassScopes, rGraph.m_nPasses * sizeof( m_szPassScopes[0] ) );
	m_nExecuteOffsets = rGraph.m_nExecuteOffsets;
	memcpy( m_szExecuteOffsets, rGraph.m_szExecuteOffsets, m_nExecuteOffsets * sizeof( m_szExecuteOffsets[0] ) );
	m_nQueueBatches = rGraph.m_nQueueBatches;
	m_nAsyncPasses = rGraph.m_nAsyncPasses;
	m_nAsyncResources = rGraph.m_nAsyncResources;
	m_nSubresourceRoots = rGraph.m_nSubresourceRoots;
	m_nBarrierRanges = rGraph.m_nBarrierRanges;
	memcpy( m_szBarrierRanges, rGraph.m_szBarrierRanges, m_nBarrierRanges * sizeof( m_szBarrierRanges[0] ) );
	memcpy( m_szQueueBatches, rGraph.m_szQueueBatches, m_nQueueBatches * sizeof( m_szQueueBatches[0] ) );
	m_nLive = rGraph.m_nLive;
	m_nSlots = rGraph.m_nSlots;
	m_nScopes = rGraph.m_nScopes;
	m_nInstructions = rGraph.m_nInstructions;
	m_pScore = rCaps.m_pScore;
	m_pCapabilityIdentity = rCaps.m_pData;
	m_nFlags = capabilityFlags( rCaps );
	m_nRevision = nRevision;
	m_nCostRevision = rCaps.m_nCostRevision;
	m_bValid = true;
}

void SIRRenderFramePlanCache::restore( SIRRenderFrameGraph& rGraph ) const noexcept
{
	for ( uint16_t i = 0; i < rGraph.m_nResources; ++i ) {
		SIRRenderFrameResource& rResource = rGraph.m_szResources[i];
		const ResourcePlan& rPlan = m_szResources[i];
		rResource.m_nUsage = rPlan.m_nUsage;
		rResource.m_iFirst = rPlan.m_iFirst;
		rResource.m_iLast = rPlan.m_iLast;
		rResource.m_iSlot = rPlan.m_iSlot;
		rResource.m_iPhysical = rPlan.m_iPhysical;
		rResource.m_physicalRange = rPlan.m_physicalRange;
	}
	for ( uint16_t i = 0; i < rGraph.m_nAccesses; ++i ) {
		rGraph.m_szAccesses[i].m_nUsage = m_szUsage[i];
	}
	memcpy( rGraph.m_szSlots, m_szSlots, m_nSlots * sizeof( m_szSlots[0] ) );
	memcpy( rGraph.m_szTransfers, m_szTransfers, rGraph.m_nPasses * sizeof( m_szTransfers[0] ) );
	memcpy( rGraph.m_szScopes, m_szScopes, m_nScopes * sizeof( m_szScopes[0] ) );
	memcpy( rGraph.m_szInstructions, m_szInstructions, m_nInstructions * sizeof( m_szInstructions[0] ) );
	memcpy( rGraph.m_szPassScopes, m_szPassScopes, rGraph.m_nPasses * sizeof( m_szPassScopes[0] ) );
	rGraph.m_nExecuteOffsets = m_nExecuteOffsets;
	memcpy( rGraph.m_szExecuteOffsets, m_szExecuteOffsets, m_nExecuteOffsets * sizeof( m_szExecuteOffsets[0] ) );
	rGraph.m_nQueueBatches = m_nQueueBatches;
	rGraph.m_nAsyncPasses = m_nAsyncPasses;
	rGraph.m_nAsyncResources = m_nAsyncResources;
	rGraph.m_nSubresourceRoots = m_nSubresourceRoots;
	rGraph.m_nBarrierRanges = m_nBarrierRanges;
	memcpy( rGraph.m_szBarrierRanges, m_szBarrierRanges, m_nBarrierRanges * sizeof( m_szBarrierRanges[0] ) );
	memcpy( rGraph.m_szQueueBatches, m_szQueueBatches, m_nQueueBatches * sizeof( m_szQueueBatches[0] ) );
	rGraph.m_nLive = m_nLive;
	rGraph.m_nSlots = m_nSlots;
	rGraph.m_nScopes = m_nScopes;
	rGraph.m_nInstructions = m_nInstructions;
	rGraph.buildExecutionBlocks();
	rGraph.m_bPhysicalPlan = true;
	rGraph.m_bCompiled = true;
	rGraph.m_bCacheHit = true;
}

bool SIRRenderFrameGraph::compile( const SIRRenderFrameCapabilities& rCaps, SIRRenderFramePlanCache& rCache, uint64_t nCapabilityRevision ) noexcept
{
	if ( m_bCompiled || m_bCompileFailed ) {
		return false;
	}
	if ( !nCapabilityRevision ) {
		return compile( rCaps );
	}
	if ( rCache.matches( *this, rCaps, nCapabilityRevision ) ) {
		rCache.restore( *this );
		return validatePhysicalPlan( rCaps );
	}
	rCache.clear();
	const bool bKey = rCache.key<true>( *this );
	if ( !compile( rCaps ) ) {
		return false;
	}
	if ( bKey ) {
		rCache.capture( *this, rCaps, nCapabilityRevision );
	}
	return true;
}
