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

#include <Core/Strings/Interning/SIRStringPoolInternal.h>

bool SIRStringPool::tryAcquireHot( uint32_t index, uint32_t atomId, SIRStringLease& lease ) const noexcept
{
	const uint32_t hot = hotSlot( index );
	if ( hot == 0 || hot > m_nCacheSlots ) {
		return false;
	}
	SIRStringPoolCacheSlot& slot = m_pCache[hot - 1];
	if ( slot.nAtomId.load( std::memory_order_acquire ) != atomId ) {
		return false;
	}
	uint32_t pins = slot.nPins.load( std::memory_order_acquire );
	while ( pins < UINT32_MAX - 1 ) {
		if ( slot.nPins.compare_exchange_weak( pins, pins + 1, std::memory_order_acq_rel, std::memory_order_acquire ) ) {
			if ( slot.nAtomId.load( std::memory_order_acquire ) != atomId ) {
				slot.nPins.fetch_sub( 1, std::memory_order_acq_rel );
				return false;
			}
			lease.bind( const_cast<SIRStringPool *>( this ), { hot - 1, atomId, slot.nGeneration, slot.pszData, slot.nBytes } );
			return true;
		}
	}
	return false;
}

SIRStringStatus SIRStringPool::acquireTiered( uint32_t nIndex, SIRStringAtom atom, SIRStringLease& lease ) noexcept
{
	m_cacheLock.lock();
	if ( tryAcquireHot( nIndex, atom.getId(), lease ) ) {
		m_cacheLock.unlock();
		return SIRStringStatus::StringOk;
	}
	const uint32_t nBytes = entryLength( nIndex );
	uint32_t nVictim = m_nCacheSlots;
	uint32_t nSelectedTier = SIR_STRING_CACHE_TIER_COUNT;
	uint32_t nTargetActive = 0;
	for ( uint32_t iTier = 0; iTier < SIR_STRING_CACHE_TIER_COUNT; ++iTier ) {
		if ( nBytes > m_nTierBytes[iTier] || m_nTierSlots[iTier] == 0 ) {
			continue;
		}
		const uint32_t nStart = m_nTierStart[iTier];
		const uint32_t nSlots = m_nTierSlots[iTier];
		nTargetActive = m_nActiveTierSlots[iTier];
		if ( m_nTierNext[iTier] < nSlots ) {
			if ( m_nTierNext[iTier] >= nTargetActive ) {
				nTargetActive = grownBudget( nTargetActive, m_nTierNext[iTier] + 1, nSlots );
			}
			if ( m_nTierNext[iTier] < nTargetActive ) {
				const uint32_t iSlot = nStart + m_nTierNext[iTier];
				uint32_t nExpected = 0;
				if ( m_pCache[iSlot].nPins.compare_exchange_strong( nExpected, UINT32_MAX, std::memory_order_acq_rel, std::memory_order_acquire ) ) {
					nVictim = iSlot;
					nSelectedTier = iTier;
					break;
				}
			}
		}
		/* Reuse only slots already made active. When the first class is
		   fully pinned, a larger compatible class can absorb the miss. */
		for ( uint32_t nProbe = 0; nProbe < m_nTierNext[iTier]; ++nProbe ) {
			const uint32_t iLocal = ( m_nTierCursor[iTier] + nProbe ) % nSlots;
			const uint32_t iSlot = nStart + iLocal;
			uint32_t nExpected = 0;
			if ( m_pCache[iSlot].nPins.compare_exchange_strong( nExpected, UINT32_MAX, std::memory_order_acq_rel, std::memory_order_acquire ) ) {
				nVictim = iSlot;
				nSelectedTier = iTier;
				break;
			}
		}
		if ( nVictim != m_nCacheSlots ) {
			break;
		}
	}
	if ( nVictim == m_nCacheSlots ) {
		m_cacheLock.unlock();
		return nBytes > m_nTierBytes[SIR_STRING_CACHE_TIER_COUNT - 1] ? SIRStringStatus::StringOutputTooSmall : SIRStringStatus::StringAllSlotsPinned;
	}
	SIRStringPoolCacheSlot& slot = m_pCache[nVictim];
	const uint32_t nOldId = slot.nAtomId.load( std::memory_order_relaxed );
	clearHotAtom( nOldId );
	slot.nAtomId.store( 0, std::memory_order_release );
	uint32_t nWritten = 0;
	if ( !decodeEntry( nIndex, slot.pszData, static_cast<size_t>( slot.nCapacity ) + 1, nWritten ) ) {
		slot.nPins.store( 0, std::memory_order_release );
		m_cacheLock.unlock();
		return SIRStringStatus::StringCorruptCatalog;
	}
	slot.nBytes = nWritten;
	++slot.nGeneration;
	if ( slot.nGeneration == 0 ) {
		++slot.nGeneration;
	}
	if ( nOldId == 0 ) {
		++m_nTierNext[nSelectedTier];
	}
	m_nActiveTierSlots[nSelectedTier] = nTargetActive;
	m_nTierCursor[nSelectedTier] = ( nVictim - m_nTierStart[nSelectedTier] + 1 ) % m_nTierSlots[nSelectedTier];
	slot.nAtomId.store( atom.getId(), std::memory_order_release );
	slot.nPins.store( 1, std::memory_order_release );
	setHotSlot( nIndex, nVictim + 1 );
	lease.bind( this, { nVictim, atom.getId(), slot.nGeneration, slot.pszData, nWritten } );
	m_cacheLock.unlock();
	return SIRStringStatus::StringOk;
}

