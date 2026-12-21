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

#include <Core/Base/SIRHashOps.h>
#include <Core/Strings/Editing/SIRPersistentRope.h>
#include <Core/Algorithms/SIRStringOps.h>
#include <Core/SIMD/Backends/SIRSIMDTextOps.h>

SIRPersistentRope::SIRPersistentRope( const SIRWideRopeStorage& storage ) noexcept
	: m_Storage( storage )
{
	if ( storage.pLeaves == nullptr || storage.nLeaves >= LEAF - 1 ) {
		m_Storage.nLeaves = 0;
	}
	if ( storage.pBranches == nullptr || storage.nBranches >= LEAF ) {
		m_Storage.nBranches = 0;
	}
}

SIRWideRopeSnapshot SIRPersistentRope::empty( void ) const noexcept
{
	return { 0, m_nGeneration };
}

void SIRPersistentRope::reset( void ) noexcept
{
	m_nLeaves = 0;
	m_nBranches = 0;
	if ( m_nGeneration != UINT32_MAX && m_nGeneration != 0 ) {
		++m_nGeneration;
	} else {
		m_nGeneration = 0;
	}
}

bool SIRPersistentRope::isValid( SIRWideRopeSnapshot snapshot ) const noexcept
{
	if ( snapshot.nGeneration != m_nGeneration || m_nGeneration == 0 || snapshot.iRoot == Failed ) {
		return false;
	}
	return ( snapshot.iRoot & LEAF ) != 0 ? ( snapshot.iRoot & ~LEAF ) < m_nLeaves : snapshot.iRoot <= m_nBranches;
}

uint32_t SIRPersistentRope::bytes( uint32_t iNode ) const noexcept
{
	if ( iNode == 0 ) {
		return 0;
	}
	if ( ( iNode & LEAF ) != 0 ) {
		return m_Storage.pLeaves[iNode & ~LEAF].nBytes;
	}
	const SIRWideRopeBranch& branch = m_Storage.pBranches[iNode - 1];
	return branch.nEnds[branch.nCount - 1];
}

uint32_t SIRPersistentRope::height( uint32_t iNode ) const noexcept
{
	return ( iNode & LEAF ) != 0 ? 0 : m_Storage.pBranches[iNode - 1].nHeight;
}

uint32_t SIRPersistentRope::getByteLength( SIRWideRopeSnapshot snapshot ) const noexcept
{
	return isValid( snapshot ) ? bytes( snapshot.iRoot ) : 0;
}

uint32_t SIRPersistentRope::createLeaf( const SIRStringView *pFragments, uint32_t nCount ) noexcept
{
	if ( nCount == 0 ) {
		return 0;
	}
	if ( m_nLeaves == m_Storage.nLeaves ) {
		return Failed;
	}
	const uint32_t iNode = m_nLeaves++;
	SIRWideRopeLeaf& leaf = m_Storage.pLeaves[iNode];
	leaf.nCount = nCount;
	leaf.nBytes = 0;
	leaf.nNewlines = 0;
	leaf.nUtf8Starts = 0;
	SIRWideRopeSummary aggregate{};
	const bool bSummaries = hasSummaries();
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const SIRStringView fragment = pFragments[i];
		leaf.fragments[i] = fragment;
		leaf.nBytes += fragment.getSize();
		if ( !bSummaries ) {
			const SIRSIMDTextCounts counts = sirTextCountScalar( reinterpret_cast<const uint8_t *>( fragment.getData() ), fragment.getSize() );
			leaf.nNewlines += counts.nNewlines;
			leaf.nUtf8Starts += counts.nUtf8Starts;
			continue;
		}
		for ( uint32_t j = 0; j < fragment.getSize(); ++j ) {
			const uint8_t nByte = static_cast<uint8_t>( fragment.getData()[j] );
			leaf.nNewlines += nByte == 10 ? 1u : 0u;
			const uint32_t nStart = ( nByte & 0xc0u ) != 0x80u ? 1u : 0u;
			leaf.nUtf8Starts += nStart;
			aggregate.nHash = SIRHashOps::rollingAppend( aggregate.nHash, nByte );
			aggregate.nUtf16Units += nStart + ( nByte >= 0xf0 && nByte <= 0xf4 ? 1u : 0u );
		}
	}
	if ( hasSummaries() ) {
		m_Storage.pLeafSummaries[iNode] = aggregate;
	}
	return iNode | LEAF;
}

