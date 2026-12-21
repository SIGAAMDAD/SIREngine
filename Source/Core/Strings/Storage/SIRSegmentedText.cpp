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

#include <Core/Strings/Storage/SIRSegmentedText.h>

struct SIRSegmentedTextBlock
{
	SIRSegmentedTextBlock( void ) noexcept = default;
	SIRSegmentedTextBlock( const SIRSegmentedTextBlock& ) = delete;
	SIRSegmentedTextBlock( SIRSegmentedTextBlock&& ) = delete;
	SIRSegmentedTextBlock& operator=( const SIRSegmentedTextBlock& ) = delete;
	SIRSegmentedTextBlock& operator=( SIRSegmentedTextBlock&& ) = delete;
	~SIRSegmentedTextBlock( void ) = default;

	std::atomic<uint32_t> nReferences{ 1 };
	const SIRContainerAllocator *pAllocator;
	uint32_t nBytes;
};

struct SIRSegmentedTextPiece
{
	SIRSegmentedTextBlock *pBlock;
	uint32_t iOffset;
	uint32_t nBytes;
	uint32_t iEnd;
};

struct SIRSegmentedTextEntry
{
	SIRStringExternalStorage storage;
	uint32_t nPieces;
	uint32_t nCapacity;
	size_t nAllocationBytes;
};

static const char *blockBytes( const SIRSegmentedTextBlock *pBlock ) noexcept
{
	return reinterpret_cast<const char *>( pBlock + 1 );
}

static SIRSegmentedTextPiece *pieces( SIRSegmentedTextEntry *pEntry ) noexcept
{
	return reinterpret_cast<SIRSegmentedTextPiece *>( pEntry + 1 );
}

static const SIRSegmentedTextPiece *pieces( const SIRSegmentedTextEntry *pEntry ) noexcept
{
	return reinterpret_cast<const SIRSegmentedTextPiece *>( pEntry + 1 );
}

static bool retainBlock( SIRSegmentedTextBlock *pBlock ) noexcept
{
	uint32_t nReferences = pBlock->nReferences.load( std::memory_order_relaxed );
	while ( nReferences != UINT32_MAX ) {
		if ( pBlock->nReferences.compare_exchange_weak( nReferences, nReferences + 1, std::memory_order_relaxed ) ) {
			return true;
		}
	}
	return false;
}

static void releaseBlock( SIRSegmentedTextBlock *pBlock ) noexcept
{
	if ( pBlock->nReferences.fetch_sub( 1, std::memory_order_acq_rel ) != 1 ) {
		return;
	}
	const SIRContainerAllocator *pAllocator = pBlock->pAllocator;
	const size_t nBytes = sizeof( SIRSegmentedTextBlock ) + pBlock->nBytes;
	pBlock->~SIRSegmentedTextBlock();
	SIRRawStorage::deallocate( pAllocator, pBlock, nBytes, alignof( SIRSegmentedTextBlock ) );
}

static SIRSegmentedTextBlock *createBlock( const SIRContainerAllocator *pAllocator, uint32_t nBytes ) noexcept
{
	if ( static_cast<uint64_t>( nBytes ) + sizeof( SIRSegmentedTextBlock ) > SIZE_MAX ) {
		return nullptr;
	}
	void *pMemory = nullptr;
	if ( !SIRRawStorage::tryAllocate( pAllocator, sizeof( SIRSegmentedTextBlock ) + nBytes, alignof( SIRSegmentedTextBlock ), &pMemory ) ) {
		return nullptr;
	}
	SIRSegmentedTextBlock *pBlock = new ( pMemory ) SIRSegmentedTextBlock();
	pBlock->pAllocator = pAllocator;
	pBlock->nBytes = nBytes;
	return pBlock;
}

