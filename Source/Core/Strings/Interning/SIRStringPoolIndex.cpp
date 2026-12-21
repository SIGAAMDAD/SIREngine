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

uint64_t SIRStringPool::lookupHash( const char *pText, size_t bytes ) noexcept
{
#if SIR_STRING_XXH3_HASH
	return SIRXXH3_64::hashOneShot( reinterpret_cast<const uint8_t *>( pText ), bytes );
#else
	return SIRHashOps::fnv64( pText, bytes );
#endif
}

bool SIRStringPool::isPowerOfTwo( uint32_t value ) noexcept
{
	return SIRArithmeticOps::isPowerOfTwo( value );
}

SIRStringAtom SIRStringPool::makeAtom( uint32_t index ) const noexcept
{
	if ( m_nBaseId == 0 || index >= m_nNames.load( std::memory_order_relaxed ) ) {
		return SIRStringAtom();
	}
	if ( index < m_nCookedNames ) {
		return SIRStringAtom( m_nBaseId + index );
	}
	return SIRStringAtom( m_pDynamicEntries[index - m_nCookedNames].nId );
}

bool SIRStringPool::resolveIndex( SIRStringAtom atom, uint32_t& index ) const noexcept
{
	const uint32_t id = atom.getId();
	if ( m_nBaseId == 0 || id == 0 ) {
		return false;
	}
	if ( id >= m_nBaseId && id - m_nBaseId < m_nCookedNames ) {
		index = id - m_nBaseId;
		return true;
	}
	const uint32_t iSlot = findIdSlot( id );
	if ( m_pszIdIndex[iSlot] == 0 ) {
		return false;
	}
	index = m_pszIdIndex[iSlot] - 1;
	return true;
}

SIRStringAtom SIRStringPool::atomFromCookedOrdinal( uint32_t ordinal, uint64_t expected ) const noexcept
{
	if ( !isInitialized() || expected != m_nCatalogHash || ordinal >= m_nCookedNames ) {
		return SIRStringAtom();
	}
	return makeAtom( ordinal );
}

bool SIRStringPool::matchesCooked( uint32_t index, const char *text, size_t bytes ) const noexcept
{
	const SIRStringPoolCookedEntry& entry = m_pCooked[index];
	if ( entry.nLength != bytes ) {
		return false;
	}
	if ( ( entry.nFlags & 0xc000U ) == 0x8000U ) {
		return bytes == 0 || SIRMemoryOps::equalBytes( m_pBlob + entry.nOffset, text, bytes );
	}
	return SIRStringOps::matchesCookedLZ( { text, static_cast<uint32_t>( bytes ) }, m_pBlob + entry.nOffset, entry.nFlags & 0x3fffU );
}

bool SIRStringPool::matchesDynamic( uint32_t index, const char *text, size_t bytes ) const noexcept
{
	const SIRStringPoolDynamicEntry& entry = m_pDynamicEntries[index - m_nCookedNames];
	if ( entry.nId == 0 || entry.nLength != bytes ) {
		return false;
	}
	if ( entry.eEncoding == SIRStringEncoding::EncodedExternal ) {
		return entry.pExternal->pfnMatches( entry.pExternal, { text, static_cast<uint32_t>( bytes ) } );
	}
	if ( entry.isEncoded() ) {
		char szText[14];
		return SIRStringWordCodec::tryDecode( entry.nWord, entry.eEncoding, entry.nLength, szText, sizeof( szText ) ) &&
			SIRMemoryOps::equalBytes( szText, text, bytes );
	}
	return bytes == 0 || SIRMemoryOps::equalBytes( entry.getData( m_pDynamic ), text, bytes );
}

