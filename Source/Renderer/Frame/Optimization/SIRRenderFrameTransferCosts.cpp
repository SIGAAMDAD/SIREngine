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

#include <Renderer/Frame/Optimization/SIRRenderFrameTransferCosts.h>

static bool sameTexture( const SIRRenderFrameTextureDesc& a, const SIRRenderFrameTextureDesc& b ) noexcept
{
	return a.m_nFormat == b.m_nFormat && a.m_nWidth == b.m_nWidth && a.m_nHeight == b.m_nHeight && a.m_nLayers == b.m_nLayers &&
		   a.m_nMipLevels == b.m_nMipLevels && a.m_nSamples == b.m_nSamples && a.m_eAspect == b.m_eAspect;
}

static bool sameRange( const SIRRenderFrameSubresource& a, const SIRRenderFrameSubresource& b ) noexcept
{
	return a.m_iMip == b.m_iMip && a.m_iLayer == b.m_iLayer;
}

static bool sameQuery( const SIRRenderFrameTransferQuery& a, const SIRRenderFrameTransferQuery& b ) noexcept
{
	const SIRRenderFrameTransferDesc& x = a.m_transfer.m_desc;
	const SIRRenderFrameTransferDesc& y = b.m_transfer.m_desc;
	return x.m_eOperation == y.m_eOperation && x.m_eFilter == y.m_eFilter && x.m_nShaderOperation == y.m_nShaderOperation &&
		   x.m_bAllowRetarget == y.m_bAllowRetarget && sameRange( x.m_source, y.m_source ) && sameRange( x.m_destination, y.m_destination ) &&
		   sameTexture( a.m_source, b.m_source ) && sameTexture( a.m_destination, b.m_destination ) && a.m_nSourceUsage == b.m_nSourceUsage &&
		   a.m_nDestinationUsage == b.m_nDestinationUsage;
}

static uint64_t medianCost( const uint64_t *pSamples ) noexcept
{
	uint64_t szSorted[SIR_RENDER_TRANSFER_COST_SAMPLES];
	for ( uint8_t i = 0; i < SIR_RENDER_TRANSFER_COST_SAMPLES; ++i ) {
		uint8_t j = i;
		while ( j && szSorted[j - 1] > pSamples[i] ) {
			szSorted[j] = szSorted[j - 1];
			--j;
		}
		szSorted[j] = pSamples[i];
	}
	return szSorted[SIR_RENDER_TRANSFER_COST_SAMPLES / 2];
}

SIRRenderFrameTransferCosts::SIRRenderFrameTransferCosts( const SIRRenderFrameCapabilities& rBase ) noexcept
	: m_base( rBase )
{
}

bool SIRRenderFrameTransferCosts::reset( const SIRRenderFrameCapabilities& rBase ) noexcept
{
	if ( m_nRevision == UINT64_MAX || rBase.m_pScore == score ) {
		return false;
	}
	m_base = rBase;
	m_nEntries = 0;
	m_iReplace = 0;
	++m_nRevision;
	return true;
}

uint16_t SIRRenderFrameTransferCosts::find( const SIRRenderFrameTransferQuery& rQuery, SIRRenderFrameTransferMethod eMethod ) const noexcept
{
	for ( uint16_t i = 0; i < m_nEntries; ++i ) {
		const Entry& rEntry = m_szEntries[i];
		if ( rEntry.m_eMethod == eMethod && sameQuery( rEntry.m_query, rQuery ) ) {
			return i;
		}
	}
	return SIR_RENDER_FRAME_INVALID;
}