static void releaseEntry( SIRStringExternalStorage *pStorage ) noexcept
{
	SIRSegmentedTextEntry *pEntry = reinterpret_cast<SIRSegmentedTextEntry *>( pStorage );
	for ( uint32_t iPiece = 0; iPiece < pEntry->nPieces; ++iPiece ) {
		releaseBlock( pieces( pEntry )[iPiece].pBlock );
	}
	const SIRContainerAllocator *pAllocator = pStorage->pAllocator;
	const size_t nBytes = pEntry->nAllocationBytes;
	pEntry->~SIRSegmentedTextEntry();
	SIRRawStorage::deallocate( pAllocator, pEntry, nBytes, alignof( SIRSegmentedTextEntry ) );
}

// A prefix index represents an implicit balanced interval tree. Lookup
// requires logarithmic comparisons regardless of chunk sizes.
static uint32_t locatePiece( const SIRSegmentedTextEntry *pEntry, uint32_t iByte ) noexcept
{
	uint32_t iLow = 0;
	uint32_t iHigh = pEntry->nPieces;
	while ( iLow < iHigh ) {
		const uint32_t iMid = iLow + ( iHigh - iLow ) / 2;
		if ( pieces( pEntry )[iMid].iEnd <= iByte ) {
			iLow = iMid + 1;
		} else {
			iHigh = iMid;
		}
	}
	return iLow;
}

static bool readEntry( const SIRStringExternalStorage *pStorage, uint32_t iOffset, char *pOutput, uint32_t nBytes ) noexcept
{
	const SIRSegmentedTextEntry *pEntry = reinterpret_cast<const SIRSegmentedTextEntry *>( pStorage );
	if ( iOffset > pStorage->nEncodedBytes || nBytes > pStorage->nEncodedBytes - iOffset || ( !pOutput && nBytes ) ) {
		return false;
	}
	uint32_t iPiece = locatePiece( pEntry, iOffset );
	while ( nBytes ) {
		const SIRSegmentedTextPiece& rPiece = pieces( pEntry )[iPiece++];
		const uint32_t iLocal = iOffset - ( rPiece.iEnd - rPiece.nBytes );
		const uint32_t nCopy = std::min( nBytes, rPiece.nBytes - iLocal );
		memcpy( pOutput, blockBytes( rPiece.pBlock ) + rPiece.iOffset + iLocal, nCopy );
		iOffset += nCopy;
		pOutput += nCopy;
		nBytes -= nCopy;
	}
	return true;
}

static bool decodeEntry( const SIRStringExternalStorage *pStorage, char *pOutput, size_t nCapacity ) noexcept
{
	const uint32_t nBytes = pStorage->nEncodedBytes;
	if ( !pOutput || nCapacity <= nBytes || !readEntry( pStorage, 0, pOutput, nBytes ) ) {
		return false;
	}
	pOutput[nBytes] = '\0';
	return true;
}

static bool matchesEntry( const SIRStringExternalStorage *pStorage, SIRStringView view ) noexcept
{
	const SIRSegmentedTextEntry *pEntry = reinterpret_cast<const SIRSegmentedTextEntry *>( pStorage );
	if ( view.size() != pStorage->nEncodedBytes || !SIRStringOps::isValid( view ) ) {
		return false;
	}
	for ( uint32_t iPiece = 0; iPiece < pEntry->nPieces; ++iPiece ) {
		const SIRSegmentedTextPiece& rPiece = pieces( pEntry )[iPiece];
		if ( !SIRMemoryOps::equalBytes( view.data() + rPiece.iEnd - rPiece.nBytes, blockBytes( rPiece.pBlock ) + rPiece.iOffset, rPiece.nBytes ) ) {
			return false;
		}
	}
	return true;
}

static const SIRSegmentedTextEntry *asSegmented( const SIRStringExternalStorage *pStorage ) noexcept
{
	return pStorage && pStorage->pfnDecode == decodeEntry ? reinterpret_cast<const SIRSegmentedTextEntry *>( pStorage ) : nullptr;
}

