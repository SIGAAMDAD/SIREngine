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

#include <Core/Base/SIRByteOps.h>
#include <Core/Strings/Interning/SIRStringPoolInternal.h>

bool SIRStringPool::loadCatalog( const uint8_t *data, size_t size ) noexcept
{
	if ( size < 48 || !SIRMemoryOps::equalBytes( data, "SIRS", 4 ) || SIRByteOps::readLittle<uint16_t>( data + 4 ) != SIR_STRING_CATALOG_VERSION ||
		 SIRByteOps::readLittle<uint16_t>( data + 6 ) != 0 || SIRByteOps::readLittle<uint32_t>( data + 44 ) != 48 ) {
		return false;
	}
	const uint32_t count = SIRByteOps::readLittle<uint32_t>( data + 8 );
	const uint32_t recBytes = SIRByteOps::readLittle<uint32_t>( data + 12 );
	const uint32_t frozenBytes = SIRByteOps::readLittle<uint32_t>( data + 16 );
	const uint32_t dictionaryBytes = SIRByteOps::readLittle<uint32_t>( data + 20 );
	const uint32_t blobBytes = SIRByteOps::readLittle<uint32_t>( data + 24 );
	if ( count != m_nCookedNames || static_cast<uint64_t>( count ) * 8 != recBytes || dictionaryBytes != 0 || frozenBytes != 0 ||
		 static_cast<uint64_t>( recBytes ) + frozenBytes + blobBytes != size - 48 ) {
		return false;
	}
	const uint8_t *payload = data + 48;
	if ( SIRHashOps::fnv64( reinterpret_cast<const char *>( payload ), size - 48 ) != SIRByteOps::readLittle<uint64_t>( data + 28 ) ) {
		return false;
	}
	m_nCatalogHash = SIRByteOps::readLittle<uint64_t>( data + 36 );
	m_pBlob = payload + recBytes;
	m_nBlobBytes = blobBytes;
	uint64_t corpus = SIRHashOps::FNV64_SEED;
	char text[SIR_MAX_COOKED_TEXT_BYTES + 1];
	char previous[SIR_MAX_COOKED_TEXT_BYTES + 1];
	uint32_t previousBytes = 0;
	for ( uint32_t i = 0; i < count; ++i ) {
		const uint8_t *record = payload + i * 8;
		SIRStringPoolCookedEntry& entry = m_pCooked[i];
		entry.nOffset = SIRByteOps::readLittle<uint32_t>( record );
		entry.nLength = SIRByteOps::readLittle<uint16_t>( record + 4 );
		entry.nFlags = SIRByteOps::readLittle<uint16_t>( record + 6 );
		const uint32_t encoded = entry.nFlags & 0x3fffU;
		const uint16_t codec = entry.nFlags & 0xc000U;
		if ( entry.nLength > SIR_MAX_COOKED_TEXT_BYTES || codec == 0x4000U || codec == 0xc000U || entry.nOffset > m_nBlobBytes ||
			 encoded > m_nBlobBytes - entry.nOffset ||
			 ( codec == 0x8000U && ( encoded != entry.nLength || encoded >= m_nBlobBytes - entry.nOffset || m_pBlob[entry.nOffset + encoded] != 0 ) ) ) {
			return false;
		}
		uint32_t written = 0;
		if ( !decodeCooked( i, text, sizeof( text ), written ) || written != entry.nLength || !SIRStringOps::isValidUtf8( text, written ) ) {
			return false;
		}
		if ( i != 0 ) {
			const size_t n = written < previousBytes ? written : previousBytes;
			const int order = memcmp( previous, text, n );
			if ( order > 0 || ( order == 0 && previousBytes >= written ) ) {
				return false;
			}
		}
		memcpy( previous, text, written );
		previousBytes = written;
		m_pCookedHashes[i] = SIRHashOps::fnv64( text, written );
		corpus = SIRHashOps::fnv64( text, written, corpus );
		corpus = SIRHashOps::fnv64Append( corpus, 0xff );
	}
	if ( corpus != m_nCatalogHash ) {
		return false;
	}
	/* Publish a single resident flat index for both cooked and dynamic names.
	   Static ordinals are provided by the deterministic generated header. */
	for ( uint32_t i = 0; i < count; ++i ) {
		uint32_t slot = 0;
#if SIR_STRING_XXH3_HASH
		uint32_t written = 0;
		if ( !decodeCooked( i, text, sizeof( text ), written ) ) {
			return false;
		}
		const uint64_t nHash = lookupHash( text, written );
#else
		const uint64_t nHash = m_pCookedHashes[i];
#endif
		if ( !findInsertionSlot( nHash, slot ) ) {
			return false;
		}
		publishIndex( slot, nHash, i + 1 );
	}
	return true;
}

bool SIRStringPool::decodeCooked( uint32_t index, char *out, size_t capacity, uint32_t& written ) const noexcept
{
	written = 0;
	if ( !out || index >= m_nCookedNames ) {
		return false;
	}
	const SIRStringPoolCookedEntry& entry = m_pCooked[index];
	if ( capacity <= entry.nLength ) {
		return false;
	}
	const uint32_t encoded = entry.nFlags & 0x3fffU;
	const uint16_t codec = entry.nFlags & 0xc000U;
	if ( entry.nOffset > m_nBlobBytes || encoded > m_nBlobBytes - entry.nOffset ) {
		return false;
	}
	const uint8_t *source = m_pBlob + entry.nOffset;
	if ( codec == 0x8000U ) {
		memcpy( out, source, entry.nLength );
		out[entry.nLength] = 0;
		written = entry.nLength;
		return true;
	}
	if ( codec != 0 ) {
		return false;
	}
	if ( !SIRStringOps::decodeCookedLZ( out, entry.nLength, source, encoded ) ) {
		return false;
	}
	out[entry.nLength] = 0;
	written = entry.nLength;
	return true;
}