uint32_t SIRPersistentRope::createBranch( const uint32_t *pChildren, uint32_t nCount ) noexcept
{
	if ( nCount == 0 ) {
		return 0;
	}
	if ( m_nBranches == m_Storage.nBranches ) {
		return Failed;
	}
	SIRWideRopeBranch& branch = m_Storage.pBranches[m_nBranches++];
	branch.nCount = nCount;
	branch.nHeight = height( pChildren[0] ) + 1;
	branch.nNewlines = 0;
	branch.nUtf8Starts = 0;
	SIRWideRopeSummary aggregate{};
	uint32_t nBytes = 0;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		branch.iChildren[i] = pChildren[i];
		nBytes += bytes( pChildren[i] );
		branch.nEnds[i] = nBytes;
		branch.nNewlines += newlines( pChildren[i] );
		branch.nUtf8Starts += utf8Starts( pChildren[i] );
		if ( hasSummaries() ) {
			const SIRWideRopeSummary child = summary( pChildren[i] );
			aggregate.nHash = SIRHashOps::rollingCombine( aggregate.nHash, child.nHash, bytes( pChildren[i] ) );
			aggregate.nUtf16Units += child.nUtf16Units;
		}
	}
	if ( hasSummaries() ) {
		m_Storage.pBranchSummaries[m_nBranches - 1] = aggregate;
	}
	return m_nBranches;
}

SIRPersistentRope::SIRNodePair SIRPersistentRope::packLeaves( const SIRStringView *pFragments, uint32_t nCount ) noexcept
{
	const uint32_t nFirst = nCount <= 3 ? nCount : nCount / 2;
	const uint32_t iFirst = createLeaf( pFragments, nFirst );
	if ( iFirst == Failed ) {
		return { Failed, 0 };
	}
	const uint32_t iSecond = createLeaf( pFragments + nFirst, nCount - nFirst );
	return { iFirst, iSecond };
}

SIRPersistentRope::SIRNodePair SIRPersistentRope::packBranches( const uint32_t *pChildren, uint32_t nCount ) noexcept
{
	const uint32_t nFirst = nCount <= 6 ? nCount : nCount / 2;
	const uint32_t iFirst = createBranch( pChildren, nFirst );
	if ( iFirst == Failed ) {
		return { Failed, 0 };
	}
	return { iFirst, createBranch( pChildren + nFirst, nCount - nFirst ) };
}

SIRPersistentRope::SIRNodePair SIRPersistentRope::insertNode( uint32_t iNode, uint32_t iPosition, SIRStringView input ) noexcept
{
	if ( iNode == 0 ) {
		return { createLeaf( &input, 1 ), 0 };
	}
	if ( ( iNode & LEAF ) != 0 ) {
		const SIRWideRopeLeaf& leaf = m_Storage.pLeaves[iNode & ~LEAF];
		SIRStringView fragments[5];
		uint32_t nCount = 0;
		bool bInserted = false;
		for ( uint32_t i = 0; i < leaf.nCount; ++i ) {
			const SIRStringView fragment = leaf.fragments[i];
			if ( !bInserted && iPosition <= fragment.getSize() ) {
				if ( iPosition != 0 ) {
					fragments[nCount++] = { fragment.getData(), iPosition };
				}
				fragments[nCount++] = input;
				if ( iPosition != fragment.getSize() ) {
					fragments[nCount++] = { fragment.getData() + iPosition, fragment.getSize() - iPosition };
				}
				bInserted = true;
			} else {
				fragments[nCount++] = fragment;
				if ( !bInserted ) {
					iPosition -= fragment.getSize();
				}
			}
		}
		return packLeaves( fragments, nCount );
	}
	const SIRWideRopeBranch& branch = m_Storage.pBranches[iNode - 1];
	uint32_t iChild = 0;
	while ( iPosition > branch.nEnds[iChild] ) {
		++iChild;
	}
	const uint32_t nStart = iChild == 0 ? 0 : branch.nEnds[iChild - 1];
	const SIRNodePair pair = insertNode( branch.iChildren[iChild], iPosition - nStart, input );
	if ( pair.iFirst == Failed || pair.iSecond == Failed ) {
		return { Failed, 0 };
	}
	uint32_t children[7];
	uint32_t nCount = 0;
	for ( uint32_t i = 0; i < branch.nCount; ++i ) {
		if ( i == iChild ) {
			children[nCount++] = pair.iFirst;
			if ( pair.iSecond != 0 ) {
				children[nCount++] = pair.iSecond;
			}
		} else {
			children[nCount++] = branch.iChildren[i];
		}
	}
	return packBranches( children, nCount );
}

