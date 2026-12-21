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

#include <Renderer/Frame/SIRRenderTransientResources.h>
#include <cstdlib>
#include <Core/Base/SIRBitOps.h>

SIRRenderTransientResources::SIRRenderTransientResources( const SIRRenderTransientAllocationProvider& rProvider, void *pBackend, uint64_t nBudget ) noexcept
	: m_provider( rProvider ),
	  m_pBackend( pBackend ),
	  m_nBudget( nBudget )
{
}

SIRRenderTransientResources::~SIRRenderTransientResources( void ) noexcept
{
	if ( !shutdown() ) {
		std::abort();
	}
}

bool SIRRenderTransientResources::bindTimeline( const void *pTimeline ) noexcept
{
	if ( !pTimeline || ( m_pTimeline && m_pTimeline != pTimeline ) ) {
		return false;
	}
	m_pTimeline = pTimeline;
	return true;
}

bool SIRRenderTransientResources::collect( uint64_t nObserved ) noexcept
{
	if ( nObserved < m_nObserved || m_iRecording != SIR_RENDER_FRAME_INVALID ) {
		return false;
	}
	m_nObserved = nObserved;
	return true;
}

void SIRRenderTransientResources::clear( Bank& rBank ) noexcept
{
	for ( uint16_t i = 0; i < rBank.m_nObjects; ++i ) {
		Object& rObject = rBank.m_szObjects[i];
		m_provider.m_pDestroyObject( rBank.m_szNativeObjects[i], m_pBackend );
		m_nBytes -= rObject.m_nChargedBytes;
		rBank.m_szNativeObjects[i] = 0;
	}
	for ( uint16_t i = 0; i < rBank.m_nHeaps; ++i ) {
		m_provider.m_pDestroyHeap( rBank.m_szHeaps[i].m_nNative, m_pBackend );
		m_nBytes -= rBank.m_szHeaps[i].m_nBytes;
	}
	rBank.m_nHeaps = 0;
	rBank.m_bAliasLayout = false;
	rBank.m_bHasAliases = false;
	rBank.m_nBytes = 0;
	rBank.m_nObjects = 0;
	rBank.m_nCompletion = 0;
	rBank.m_nBindings = 0;
}

static bool sameSlot( const SIRRenderFrameSlot& rA, const SIRRenderFrameSlot& rB ) noexcept
{
	const SIRRenderFrameTextureDesc& a = rA.m_texture;
	const SIRRenderFrameTextureDesc& b = rB.m_texture;
	return rA.m_desc.m_nCompatibilityKey && rA.m_desc.m_nCompatibilityKey == rB.m_desc.m_nCompatibilityKey && rA.m_desc.m_nBytes == rB.m_desc.m_nBytes &&
		   rA.m_desc.m_nAlignment == rB.m_desc.m_nAlignment && rA.m_nUsage == rB.m_nUsage && a.m_nFormat == b.m_nFormat && a.m_nWidth == b.m_nWidth &&
		   a.m_nHeight == b.m_nHeight && a.m_nLayers == b.m_nLayers && a.m_nMipLevels == b.m_nMipLevels && a.m_nSamples == b.m_nSamples &&
		   a.m_eAspect == b.m_eAspect;
}

bool SIRRenderTransientResources::matches( const Bank& rBank, SIRSpan<const SIRRenderFrameSlot> slots, bool bAlias ) const noexcept
{
	if ( rBank.m_nObjects != slots.size() || rBank.m_bAliasLayout != bAlias ) {
		return false;
	}
	for ( uint16_t i = 0; i < rBank.m_nObjects; ++i ) {
		const SIRRenderFrameSlot& rSlot = rBank.m_szObjects[i].m_slot;
		if ( !sameSlot( rSlot, slots[i] ) ) {
			return false;
		}
		if ( bAlias && ( rSlot.m_iFirst != slots[i].m_iFirst || rSlot.m_iLast != slots[i].m_iLast ) ) {
			return false;
		}
	}
	return true;
}