bool SIRStringPool::findInsertionSlot( uint64_t hash, uint32_t& slot ) const noexcept
{
#if SIR_STRING_GROUPED_INDEX
#if SIR_STRING_ADAPTIVE_INDEX
	if ( !m_bGroupedIndex ) {
		uint32_t at = static_cast<uint32_t>( hash ) & ( m_nHashBuckets - 1 );
		for ( uint32_t scanned = 0; scanned < m_nHashBuckets; ++scanned ) {
			if ( m_pDynamicIndex[at].load( std::memory_order_relaxed ) == 0 ) {
				slot = at;
				return true;
			}
			at = ( at + 1 ) & ( m_nHashBuckets - 1 );
		}
		return false;
	}
#endif
	const uint32_t groups = m_nHashBuckets / 16;
	uint32_t group = static_cast<uint32_t>( hash ) & ( groups - 1 );
	for ( uint32_t scanned = 0; scanned < groups; ++scanned ) {
		const uint64_t lo = m_pGroupControl[group * 2].load( std::memory_order_relaxed );
		const uint64_t hi = m_pGroupControl[group * 2 + 1].load( std::memory_order_relaxed );
		const uint16_t empty = groupMask( lo, hi, 0x80 );
		if ( empty ) {
			slot = group * 16 + SIRBitOps::firstBit32( empty );
			return true;
		}
		group = ( group + 1 ) & ( groups - 1 );
	}
	return false;
#else
	uint32_t at = static_cast<uint32_t>( hash ) & ( m_nHashBuckets - 1 );
	for ( uint32_t scanned = 0; scanned < m_nHashBuckets; ++scanned ) {
		if ( m_pDynamicIndex[at].load( std::memory_order_relaxed ) == 0 ) {
			slot = at;
			return true;
		}
		at = ( at + 1 ) & ( m_nHashBuckets - 1 );
	}
	return false;
#endif
}

void SIRStringPool::publishIndex( uint32_t slot, uint64_t hash, uint32_t indexPlus ) noexcept
{
#if SIR_STRING_GROUPED_INDEX
#if SIR_STRING_ADAPTIVE_INDEX
	if ( !m_bGroupedIndex ) {
		m_pDynamicIndex[slot].store( ( static_cast<uint32_t>( SIRHashOps::highFingerprint<8>( hash ) ) << 24 ) | indexPlus, std::memory_order_release );
		return;
	}
#endif
	const size_t at = static_cast<size_t>( slot ) * 3;
	m_pGroupIndices[at] = static_cast<uint8_t>( indexPlus );
	m_pGroupIndices[at + 1] = static_cast<uint8_t>( indexPlus >> 8 );
	m_pGroupIndices[at + 2] = static_cast<uint8_t>( indexPlus >> 16 );
	const uint32_t word = slot / 8;
	const uint32_t shift = ( slot & 7 ) * 8;
	const uint64_t original = m_pGroupControl[word].load( std::memory_order_relaxed );
	const uint64_t published = ( original & ~( 0xffULL << shift ) ) | ( static_cast<uint64_t>( SIRHashOps::highFingerprint<7>( hash ) ) << shift );
	m_pGroupControl[word].store( published, std::memory_order_release );
#else
	m_pDynamicIndex[slot].store( ( static_cast<uint32_t>( SIRHashOps::highFingerprint<8>( hash ) ) << 24 ) | indexPlus, std::memory_order_release );
#endif
}

uint32_t SIRStringPool::findLocal( const char *text, size_t bytes, uint64_t hash ) const noexcept
{
#if SIR_STRING_GROUPED_INDEX
#if SIR_STRING_ADAPTIVE_INDEX
	if ( !m_bGroupedIndex ) {
		return findLocalFlat( text, bytes, hash );
	}
#endif
	if ( !m_nHashBuckets ) {
		return 0;
	}
	const uint32_t groups = m_nHashBuckets / 16;
	uint32_t group = static_cast<uint32_t>( hash ) & ( groups - 1 );
	const uint8_t fingerprint = SIRHashOps::highFingerprint<7>( hash );
	for ( uint32_t scanned = 0; scanned < groups; ++scanned ) {
		const uint64_t lo = m_pGroupControl[group * 2].load( std::memory_order_acquire );
		const uint64_t hi = m_pGroupControl[group * 2 + 1].load( std::memory_order_acquire );
		uint16_t match = groupMask( lo, hi, fingerprint );
		while ( match ) {
			const uint32_t bit = SIRBitOps::firstBit32( match );
			match &= static_cast<uint16_t>( match - 1 );
			const size_t at = static_cast<size_t>( group * 16 + bit ) * 3;
			const uint32_t indexPlus = static_cast<uint32_t>( m_pGroupIndices[at] ) | ( static_cast<uint32_t>( m_pGroupIndices[at + 1] ) << 8 ) |
									   ( static_cast<uint32_t>( m_pGroupIndices[at + 2] ) << 16 );
			if ( indexPlus == 0 ) {
				continue;
			}
			const uint32_t index = indexPlus - 1;
			if ( index < m_nCookedNames ) {
				if ( matchesCooked( index, text, bytes ) ) {
					return indexPlus;
				}
			} else if ( index < m_nNames.load( std::memory_order_acquire ) ) {
				if ( matchesDynamic( index, text, bytes ) ) {
					return indexPlus;
				}
			}
		}
		if ( groupMask( lo, hi, 0x80 ) ) {
			return 0;
		}
		group = ( group + 1 ) & ( groups - 1 );
	}
	return 0;
#else
	return findLocalFlat( text, bytes, hash );
#endif
}