SIRPersistentRope::SIRNodePair SIRPersistentRope::eraseNode( uint32_t iNode, uint32_t iPosition, uint32_t nBytes ) noexcept
{
	if ( nBytes == 0 ) {
		return { iNode, 0 };
	}
	if ( nBytes == bytes( iNode ) ) {
		return { 0, 0 };
	}
	const uint32_t iEnd = iPosition + nBytes;
	if ( ( iNode & LEAF ) != 0 ) {
		const SIRWideRopeLeaf& leaf = m_Storage.pLeaves[iNode & ~LEAF];
		SIRStringView fragments[4];
		uint32_t nCount = 0;
		uint32_t nStart = 0;
		for ( uint32_t i = 0; i < leaf.nCount; ++i ) {
			const SIRStringView fragment = leaf.fragments[i];
			const uint32_t nEnd = nStart + fragment.getSize();
			if ( nEnd <= iPosition || nStart >= iEnd ) {
				fragments[nCount++] = fragment;
			} else {
				if ( nStart < iPosition ) {
					fragments[nCount++] = { fragment.getData(), iPosition - nStart };
				}
				if ( nEnd > iEnd ) {
					fragments[nCount++] = { fragment.getData() + iEnd - nStart, nEnd - iEnd };
				}
			}
			nStart = nEnd;
		}
		return packLeaves( fragments, nCount );
	}
	const SIRWideRopeBranch& branch = m_Storage.pBranches[iNode - 1];
	uint32_t children[7];
	uint32_t nCount = 0;
	uint32_t nStart = 0;
	for ( uint32_t i = 0; i < branch.nCount; ++i ) {
		const uint32_t nEnd = branch.nEnds[i];
		if ( nEnd <= iPosition || nStart >= iEnd ) {
			children[nCount++] = branch.iChildren[i];
		} else {
			const uint32_t nLeft = iPosition > nStart ? iPosition : nStart;
			const uint32_t nRight = iEnd < nEnd ? iEnd : nEnd;
			const SIRNodePair pair = eraseNode( branch.iChildren[i], nLeft - nStart, nRight - nLeft );
			if ( pair.iFirst == Failed || pair.iSecond == Failed ) {
				return { Failed, 0 };
			}
			if ( pair.iFirst != 0 ) {
				children[nCount++] = pair.iFirst;
			}
			if ( pair.iSecond != 0 ) {
				children[nCount++] = pair.iSecond;
			}
		}
		nStart = nEnd;
	}
	return packBranches( children, nCount );
}

bool SIRPersistentRope::commit( SIRWideRopeSnapshot& snapshot, SIRNodePair pair, uint32_t nOldLeaves, uint32_t nOldBranches ) noexcept
{
	uint32_t iRoot = pair.iFirst;
	if ( iRoot != Failed && pair.iSecond != 0 ) {
		if ( pair.iSecond == Failed ) {
			iRoot = Failed;
		} else {
			const uint32_t children[]{ iRoot, pair.iSecond };
			iRoot = createBranch( children, 2 );
		}
	}
	if ( iRoot == Failed ) {
		m_nLeaves = nOldLeaves;
		m_nBranches = nOldBranches;
		return false;
	}
	while ( iRoot != 0 && ( iRoot & LEAF ) == 0 && m_Storage.pBranches[iRoot - 1].nCount == 1 ) {
		iRoot = m_Storage.pBranches[iRoot - 1].iChildren[0];
	}
	snapshot.iRoot = iRoot;
	return true;
}

bool SIRPersistentRope::tryInsert( SIRWideRopeSnapshot& snapshot, uint32_t iPosition, SIRStringView input ) noexcept
{
	if ( !isValid( snapshot ) || iPosition > bytes( snapshot.iRoot ) || !SIRStringOps::isValid( input ) ) {
		return false;
	}
	if ( input.getSize() == 0 ) {
		return true;
	}
	if ( input.getSize() > UINT32_MAX - bytes( snapshot.iRoot ) ) {
		return false;
	}
	const uint32_t nOldLeaves = m_nLeaves;
	const uint32_t nOldBranches = m_nBranches;
	const SIRNodePair pair = insertNode( snapshot.iRoot, iPosition, input );
	return commit( snapshot, pair, nOldLeaves, nOldBranches );
}

