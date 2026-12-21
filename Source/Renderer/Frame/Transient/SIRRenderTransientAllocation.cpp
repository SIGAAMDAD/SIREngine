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

#include <Renderer/Frame/Transient/SIRRenderTransientAllocation.h>
#include <Core/Base/SIRBitOps.h>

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