SIRStringStatus SIRStringPool::acquire( SIRStringAtom atom, SIRStringLease& lease ) noexcept
{
	if ( lease.m_pPool == this && lease.m_nAtomId == atom.getId() ) {
		return SIRStringStatus::StringOk;
	}
	lease.release();
	const SIRStringRegistryGuard guard( m_registryLock );
	uint32_t index = 0;
	if ( !isInitialized() ) {
		return SIRStringStatus::StringNotInitialized;
	}
	if ( !resolveIndex( atom, index ) ) {
		return SIRStringStatus::StringInvalidAtom;
	}
	const bool bDynamic = index >= m_nCookedNames;
	const bool bRaw = bDynamic ? !m_pDynamicEntries[index - m_nCookedNames].isEncoded() : ( m_pCooked[index].nFlags & 0xc000U ) == 0x8000U;
	if ( bRaw ) {
		const char *pText;
		uint32_t bytes;
		if ( index >= m_nCookedNames ) {
			const SIRStringPoolDynamicEntry& entry = m_pDynamicEntries[index - m_nCookedNames];
			pText = entry.getData( m_pDynamic );
			bytes = entry.nLength;
		} else {
			const SIRStringPoolCookedEntry& entry = m_pCooked[index];
			pText = reinterpret_cast<const char *>( m_pBlob ) + entry.nOffset;
			bytes = entry.nLength;
		}
		if ( index >= m_nCookedNames ) {
			if ( !retainLocked( index ) ) {
				return SIRStringStatus::StringCapacityExhausted;
			}
			lease.bind( this, { SIR_OWNED_TEXT_SLOT, atom.getId(), atom.getId(), pText, bytes } );
		} else {
			lease.bind( this, { SIR_DIRECT_TEXT_SLOT, atom.getId(), 0, pText, bytes } );
		}
		m_nDirectLeases.fetch_add( 1, std::memory_order_acq_rel );
		return SIRStringStatus::StringOk;
	}
	if ( bDynamic && !retainLocked( index ) ) {
		return SIRStringStatus::StringCapacityExhausted;
	}
	const SIRStringStatus eStatus = acquireEncoded( index, atom, lease );
	if ( bDynamic && eStatus != SIRStringStatus::StringOk ) {
		releaseLocked( index );
	}
	return eStatus;
}