static SIRSegmentedTextEntry *createEntry( const SIRContainerAllocator *pAllocator, uint32_t nPieces, uint32_t nBytes ) noexcept
{
	const uint64_t nRequired = sizeof( SIRSegmentedTextEntry ) + static_cast<uint64_t>( nPieces ) * sizeof( SIRSegmentedTextPiece );
	if ( nRequired > SIZE_MAX ) {
		return nullptr;
	}
	void *pMemory = nullptr;
	if ( !SIRRawStorage::tryAllocate( pAllocator, static_cast<size_t>( nRequired ), alignof( SIRSegmentedTextEntry ), &pMemory ) ) {
		return nullptr;
	}
	SIRSegmentedTextEntry *pEntry = new ( pMemory ) SIRSegmentedTextEntry();
	pEntry->storage = { nullptr, pAllocator, releaseEntry, nBytes, decodeEntry, matchesEntry, readEntry };
	pEntry->nCapacity = nPieces;
	pEntry->nAllocationBytes = static_cast<size_t>( nRequired );
	return pEntry;
}

static bool appendPiece( SIRSegmentedTextEntry *pEntry, SIRSegmentedTextBlock *pBlock, uint32_t iOffset, uint32_t nBytes ) noexcept
{
	if ( nBytes == 0 ) {
		return true;
	}
	if ( pEntry->nPieces >= pEntry->nCapacity || !retainBlock( pBlock ) ) {
		return false;
	}
	const uint32_t iEnd = pEntry->nPieces ? pieces( pEntry )[pEntry->nPieces - 1].iEnd : 0;
	pieces( pEntry )[pEntry->nPieces] = { pBlock, iOffset, nBytes, iEnd + nBytes };
	++pEntry->nPieces;
	return true;
}

static uint32_t countRange( const SIRSegmentedTextEntry *pEntry, uint32_t iBegin, uint32_t iEnd ) noexcept
{
	if ( iBegin == iEnd ) {
		return 0;
	}
	if ( !pEntry ) {
		return 1;
	}
	return locatePiece( pEntry, iEnd - 1 ) - locatePiece( pEntry, iBegin ) + 1;
}

static bool appendRange( SIRSegmentedTextEntry *pTarget, const SIRSegmentedTextEntry *pSource, SIRSegmentedTextBlock *pFlat, uint32_t iBegin, uint32_t iEnd ) noexcept
{
	if ( iBegin == iEnd ) {
		return true;
	}
	if ( !pSource ) {
		return appendPiece( pTarget, pFlat, iBegin, iEnd - iBegin );
	}
	uint32_t iPiece = locatePiece( pSource, iBegin );
	while ( iBegin < iEnd ) {
		const SIRSegmentedTextPiece& rPiece = pieces( pSource )[iPiece++];
		const uint32_t iLocal = iBegin - ( rPiece.iEnd - rPiece.nBytes );
		const uint32_t nCopy = std::min( iEnd - iBegin, rPiece.nBytes - iLocal );
		if ( !appendPiece( pTarget, rPiece.pBlock, rPiece.iOffset + iLocal, nCopy ) ) {
			return false;
		}
		iBegin += nCopy;
	}
	return true;
}

uint32_t SIRSegmentedText::count( const SIRStringExternalStorage *pStorage, uint32_t nLength ) noexcept
{
	const SIRSegmentedTextEntry *pEntry = asSegmented( pStorage );
	return pEntry ? pEntry->nPieces : static_cast<uint32_t>( nLength != 0 );
}

bool SIRSegmentedText::tryChunk( const SIRString& rString, uint32_t iChunk, SIRStringView& rView ) noexcept
{
	const SIRSegmentedTextEntry *pEntry = asSegmented( rString.getEncodedExternal() );
	if ( !pEntry ) {
		return iChunk == 0 && !rString.empty() && rString.tryGetView( rView );
	}
	if ( iChunk >= pEntry->nPieces ) {
		return false;
	}
	const SIRSegmentedTextPiece& rPiece = pieces( pEntry )[iChunk];
	rView = { blockBytes( rPiece.pBlock ) + rPiece.iOffset, rPiece.nBytes };
	return true;
}