bool SIRPersistentRope::tryErase( SIRWideRopeSnapshot& snapshot, uint32_t iPosition, uint32_t nBytes ) noexcept
{
	if ( !isValid( snapshot ) || iPosition > bytes( snapshot.iRoot ) || nBytes > bytes( snapshot.iRoot ) - iPosition ) {
		return false;
	}
	if ( nBytes == 0 ) {
		return true;
	}
	const uint32_t nOldLeaves = m_nLeaves;
	const uint32_t nOldBranches = m_nBranches;
	const SIRNodePair pair = eraseNode( snapshot.iRoot, iPosition, nBytes );
	return commit( snapshot, pair, nOldLeaves, nOldBranches );
}

bool SIRPersistentRope::tryGetByte( SIRWideRopeSnapshot snapshot, uint32_t iByte, char& nByte ) const noexcept
{
	if ( !isValid( snapshot ) || iByte >= bytes( snapshot.iRoot ) ) {
		return false;
	}
	uint32_t iNode = snapshot.iRoot;
	while ( ( iNode & LEAF ) == 0 ) {
		const SIRWideRopeBranch& branch = m_Storage.pBranches[iNode - 1];
		uint32_t iChild = 0;
		while ( iByte >= branch.nEnds[iChild] ) {
			++iChild;
		}
		if ( iChild != 0 ) {
			iByte -= branch.nEnds[iChild - 1];
		}
		iNode = branch.iChildren[iChild];
	}
	const SIRWideRopeLeaf& leaf = m_Storage.pLeaves[iNode & ~LEAF];
	for ( uint32_t i = 0; i < leaf.nCount; ++i ) {
		if ( iByte < leaf.fragments[i].getSize() ) {
			nByte = leaf.fragments[i].getData()[iByte];
			return true;
		}
		iByte -= leaf.fragments[i].getSize();
	}
	return false;
}

uint32_t SIRPersistentRope::newlines( uint32_t iNode ) const noexcept
{
	if ( iNode == 0 ) {
		return 0;
	}
	return ( iNode & LEAF ) != 0 ? m_Storage.pLeaves[iNode & ~LEAF].nNewlines : m_Storage.pBranches[iNode - 1].nNewlines;
}

uint32_t SIRPersistentRope::utf8Starts( uint32_t iNode ) const noexcept
{
	if ( iNode == 0 ) {
		return 0;
	}
	return ( iNode & LEAF ) != 0 ? m_Storage.pLeaves[iNode & ~LEAF].nUtf8Starts : m_Storage.pBranches[iNode - 1].nUtf8Starts;
}

uint32_t SIRPersistentRope::getNewlineCount( SIRWideRopeSnapshot snapshot ) const noexcept
{
	return isValid( snapshot ) ? newlines( snapshot.iRoot ) : 0;
}

uint32_t SIRPersistentRope::getUtf8Starts( SIRWideRopeSnapshot snapshot ) const noexcept
{
	return isValid( snapshot ) ? utf8Starts( snapshot.iRoot ) : 0;
}

bool SIRPersistentRope::tryGetLineStart( SIRWideRopeSnapshot snapshot, uint32_t iLine, uint32_t& iByte ) const noexcept
{
	if ( !isValid( snapshot ) || iLine > newlines( snapshot.iRoot ) ) {
		return false;
	}
	iByte = 0;
	if ( iLine == 0 ) {
		return true;
	}
	uint32_t iNode = snapshot.iRoot;
	while ( ( iNode & LEAF ) == 0 ) {
		const SIRWideRopeBranch& branch = m_Storage.pBranches[iNode - 1];
		for ( uint32_t i = 0; i < branch.nCount; ++i ) {
			const uint32_t iChild = branch.iChildren[i];
			const uint32_t nLines = newlines( iChild );
			if ( iLine <= nLines ) {
				iNode = iChild;
				break;
			}
			iLine -= nLines;
			iByte += bytes( iChild );
		}
	}
	const SIRWideRopeLeaf& leaf = m_Storage.pLeaves[iNode & ~LEAF];
	for ( uint32_t i = 0; i < leaf.nCount; ++i ) {
		for ( uint32_t j = 0; j < leaf.fragments[i].getSize(); ++j ) {
			++iByte;
			if ( leaf.fragments[i].getData()[j] == '\n' && --iLine == 0 ) {
				return true;
			}
		}
	}
	return false;
}