void SIRRenderTransientResources::validateObjectIdentity( uint64_t nNative, SIRSpan<const SIRRenderFrameResource> resources ) const noexcept
{
	for ( uint16_t j = 0; j < SIR_RENDER_TRANSIENT_BANK_COUNT; ++j ) {
		const Bank& rOther = m_szBanks[j];
		for ( uint16_t k = 0; k < rOther.m_nObjects; ++k ) {
			if ( rOther.m_szNativeObjects[k] == nNative ) {
				std::abort();
			}
		}
	}
	for ( uint16_t j = 0; j < resources.size(); ++j ) {
		if ( resources[j].m_nImported == nNative ) {
			std::abort();
		}
	}
}

bool SIRRenderTransientResources::realizeObjects(
	Bank& rBank,
	SIRSpan<const SIRRenderFrameSlot> slots,
	SIRSpan<const SIRRenderFrameResource> resources,
	const SIRRenderTransientAllocationPlan& rAllocation
) noexcept
{
	for ( uint16_t i = 0; i < slots.size(); ++i ) {
		const SIRRenderFrameSlot& rSlot = slots[i];
		const SIRRenderTransientAllocationPlan::Slot& rPlan = rAllocation.m_szSlots[i];
		const uint64_t nRequired = rPlan.m_requirements.m_nBytes;
		uint64_t nCharged = nRequired;
		SIRRenderTransientPlacement placement{};
		if ( rPlan.m_iHeap != SIR_RENDER_FRAME_INVALID ) {
			placement = { rBank.m_szHeaps[rPlan.m_iHeap].m_nNative, rPlan.m_nOffset };
			placement.m_bAliased = rPlan.m_bAliased;
			if ( rPlan.m_iPreviousSlot != SIR_RENDER_FRAME_INVALID ) {
				if ( rPlan.m_iPreviousSlot >= i ) {
					return false;
				}
				placement.m_nPreviousObject = rBank.m_szNativeObjects[rPlan.m_iPreviousSlot];
			}
			rBank.m_bHasAliases |= placement.m_bAliased;
			nCharged = 0;
		}
		const uint64_t nNative = m_provider.m_pCreateObject( rSlot, rPlan.m_requirements, placement, m_pBackend );
		if ( !nNative ) {
			return false;
		}
		validateObjectIdentity( nNative, resources );
		rBank.m_szNativeObjects[rBank.m_nObjects] = nNative;
		rBank.m_szObjects[rBank.m_nObjects++] = { rSlot, placement, nRequired, nCharged };
		m_nBytes += nCharged;
		rBank.m_nBytes += nCharged;
	}
	return true;
}

bool SIRRenderTransientResources::realize(
	Bank& rBank,
	SIRSpan<const SIRRenderFrameSlot> slots,
	SIRSpan<const SIRRenderFrameResource> resources,
	const SIRRenderTransientAllocationPlan& rAllocation
) noexcept
{
	for ( uint16_t i = 0; i < rAllocation.m_nHeaps; ++i ) {
		const SIRRenderTransientHeapDesc& rDesc = rAllocation.m_szHeaps[i];
		const uint64_t nHeap = m_provider.m_pCreateHeap( rDesc, m_pBackend );
		if ( !nHeap ) {
			clear( rBank );
			return false;
		}
		for ( uint16_t j = 0; j < SIR_RENDER_TRANSIENT_BANK_COUNT; ++j ) {
			const Bank& rOther = m_szBanks[j];
			for ( uint16_t k = 0; k < rOther.m_nHeaps; ++k ) {
				if ( rOther.m_szHeaps[k].m_nNative == nHeap ) {
					std::abort();
				}
			}
		}
		rBank.m_szHeaps[rBank.m_nHeaps++] = { nHeap, rDesc.m_nBytes };
		m_nBytes += rDesc.m_nBytes;
		rBank.m_nBytes += rDesc.m_nBytes;
	}
	if ( !realizeObjects( rBank, slots, resources, rAllocation ) ) {
		clear( rBank );
		return false;
	}
	return true;
}