uint32_t SIRStringPool::findLocalFlat( const char *text, size_t bytes, uint64_t hash ) const noexcept
{
#if !SIR_STRING_GROUPED_INDEX || SIR_STRING_ADAPTIVE_INDEX
	if ( !m_nHashBuckets ) {
		return 0;
	}
	uint32_t at = static_cast<uint32_t>( hash ) & ( m_nHashBuckets - 1 );
	const uint32_t fingerprint = static_cast<uint32_t>( SIRHashOps::highFingerprint<8>( hash ) );
	for ( uint32_t step = 0; step < m_nHashBuckets; ++step ) {
		const uint32_t tag = m_pDynamicIndex[at].load( std::memory_order_acquire );
		if ( tag == 0 ) {
			break;
		}
		const uint32_t indexPlus = tag & SIR_ENTRY_INDEX_MASK;
		if ( ( tag >> 24 ) == fingerprint && indexPlus != 0 ) {
			const uint32_t index = indexPlus - 1;
			if ( index < m_nCookedNames ) {
#if SIR_STRING_XXH3_HASH
				if ( matchesCooked( index, text, bytes ) ) {
					return indexPlus;
				}
#else
				if ( m_pCookedHashes[index] == hash && matchesCooked( index, text, bytes ) ) {
					return indexPlus;
				}
#endif
			} else if ( index < m_nNames.load( std::memory_order_acquire ) ) {
#if !SIR_STRING_XXH3_HASH
				const SIRStringPoolDynamicEntry& entry = m_pDynamicEntries[index - m_nCookedNames];
#endif
#if SIR_STRING_XXH3_HASH
				if ( matchesDynamic( index, text, bytes ) ) {
					return indexPlus;
				}
#else
				if ( entry.nHash == hash && matchesDynamic( index, text, bytes ) ) {
					return indexPlus;
				}
#endif
			}
		}
		at = ( at + 1 ) & ( m_nHashBuckets - 1 );
	}
	return 0;
#else
	static_cast<void>( text );
	static_cast<void>( bytes );
	static_cast<void>( hash );
	return 0;
#endif
}

SIRStringAtom SIRStringPool::find( const char *text ) const noexcept
{
	return text ? find( text, strlen( text ) ) : SIRStringAtom();
}

SIRStringAtom SIRStringPool::find( const char *text, size_t bytes ) const noexcept
{
	if ( !isInitialized() || !text || bytes > UINT32_MAX ) {
		return SIRStringAtom();
	}
	const SIRStringRegistryGuard guard( m_registryLock );
	const uint32_t ordinal = findLocal( text, bytes, lookupHash( text, bytes ) );
	return ordinal ? makeAtom( ordinal - 1 ) : SIRStringAtom();
}

SIRStringAtom SIRStringPool::intern( const char *text ) noexcept
{
	return text ? intern( text, strlen( text ) ) : SIRStringAtom();
}
SIRStringAtom SIRStringPool::intern( const char *pText, size_t nBytes ) noexcept
{
	if ( !isInitialized() || !pText || nBytes >= UINT32_MAX ) {
		return SIRStringAtom();
	}
	const SIRStringRegistryGuard guard( m_registryLock );
	return internLocked( pText, static_cast<uint32_t>( nBytes ), true );
}