bool SIRRenderFrameTransferCosts::observe( const SIRRenderFrameTransferQuery& rQuery, SIRRenderFrameTransferMethod eMethod, uint64_t nNanoseconds ) noexcept
{
	if ( m_nRevision == UINT64_MAX || nNanoseconds == UINT64_MAX || !m_base.m_pScore ) {
		return false;
	}
	if ( eMethod == SIRRenderFrameTransferMethod::None || eMethod > SIRRenderFrameTransferMethod::ComputeShader || m_base.m_pScore == score ) {
		return false;
	}
	if ( m_base.m_pScore( rQuery, eMethod, m_base.m_pData ) == UINT64_MAX ) {
		return false;
	}
	uint16_t iEntry = find( rQuery, eMethod );
	bool bChanged = false;
	if ( iEntry == SIR_RENDER_FRAME_INVALID ) {
		if ( m_nEntries < SIR_RENDER_TRANSFER_COST_CAPACITY ) {
			iEntry = m_nEntries++;
		} else {
			iEntry = m_iReplace;
			m_iReplace = uint16_t( ( m_iReplace + 1 ) % SIR_RENDER_TRANSFER_COST_CAPACITY );
			bChanged = m_szEntries[iEntry].m_nMedian != UINT64_MAX;
		}
		Entry& rEntry = m_szEntries[iEntry];
		rEntry.m_query = rQuery;
		rEntry.m_eMethod = eMethod;
		rEntry.m_nMedian = UINT64_MAX;
		rEntry.m_nSamples = 0;
		rEntry.m_iNext = 0;
	}
	Entry& rEntry = m_szEntries[iEntry];
	rEntry.m_szSamples[rEntry.m_iNext] = nNanoseconds;
	rEntry.m_iNext = uint8_t( ( rEntry.m_iNext + 1 ) % SIR_RENDER_TRANSFER_COST_SAMPLES );
	if ( rEntry.m_nSamples < SIR_RENDER_TRANSFER_COST_SAMPLES ) {
		++rEntry.m_nSamples;
	}
	if ( rEntry.m_nSamples == SIR_RENDER_TRANSFER_COST_SAMPLES ) {
		const uint64_t nMedian = medianCost( rEntry.m_szSamples );
		bChanged |= rEntry.m_nMedian != nMedian;
		rEntry.m_nMedian = nMedian;
	}
	if ( bChanged ) {
		++m_nRevision;
	}
	return true;
}

uint64_t SIRRenderFrameTransferCosts::score( const SIRRenderFrameTransferQuery& rQuery, SIRRenderFrameTransferMethod eMethod, void *pData ) noexcept
{
	const SIRRenderFrameTransferCosts& rModel = *static_cast<const SIRRenderFrameTransferCosts *>( pData );
	if ( !rModel.m_base.m_pScore || rModel.m_base.m_pScore == score ) {
		return UINT64_MAX;
	}
	const uint64_t nFallback = rModel.m_base.m_pScore( rQuery, eMethod, rModel.m_base.m_pData );
	if ( nFallback == UINT64_MAX ) {
		return nFallback; // Observations cannot grant a forbidden capability.
	}
	const uint16_t iEntry = rModel.find( rQuery, eMethod );
	if ( iEntry != SIR_RENDER_FRAME_INVALID && rModel.m_szEntries[iEntry].m_nMedian != UINT64_MAX ) {
		return rModel.m_szEntries[iEntry].m_nMedian;
	}
	return nFallback;
}

bool SIRRenderFrameTransferCosts::validate( const SIRRenderFrameGraph& rGraph, void *pData ) noexcept
{
	const SIRRenderFrameTransferCosts& rModel = *static_cast<const SIRRenderFrameTransferCosts *>( pData );
	return rModel.m_base.m_pValidatePlan && rModel.m_base.m_pValidatePlan != validate && rModel.m_base.m_pValidatePlan( rGraph, rModel.m_base.m_pData );
}

SIRRenderFrameCapabilities SIRRenderFrameTransferCosts::capabilities( void ) noexcept
{
	SIRRenderFrameCapabilities caps = m_base;
	caps.m_pData = this;
	caps.m_pScore = score;
	caps.m_pValidatePlan = m_base.m_pValidatePlan ? validate : nullptr;
	caps.m_nCostRevision = m_nRevision;
	return caps;
}