bool SIRSegmentedText::tryReplace( SIRString& rString, uint32_t iOffset, uint32_t nRemove, SIRStringView input ) noexcept
{
	if ( iOffset > rString.size() || !SIRStringOps::isValid( input ) ) {
		return false;
	}
	SIRStringPool *pPool = rString.getPool();
	if ( !pPool || !rString.acceptsPool( *pPool ) || pPool->getScope() != SIRStringPoolScope::ScopedBlob ) {
		return false;
	}
	const uint32_t iTail = iOffset + std::min( nRemove, rString.size() - iOffset );
	const uint64_t nRequired = static_cast<uint64_t>( iOffset ) + input.size() + rString.size() - iTail;
	if ( nRequired > rString.m_nLimit ) {
		return false;
	}
	if ( nRequired == 0 ) {
		rString.clear();
		return true;
	}
	if ( input.empty() && iTail == iOffset ) {
		return true;
	}
	const SIRSegmentedTextEntry *pOld = asSegmented( rString.getEncodedExternal() );
	const uint64_t nPieces = static_cast<uint64_t>( countRange( pOld, 0, iOffset ) ) + countRange( pOld, iTail, rString.size() ) + !input.empty();
	if ( nPieces > rString.m_nSegmentLimit ) {
		return false;
	}
	const SIRContainerAllocator *pAllocator = pPool->getStorageAllocator();
	SIRSegmentedTextEntry *pEntry = createEntry( pAllocator, static_cast<uint32_t>( nPieces ), static_cast<uint32_t>( nRequired ) );
	if ( !pEntry ) {
		return false;
	}
	SIRSegmentedTextBlock *pFlat = nullptr;
	SIRSegmentedTextBlock *pNew = nullptr;
	bool bReady = true;
	if ( !pOld && ( iOffset || iTail < rString.size() ) ) {
		pFlat = createBlock( pAllocator, rString.size() );
		bReady = pFlat && rString.tryReadBytes( 0, reinterpret_cast<char *>( pFlat + 1 ), rString.size() );
	}
	if ( bReady && !input.empty() ) {
		pNew = createBlock( pAllocator, input.size() );
		bReady = pNew != nullptr;
		if ( pNew ) {
			memcpy( pNew + 1, input.data(), input.size() );
		}
	}
	if ( bReady ) {
		bReady = appendRange( pEntry, pOld, pFlat, 0, iOffset );
	}
	if ( bReady && pNew ) {
		bReady = appendPiece( pEntry, pNew, 0, input.size() );
	}
	if ( bReady ) {
		bReady = appendRange( pEntry, pOld, pFlat, iTail, rString.size() );
	}
	if ( pFlat ) {
		releaseBlock( pFlat );
	}
	if ( pNew ) {
		releaseBlock( pNew );
	}
	if ( !bReady ) {
		releaseEntry( &pEntry->storage );
		return false;
	}
	// Canonical hash and equality currently require a contiguous candidate.
	// This transient copy is charged to the same scope and never published.
	char szScratch[256];
	void *pScratch = szScratch;
	const size_t nScratch = static_cast<size_t>( nRequired ) + 1;
	if ( nScratch > sizeof( szScratch ) && !SIRRawStorage::tryAllocate( pAllocator, nScratch, alignof( char ), &pScratch ) ) {
		releaseEntry( &pEntry->storage );
		return false;
	}
	char *pText = static_cast<char *>( pScratch );
	bool bAdopted = false;
	const bool bResult = decodeEntry( &pEntry->storage, pText, nScratch ) &&
		rString.tryAssignEncodedExternal( { pText, static_cast<uint32_t>( nRequired ) }, pEntry->storage, bAdopted );
	if ( pScratch != szScratch ) {
		SIRRawStorage::deallocate( pAllocator, pScratch, nScratch, alignof( char ) );
	}
	if ( !bAdopted ) {
		releaseEntry( &pEntry->storage );
	}
	return bResult;
}