void SIRStringPool::eraseIndex( uint32_t iIndex ) noexcept
{
#if SIR_STRING_GROUPED_INDEX
#if SIR_STRING_ADAPTIVE_INDEX
	if ( m_bGroupedIndex ) {
#endif
		// Experimental grouped mode retains its existing control-byte layout.
		// Rebuild on removal until grouped backward-shift deletion is qualified.
		for ( uint32_t iWord = 0; iWord < m_nHashBuckets / 8; ++iWord ) {
			m_pGroupControl[iWord].store( SIR_GROUP_EMPTY, std::memory_order_relaxed );
		}
		for ( uint32_t iEntry = 0; iEntry < m_nNames.load( std::memory_order_relaxed ); ++iEntry ) {
			if ( iEntry == iIndex ) {
				continue;
			}
			uint64_t nHash = 0;
			if ( iEntry < m_nCookedNames ) {
#if SIR_STRING_XXH3_HASH
				char szText[SIR_MAX_COOKED_TEXT_BYTES + 1];
				uint32_t nWritten = 0;
				SIR_CHECK( decodeCooked( iEntry, szText, sizeof( szText ), nWritten ) );
				nHash = lookupHash( szText, nWritten );
#else
				nHash = m_pCookedHashes[iEntry];
#endif
			} else {
				const SIRStringPoolDynamicEntry& rEntry = m_pDynamicEntries[iEntry - m_nCookedNames];
				if ( !rEntry.nId ) {
					continue;
				}
				nHash = rEntry.nLookupHash;
			}
			uint32_t iSlot = 0;
			SIR_CHECK( findInsertionSlot( nHash, iSlot ) );
			publishIndex( iSlot, nHash, iEntry + 1 );
		}
		return;
#if SIR_STRING_ADAPTIVE_INDEX
	}
#endif
#endif
#if !SIR_STRING_GROUPED_INDEX || SIR_STRING_ADAPTIVE_INDEX
	const uint32_t nMask = m_nHashBuckets - 1;
	uint32_t iSlot = static_cast<uint32_t>( m_pDynamicEntries[iIndex - m_nCookedNames].nLookupHash ) & nMask;
	while ( ( m_pDynamicIndex[iSlot].load( std::memory_order_relaxed ) & SIR_ENTRY_INDEX_MASK ) != iIndex + 1 ) {
		SIR_CHECK( m_pDynamicIndex[iSlot].load( std::memory_order_relaxed ) != 0 );
		iSlot = ( iSlot + 1 ) & nMask;
	}
	m_pDynamicIndex[iSlot].store( 0, std::memory_order_relaxed );
	for ( iSlot = ( iSlot + 1 ) & nMask; m_pDynamicIndex[iSlot].load( std::memory_order_relaxed ); iSlot = ( iSlot + 1 ) & nMask ) {
		const uint32_t nIndexPlus = m_pDynamicIndex[iSlot].load( std::memory_order_relaxed ) & SIR_ENTRY_INDEX_MASK;
		const uint32_t iEntry = nIndexPlus - 1;
		m_pDynamicIndex[iSlot].store( 0, std::memory_order_relaxed );
		uint64_t nHash = 0;
		if ( iEntry < m_nCookedNames ) {
#if SIR_STRING_XXH3_HASH
			char szText[SIR_MAX_COOKED_TEXT_BYTES + 1];
			uint32_t nWritten = 0;
			SIR_CHECK( decodeCooked( iEntry, szText, sizeof( szText ), nWritten ) );
			nHash = lookupHash( szText, nWritten );
#else
			nHash = m_pCookedHashes[iEntry];
#endif
		} else {
			nHash = m_pDynamicEntries[iEntry - m_nCookedNames].nLookupHash;
		}
		uint32_t iDestination = 0;
		SIR_CHECK( findInsertionSlot( nHash, iDestination ) );
		publishIndex( iDestination, nHash, nIndexPlus );
	}
#endif
}