SIRStringStatus SIRStringPool::acquireEncoded( uint32_t index, SIRStringAtom atom, SIRStringLease& lease ) noexcept
{
	if ( tryAcquireHot( index, atom.getId(), lease ) ) {
		return SIRStringStatus::StringOk;
	}
	if ( m_bTieredCache ) {
		return acquireTiered( index, atom, lease );
	}
	m_cacheLock.lock();
	if ( tryAcquireHot( index, atom.getId(), lease ) ) {
		m_cacheLock.unlock();
		return SIRStringStatus::StringOk;
	}
	const uint32_t bytes = entryLength( index );
	uint32_t victim = m_nCacheSlots;
	uint32_t nTargetShortSlots = m_nActiveShortSlots;
	uint32_t nTargetLongSlots = m_nActiveLongSlots;
	/* The cache lock exclusively owns these virgin cursors. Until its
	   first successful decode a slot has no published atom and cannot
	   be pinned by another thread. Selecting one is constant time. */
	if ( bytes <= m_nShortBytes && m_nNextUnusedShort < m_nShortSlots ) {
		if ( m_nNextUnusedShort >= nTargetShortSlots ) {
			nTargetShortSlots = grownBudget( nTargetShortSlots, m_nNextUnusedShort + 1, m_nShortSlots );
		}
		if ( m_nNextUnusedShort < nTargetShortSlots ) {
			victim = m_nNextUnusedShort;
		}
	}
	if ( victim == m_nCacheSlots && bytes <= m_nLongBytes && m_nNextUnusedLong < m_nCacheSlots ) {
		const uint32_t nLongUsed = m_nNextUnusedLong - m_nShortSlots;
		if ( nLongUsed >= nTargetLongSlots ) {
			nTargetLongSlots = grownBudget( nTargetLongSlots, nLongUsed + 1, m_nLongSlots );
		}
		if ( nLongUsed < nTargetLongSlots ) {
			victim = m_nNextUnusedLong;
		}
	}
	if ( victim < m_nCacheSlots ) {
		uint32_t expected = 0;
		if ( !m_pCache[victim].nPins.compare_exchange_strong( expected, UINT32_MAX, std::memory_order_acq_rel, std::memory_order_acquire ) ) {
			m_cacheLock.unlock();
			return SIRStringStatus::StringAllSlotsPinned;
		}
	} else {
		/* Once the compatible virgin slots are used, a single circular
		   scan finds an unpinned resident. No speculative empty scan. */
		uint32_t i = m_nCacheCursor;
		for ( uint32_t inspected = 0; inspected < m_nCacheSlots; ++inspected ) {
			if ( ( i >= m_nActiveShortSlots && i < m_nShortSlots ) || i >= m_nShortSlots + m_nActiveLongSlots ) {
				++i;
				if ( i == m_nCacheSlots ) {
					i = 0;
				}
				continue;
			}
			SIRStringPoolCacheSlot& slot = m_pCache[i];
			if ( slot.nCapacity >= bytes ) {
				uint32_t expected = 0;
				if ( slot.nPins.compare_exchange_strong( expected, UINT32_MAX, std::memory_order_acq_rel, std::memory_order_acquire ) ) {
					victim = i;
					break;
				}
			}
			++i;
			if ( i == m_nCacheSlots ) {
				i = 0;
			}
		}
	}
	if ( victim == m_nCacheSlots ) {
		m_cacheLock.unlock();
		return bytes > m_nLongBytes || m_nCacheSlots == 0 ? SIRStringStatus::StringOutputTooSmall : SIRStringStatus::StringAllSlotsPinned;
	}
	SIRStringPoolCacheSlot& slot = m_pCache[victim];
	const uint32_t oldId = slot.nAtomId.load( std::memory_order_relaxed );
	clearHotAtom( oldId );
	slot.nAtomId.store( 0, std::memory_order_release );
	uint32_t written = 0;
	if ( !decodeEntry( index, slot.pszData, static_cast<size_t>( slot.nCapacity ) + 1, written ) ) {
		slot.nPins.store( 0, std::memory_order_release );
		m_cacheLock.unlock();
		return SIRStringStatus::StringCorruptCatalog;
	}
	slot.nBytes = written;
	++slot.nGeneration;
	if ( slot.nGeneration == 0 ) {
		++slot.nGeneration;
	}
	m_nActiveShortSlots = nTargetShortSlots;
	m_nActiveLongSlots = nTargetLongSlots;
	slot.nAtomId.store( atom.getId(), std::memory_order_release );
	slot.nPins.store( 1, std::memory_order_release );
	setHotSlot( index, victim + 1 );
	if ( oldId == 0 ) {
		if ( victim < m_nShortSlots ) {
			++m_nNextUnusedShort;
		} else {
			++m_nNextUnusedLong;
		}
	}
	m_nCacheCursor = victim + 1;
	if ( m_nCacheCursor == m_nCacheSlots ) {
		m_nCacheCursor = 0;
	}
	lease.bind( this, { victim, atom.getId(), slot.nGeneration, slot.pszData, written } );
	m_cacheLock.unlock();
	return SIRStringStatus::StringOk;
}

void SIRStringPool::releaseLease( uint32_t slotIndex, uint32_t generation ) noexcept
{
	if ( slotIndex == SIR_OWNED_TEXT_SLOT ) {
		releaseOwned( SIRStringAtom( generation ) );
		m_nDirectLeases.fetch_sub( 1, std::memory_order_acq_rel );
		return;
	}
	if ( slotIndex == SIR_DIRECT_TEXT_SLOT ) {
		const uint32_t previous = m_nDirectLeases.fetch_sub( 1, std::memory_order_acq_rel );
		SIR_ASSERT( previous != 0 );
		return;
	}
	SIRStringPoolCacheSlot& slot = m_pCache[slotIndex];
	SIR_ASSERT( slot.nGeneration == generation );
	const uint32_t nId = slot.nAtomId.load( std::memory_order_acquire );
	const uint32_t previous = slot.nPins.fetch_sub( 1, std::memory_order_acq_rel );
	SIR_ASSERT( previous != 0 );
	if ( nId < m_nBaseId || nId - m_nBaseId >= m_nCookedNames ) {
		releaseOwned( SIRStringAtom( nId ) );
	}
}


void SIRStringPool::releaseOwnerPin( uint32_t iSlot ) noexcept
{
	// An owner still holds this cache pin, so its slot cannot be evicted
	// or change generation until releaseLease decrements the pin count.
	SIR_ASSERT( iSlot < m_nCacheSlots );
	releaseLease( iSlot, m_pCache[iSlot].nGeneration );
}