bool SIRRenderTransientResources::prepareAllocation(
	uint16_t iBank,
	SIRSpan<const SIRRenderFrameSlot> slots,
	SIRSpan<const SIRRenderFrameResource> resources,
	bool bAlias
) noexcept
{
	SIRRenderTransientAllocationPlan plan;
	if ( !plan.build( slots, m_provider, m_pBackend, bAlias ) ) {
		return false;
	}
	const uint64_t nRequired = plan.m_nBytes;
	uint64_t nPinned = m_nBytes;
	for ( uint16_t i = 0; i < SIR_RENDER_TRANSIENT_BANK_COUNT; ++i ) {
		if ( m_szBanks[i].m_nCompletion <= m_nObserved ) {
			nPinned -= m_szBanks[i].m_nBytes;
		}
	}
	// Reject before eviction or native allocation when even all completed
	// banks would not free sufficient space. Keep unaffected caches warm.
	if ( nRequired > m_nBudget - nPinned ) {
		return false;
	}
	Bank& rBank = m_szBanks[iBank];
	clear( rBank );
	for ( uint16_t i = 0; i < SIR_RENDER_TRANSIENT_BANK_COUNT && nRequired > m_nBudget - m_nBytes; ++i ) {
		if ( i != iBank && m_szBanks[i].m_nCompletion <= m_nObserved ) {
			clear( m_szBanks[i] );
		}
	}
	if ( !realize( rBank, slots, resources, plan ) ) {
		return false;
	}
	rBank.m_bAliasLayout = bAlias;
	return true;
}

bool SIRRenderTransientResources::bind( const SIRRenderFrameGraph& rGraph, Bank& rBank ) noexcept
{
	const SIRSpan<const SIRRenderFrameResource> resources = rGraph.resources();
	for ( uint16_t i = 0; i < resources.size(); ++i ) {
		const SIRRenderFrameResource& rResource = resources[i];
		rBank.m_szBindings[i] = {};
		if ( rResource.m_iFirst == SIR_RENDER_FRAME_INVALID && !rResource.m_bPresent && !rResource.m_bExported ) {
			continue;
		}
		if ( rResource.m_iPhysical >= resources.size() ) {
			return false;
		}
		const SIRRenderFrameResource& rRoot = resources[rResource.m_iPhysical];
		if ( rRoot.m_iPhysical != rResource.m_iPhysical ) {
			return false;
		}
		uint64_t nNative = rRoot.m_nImported;
		if ( !nNative ) {
			if ( rResource.m_bExported || rRoot.m_iSlot >= rBank.m_nObjects ) {
				return false;
			}
			nNative = rBank.m_szNativeObjects[rRoot.m_iSlot];
		}
		rBank.m_szBindings[i] = { nNative, rResource.m_physicalRange };
	}
	rBank.m_nBindings = uint16_t( resources.size() );
	return true;
}

bool SIRRenderTransientResources::validateImports( const SIRRenderFrameGraph& rGraph ) const noexcept
{
	for ( const SIRRenderFrameResource& rResource : rGraph.resources() ) {
		const uint64_t nNative = rResource.m_nImported;
		if ( !nNative ) {
			continue;
		}
		for ( uint16_t j = 0; j < SIR_RENDER_TRANSIENT_BANK_COUNT; ++j ) {
			const Bank& rBank = m_szBanks[j];
			for ( uint16_t k = 0; k < rBank.m_nObjects; ++k ) {
				if ( rBank.m_szNativeObjects[k] == nNative ) {
					return false;
				}
			}
		}
	}
	return true;
}