uint32_t SIRPersistentRope::cloneNode( uint32_t iNode, SIRPersistentRope& target ) const noexcept
{
	if ( iNode == 0 ) {
		return 0;
	}
	if ( ( iNode & LEAF ) != 0 ) {
		const SIRWideRopeLeaf& leaf = m_Storage.pLeaves[iNode & ~LEAF];
		return target.createLeaf( leaf.fragments, leaf.nCount );
	}
	const SIRWideRopeBranch& branch = m_Storage.pBranches[iNode - 1];
	uint32_t iChildren[6]{};
	for ( uint32_t i = 0; i < branch.nCount; ++i ) {
		iChildren[i] = cloneNode( branch.iChildren[i], target );
		if ( iChildren[i] == Failed ) {
			return Failed;
		}
	}
	return target.createBranch( iChildren, branch.nCount );
}

bool SIRPersistentRope::tryCompactTo( SIRWideRopeSnapshot snapshot, SIRPersistentRope& target, SIRWideRopeSnapshot& output ) const noexcept
{
	if ( !isValid( snapshot ) || &target == this || target.m_nGeneration == 0 ) {
		return false;
	}
	// Distinct pool ranges are a caller contract (including partial overlap).
	if ( target.m_Storage.pLeaves == m_Storage.pLeaves || target.m_Storage.pBranches == m_Storage.pBranches ) {
		return false;
	}
	const uint32_t nLeaves = target.m_nLeaves;
	const uint32_t nBranches = target.m_nBranches;
	const uint32_t iRoot = cloneNode( snapshot.iRoot, target );
	if ( iRoot == Failed ) {
		target.m_nLeaves = nLeaves;
		target.m_nBranches = nBranches;
		return false;
	}
	output = { iRoot, target.m_nGeneration };
	return true;
}

bool SIRPersistentRope::hasSummaries( void ) const noexcept
{
	return m_Storage.pLeafSummaries != nullptr && m_Storage.pBranchSummaries != nullptr;
}

SIRWideRopeSummary SIRPersistentRope::summary( uint32_t iNode ) const noexcept
{
	if ( iNode == 0 ) {
		return {};
	}
	return ( iNode & LEAF ) != 0 ? m_Storage.pLeafSummaries[iNode & ~LEAF] : m_Storage.pBranchSummaries[iNode - 1];
}

bool SIRPersistentRope::tryGetSummary( SIRWideRopeSnapshot snapshot, SIRWideRopeSummary& output ) const noexcept
{
	if ( !isValid( snapshot ) || !hasSummaries() ) {
		return false;
	}
	output = summary( snapshot.iRoot );
	return true;
}


void SIRPersistentRope::copyNode( uint32_t iNode, char *pOutput, uint32_t& riOffset ) const noexcept
{
	if ( iNode == 0 ) {
		return;
	}
	if ( iNode & LEAF ) {
		const SIRWideRopeLeaf& rLeaf = m_Storage.pLeaves[iNode & ~LEAF];
		for ( uint32_t i = 0; i < rLeaf.nCount; ++i ) {
			memcpy( pOutput + riOffset, rLeaf.fragments[i].data(), rLeaf.fragments[i].size() );
			riOffset += rLeaf.fragments[i].size();
		}
		return;
	}
	const SIRWideRopeBranch& rBranch = m_Storage.pBranches[iNode - 1];
	for ( uint32_t i = 0; i < rBranch.nCount; ++i ) {
		copyNode( rBranch.iChildren[i], pOutput, riOffset );
	}
}

bool SIRPersistentRope::tryPublish( SIRWideRopeSnapshot snapshot, SIRStringPool& rPool, SIRString& rOutput ) const noexcept
{
	if ( !isValid( snapshot ) || !rPool.isInitialized() || rPool.getScope() != SIRStringPoolScope::ScopedBlob ) {
		return false;
	}
	const uint32_t nBytes = bytes( snapshot.iRoot );
	if ( nBytes == UINT32_MAX || ( rOutput.getPool() && rOutput.getPool() != &rPool ) ) {
		return false;
	}
	char szScratch[256];
	void *pScratch = szScratch;
	const size_t nCapacity = static_cast<size_t>( nBytes ) + 1;
	const SIRContainerAllocator *pAllocator = rPool.getStorageAllocator();
	if ( nCapacity > sizeof( szScratch ) && !SIRRawStorage::tryAllocate( pAllocator, nCapacity, alignof( char ), &pScratch ) ) {
		return false;
	}
	uint32_t iOffset = 0;
	char *pText = static_cast<char *>( pScratch );
	copyNode( snapshot.iRoot, pText, iOffset );
	const bool bResult = iOffset == nBytes && rOutput.tryAssignInPool( rPool, { pText, nBytes } );
	if ( pScratch != szScratch ) {
		SIRRawStorage::deallocate( pAllocator, pScratch, nCapacity, alignof( char ) );
	}
	return bResult;
}