bool SIRRenderTransientResources::prepare( const SIRRenderFrameGraph& rGraph, uint64_t nCompletion, SIRSpan<const SIRResourceLease> leases ) noexcept
{
	if ( m_iRecording != SIR_RENDER_FRAME_INVALID || !m_provider.m_pDestroyObject ) {
		return false;
	}
	if ( !m_provider.m_pQuery || !m_provider.m_pCreateObject ) {
		return false;
	}
	if ( nCompletion <= m_nObserved || nCompletion <= m_nLastSubmission ) {
		return false;
	}
	if ( !rGraph.isReadyForRecording( leases ) ) {
		return false;
	}
	if ( !validateImports( rGraph ) ) {
		return false;
	}
	// An exported transient has no known external lifetime. Require its
	// owner to import persistent storage instead of borrowing this pool.
	const SIRSpan<const SIRRenderFrameResource> resources = rGraph.resources();
	for ( uint16_t i = 0; i < resources.size(); ++i ) {
		const SIRRenderFrameResource& rResource = resources[i];
		if ( rResource.m_bExported && !resources[rResource.m_iPhysical].isImported() ) {
			return false;
		}
	}
	const SIRSpan<const SIRRenderFrameSlot> slots = rGraph.slots();
	const bool bAlias = m_provider.m_bAliasHeaps && !rGraph.hasAsyncCompute();
	uint16_t iBank = SIR_RENDER_FRAME_INVALID;
	for ( uint16_t i = 0; i < SIR_RENDER_TRANSIENT_BANK_COUNT; ++i ) {
		const Bank& rBank = m_szBanks[i];
		if ( rBank.m_nCompletion > m_nObserved ) {
			continue;
		}
		if ( matches( rBank, slots, bAlias ) ) {
			iBank = i;
			break;
		}
		if ( iBank == SIR_RENDER_FRAME_INVALID || !rBank.m_nObjects ) {
			iBank = i;
		}
	}
	if ( iBank == SIR_RENDER_FRAME_INVALID ) {
		return false;
	}
	Bank& rBank = m_szBanks[iBank];
	if ( !matches( rBank, slots, bAlias ) && !prepareAllocation( iBank, slots, resources, bAlias ) ) {
		return false;
	}
	if ( !bind( rGraph, rBank ) ) {
		return false;
	}
	m_iRecording = iBank;
	m_nRecordingCompletion = nCompletion;
	return true;
}

SIRSpan<const SIRRenderFrameNativeBinding> SIRRenderTransientResources::bindings( void ) const noexcept
{
	if ( m_iRecording == SIR_RENDER_FRAME_INVALID ) {
		return {};
	}
	const Bank& rBank = m_szBanks[m_iRecording];
	return SIRSpan<const SIRRenderFrameNativeBinding>( rBank.m_szBindings, rBank.m_nBindings );
}

bool SIRRenderTransientResources::finish( uint64_t nCompletion ) noexcept
{
	if ( m_iRecording == SIR_RENDER_FRAME_INVALID ) {
		return false;
	}
	if ( nCompletion && nCompletion != m_nRecordingCompletion ) {
		return false;
	}
	m_szBanks[m_iRecording].m_nCompletion = nCompletion;
	if ( nCompletion ) {
		m_nLastSubmission = nCompletion;
	}
	m_iRecording = SIR_RENDER_FRAME_INVALID;
	m_nRecordingCompletion = 0;
	return true;
}

bool SIRRenderTransientResources::shutdown( void ) noexcept
{
	if ( m_iRecording != SIR_RENDER_FRAME_INVALID ) {
		return false;
	}
	for ( uint16_t i = 0; i < SIR_RENDER_TRANSIENT_BANK_COUNT; ++i ) {
		if ( m_szBanks[i].m_nCompletion > m_nObserved ) {
			return false;
		}
	}
	for ( uint16_t i = 0; i < SIR_RENDER_TRANSIENT_BANK_COUNT; ++i ) {
		clear( m_szBanks[i] );
	}
	return true;
}

bool SIRRenderTransientResources::trimIdle( uint64_t nTargetBytes ) noexcept
{
	if ( m_iRecording != SIR_RENDER_FRAME_INVALID ) {
		return false;
	}
	uint64_t nPinned = m_nBytes;
	for ( uint16_t i = 0; i < SIR_RENDER_TRANSIENT_BANK_COUNT; ++i ) {
		if ( m_szBanks[i].m_nCompletion <= m_nObserved ) {
			nPinned -= m_szBanks[i].m_nBytes;
		}
	}
	if ( nTargetBytes < nPinned ) {
		return false;
	}
	for ( uint16_t i = 0; i < SIR_RENDER_TRANSIENT_BANK_COUNT && m_nBytes > nTargetBytes; ++i ) {
		if ( m_szBanks[i].m_nCompletion <= m_nObserved ) {
			clear( m_szBanks[i] );
		}
	}
	return true;
}

bool SIRRenderTransientResources::slotPlacement( uint16_t iSlot, SIRRenderTransientPlacement& rPlacement, uint64_t& rBytes ) const noexcept
{
	if ( m_iRecording == SIR_RENDER_FRAME_INVALID || iSlot >= m_szBanks[m_iRecording].m_nObjects ) {
		return false;
	}
	const Object& rObject = m_szBanks[m_iRecording].m_szObjects[iSlot];
	rPlacement = rObject.m_placement;
	rBytes = rObject.m_nRequiredBytes;
	return true;
}

bool SIRRenderTransientResources::hasAliasedPlacements( void ) const noexcept
{
	return m_iRecording != SIR_RENDER_FRAME_INVALID && m_szBanks[m_iRecording].m_bHasAliases;
}

static bool powerOfTwo( uint64_t nValue ) noexcept
{
	return nValue && !( nValue & ( nValue - 1 ) );
}

static bool alignedSize( uint64_t nValue, uint64_t nAlignment, uint64_t& rResult ) noexcept
{
	const uint64_t nMask = nAlignment - 1;
	if ( nValue > UINT64_MAX - nMask ) {
		return false;
	}
	rResult = ( nValue + nMask ) & ~nMask;
	return true;
}

static bool addBytes( uint64_t& rTotal, uint64_t nBytes ) noexcept
{
	if ( nBytes > UINT64_MAX - rTotal ) {
		return false;
	}
	rTotal += nBytes;
	return true;
}

bool SIRRenderTransientAllocationPlan::build(
	SIRSpan<const SIRRenderFrameSlot> slots,
	const SIRRenderTransientAllocationProvider& rProvider,
	void *pBackend,
	bool bAllowAlias
) noexcept
{
	m_nBytes = 0;
	m_nHeaps = 0;
	m_nSlots = 0;
	if ( slots.size() > SIR_RENDER_FRAME_MAX_RESOURCES || !rProvider.m_pQuery ) {
		return false;
	}
	if ( !rProvider.m_pCreateObject || !rProvider.m_pDestroyObject || bool( rProvider.m_pCreateHeap ) != bool( rProvider.m_pDestroyHeap ) ) {
		return false;
	}
	uint64_t nPending = 0;
	for ( uint16_t i = 0; i < slots.size(); ++i ) {
		Slot& rSlot = m_szSlots[i];
		rSlot = {};
		SIRRenderTransientRequirements& rReq = rSlot.m_requirements;
		if ( !rProvider.m_pQuery( slots[i], rReq, pBackend ) ) {
			return false;
		}
		if ( !rReq.m_nBytes || !powerOfTwo( rReq.m_nAlignment ) || !powerOfTwo( rReq.m_nHeapAlignment ) ) {
			return false;
		}
		if ( rReq.m_bDedicated || !rProvider.m_pCreateHeap ) {
			if ( !addBytes( m_nBytes, rReq.m_nBytes ) ) {
				return false;
			}
		} else {
			nPending |= uint64_t( 1 ) << i;
		}
	}
	// Serial lifetimes can reuse physical ranges even for different native
	// objects. Each region has one occupant at a time; never split a region.
	// Async plans disable this cross-slot reuse until queue-aware placement.
	const bool bAlias = bAllowAlias && rProvider.m_bAliasHeaps;

	struct Region
	{
		uint64_t m_nOffset;
		uint64_t m_nBytes;
		uint16_t m_iHeap;
		uint16_t m_iLastSlot;
	};

	Region szRegions[SIR_RENDER_FRAME_MAX_RESOURCES];
	uint16_t nRegions = 0;
	uint64_t szMinimum[SIR_RENDER_FRAME_MAX_RESOURCES]{};
	while ( nPending ) {
		uint16_t iBest = uint16_t( SIRBitOps::firstBit( nPending ) );
		for ( uint64_t nMask = nPending & ( nPending - 1 ); nMask; nMask &= nMask - 1 ) {
			const uint16_t i = uint16_t( SIRBitOps::firstBit( nMask ) );
			const bool bEarlier = slots[i].m_iFirst < slots[iBest].m_iFirst;
			const bool bAligned = m_szSlots[i].m_requirements.m_nAlignment > m_szSlots[iBest].m_requirements.m_nAlignment;
			if ( bAlias ? bEarlier : bAligned ) {
				iBest = i;
			}
		}
		nPending &= ~( uint64_t( 1 ) << iBest );
		Slot& rSlot = m_szSlots[iBest];
		const SIRRenderTransientRequirements& rReq = rSlot.m_requirements;
		uint16_t iHeap = 0;
		for ( ; iHeap < m_nHeaps; ++iHeap ) {
			if ( m_szHeaps[iHeap].m_nHeapClass == rReq.m_nHeapClass ) {
				break;
			}
		}
		if ( iHeap == m_nHeaps ) {
			m_szHeaps[m_nHeaps++] = { 0, 1, rReq.m_nHeapClass };
		}
		SIRRenderTransientHeapDesc& rHeap = m_szHeaps[iHeap];
		uint16_t iRegion = SIR_RENDER_FRAME_INVALID;
		if ( bAlias && rReq.m_bAliasable ) {
			for ( uint16_t j = 0; j < nRegions; ++j ) {
				const Region& rRegion = szRegions[j];
				if ( rRegion.m_iHeap != iHeap || rReq.m_nBytes > rRegion.m_nBytes ) {
					continue;
				}
				if ( rRegion.m_nOffset & ( rReq.m_nAlignment - 1 ) ) {
					continue;
				}
				if ( slots[rRegion.m_iLastSlot].m_iLast >= slots[iBest].m_iFirst ) {
					continue;
				}
				if ( !m_szSlots[rRegion.m_iLastSlot].m_requirements.m_bAliasable ) {
					continue;
				}
				if ( iRegion == SIR_RENDER_FRAME_INVALID || rRegion.m_nBytes < szRegions[iRegion].m_nBytes ) {
					iRegion = j;
				}
			}
		}
		if ( iRegion != SIR_RENDER_FRAME_INVALID ) {
			Region& rRegion = szRegions[iRegion];
			Slot& rPrevious = m_szSlots[rRegion.m_iLastSlot];
			rPrevious.m_bAliased = true;
			rSlot.m_bAliased = true;
			rSlot.m_nOffset = rRegion.m_nOffset;
			// Different extents may overlap older occupants; use a conservative
			// unknown-before alias barrier for this activation.
			if ( rPrevious.m_requirements.m_nBytes == rReq.m_nBytes ) {
				rSlot.m_iPreviousSlot = rRegion.m_iLastSlot;
			}
			rRegion.m_iLastSlot = iBest;
		} else {
			if ( !alignedSize( rHeap.m_nBytes, rReq.m_nAlignment, rSlot.m_nOffset ) ) {
				return false;
			}
			rHeap.m_nBytes = rSlot.m_nOffset;
			if ( !addBytes( rHeap.m_nBytes, rReq.m_nBytes ) ) {
				return false;
			}
			szRegions[nRegions++] = { rSlot.m_nOffset, rReq.m_nBytes, iHeap, iBest };
		}
		rSlot.m_iHeap = iHeap;
		if ( rHeap.m_nAlignment < rReq.m_nAlignment ) {
			rHeap.m_nAlignment = rReq.m_nAlignment;
		}
		if ( rHeap.m_nAlignment < rReq.m_nHeapAlignment ) {
			rHeap.m_nAlignment = rReq.m_nHeapAlignment;
		}
		if ( szMinimum[iHeap] < rReq.m_nMinimumHeapBytes ) {
			szMinimum[iHeap] = rReq.m_nMinimumHeapBytes;
		}
	}
	for ( uint16_t i = 0; i < m_nHeaps; ++i ) {
		SIRRenderTransientHeapDesc& rHeap = m_szHeaps[i];
		if ( rHeap.m_nBytes < szMinimum[i] ) {
			rHeap.m_nBytes = szMinimum[i];
		}
		if ( !alignedSize( rHeap.m_nBytes, rHeap.m_nAlignment, rHeap.m_nBytes ) || !addBytes( m_nBytes, rHeap.m_nBytes ) ) {
			return false;
		}
	}
	m_nSlots = uint16_t( slots.size() );
	return true;
}
