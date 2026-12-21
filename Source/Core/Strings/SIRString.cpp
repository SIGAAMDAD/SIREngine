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

#include <Core/Strings/SIRString.h>
#include <Core/Base/SIRByteOps.h>
#include <Core/Strings/Storage/SIRStringWordCodec.h>
#include <Core/Strings/Storage/SIRSegmentedText.h>

// A temporary edit is never a published string. It has no identity and cannot escape.
class SIRStringEditScratch final
{
public:
	explicit SIRStringEditScratch( const SIRContainerAllocator *pAllocator ) noexcept
		: m_pAllocator( pAllocator )
	{
	}
	~SIRStringEditScratch() noexcept
	{
		if ( m_pData && m_pData != m_szInline ) {
			SIRRawStorage::deallocate( m_pAllocator, m_pData, m_nBytes, alignof( char ) );
		}
	}
	SIRStringEditScratch( const SIRStringEditScratch& ) = delete;
	SIRStringEditScratch& operator=( const SIRStringEditScratch& ) = delete;
	SIRStringEditScratch( SIRStringEditScratch&& ) = delete;
	SIRStringEditScratch& operator=( SIRStringEditScratch&& ) = delete;
	bool tryAcquire( uint32_t nBytes ) noexcept
	{
		if ( nBytes <= sizeof( m_szInline ) ) {
			m_pData = m_szInline;
			return true;
		}
		void *pMemory = nullptr;
		if ( !SIRRawStorage::tryAllocate( m_pAllocator, nBytes, alignof( char ), &pMemory ) ) {
			return false;
		}
		m_pData = static_cast<char *>( pMemory );
		m_nBytes = nBytes;
		return true;
	}
	char *data( void ) noexcept { return m_pData; }
private:
	const SIRContainerAllocator *m_pAllocator;
	char *m_pData = nullptr;
	uint32_t m_nBytes = 0;
	char m_szInline[256];
};

SIRString::SIRString( const SIRContainerAllocator *pAllocator ) noexcept
	: m_pAllocator( pAllocator )
{
}

SIRString::SIRString( size_type nLimit, const SIRContainerAllocator *pScratch, SIRStringEncoding eEncoding, uint8_t nWordBits, bool bBlobOnly, uint32_t nSegmentLimit ) noexcept
	: m_pAllocator( pScratch ), m_nLimit( nLimit ), m_eEncoding( eEncoding ), m_nWordBits( nWordBits ), m_bBlobOnly( bBlobOnly ), m_nSegmentLimit( nSegmentLimit )
{
	SIR_CHECK( nLimit <= max_size() );
}

SIRString::SIRString( SIRStringPool& rPool, const SIRContainerAllocator *pScratch ) noexcept
	: m_pAllocator( pScratch ), m_pPool( &rPool )
{
	SIR_CHECK( rPool.isInitialized() );
}

SIRString::SIRString( std::nullptr_t ) noexcept
	: SIRString( static_cast<const SIRContainerAllocator *>( nullptr ) )
{
}

SIRString::SIRString( const SIRContainerAllocator *pAllocator, const char *szText )
	: SIRString( szText, pAllocator )
{
}

SIRString::SIRString( const char *szText, const SIRContainerAllocator *pAllocator )
	: SIRString( pAllocator )
{
	assign( szText );
}

SIRString::SIRString( const char *pBytes, size_type nBytes, const SIRContainerAllocator *pAllocator )
	: SIRString( pAllocator )
{
	assign( pBytes, nBytes );
}

SIRString::SIRString( SIRStringView view, const SIRContainerAllocator *pAllocator )
	: SIRString( pAllocator )
{
	assign( view );
}

SIRString::SIRString( size_type nCount, char nValue, const SIRContainerAllocator *pAllocator )
	: SIRString( pAllocator )
{
	assign( nCount, nValue );
}

SIRString::SIRString( const SIRString& rOther )
	: SIRString( rOther, rOther.m_pAllocator )
{
}

SIRString::SIRString( const SIRString& rOther, const SIRContainerAllocator *pAllocator )
	: m_pAllocator( pAllocator ), m_pPool( rOther.m_pPool ), m_nLimit( rOther.m_nLimit ), m_eEncoding( rOther.m_eEncoding ), m_nWordBits( rOther.m_nWordBits ), m_bBlobOnly( rOther.m_bBlobOnly ), m_nSegmentLimit( rOther.m_nSegmentLimit )
{
	if ( rOther.m_Atom ) {
		SIR_CHECK( rOther.m_pPool->tryRetain( rOther.m_Atom ) );
		m_Atom = rOther.m_Atom;
		m_nLength = rOther.m_nLength;
	}
}

SIRString::SIRString( SIRString&& rOther ) noexcept
	: m_pAllocator( rOther.m_pAllocator ), m_pPool( rOther.m_pPool ), m_Atom( rOther.m_Atom ),
	  m_nLength( rOther.m_nLength ), m_nLimit( rOther.m_nLimit ), m_eEncoding( rOther.m_eEncoding ), m_nWordBits( rOther.m_nWordBits ), m_bBlobOnly( rOther.m_bBlobOnly ), m_nSegmentLimit( rOther.m_nSegmentLimit )
{
	rOther.releaseDecoded();
	rOther.m_Atom.reset();
	rOther.m_nLength = 0;
	rOther.m_pData = nullptr;
}

SIRString::~SIRString( void ) noexcept
{
	release();
}

SIRString& SIRString::operator=( const SIRString& rOther )
{
	checkResult( tryAssign( rOther ) );
	return *this;
}

SIRString& SIRString::operator=( SIRString&& rOther ) noexcept
{
	SIR_CHECK( try_move_from( rOther ) );
	return *this;
}

bool SIRString::try_move_from( SIRString& rOther ) noexcept
{
	if ( this == &rOther ) {
		return true;
	}
	if ( m_pPool && rOther.m_pPool && m_pPool != rOther.m_pPool ) {
		return false;
	}
	if ( !acceptsValue( rOther ) ) {
		return false;
	}
	release();
	rOther.releaseDecoded();
	if ( !m_pPool ) {
		m_pPool = rOther.m_pPool;
	}
	m_Atom = rOther.m_Atom;
	m_nLength = rOther.m_nLength;
	rOther.m_Atom.reset();
	rOther.m_nLength = 0;
	rOther.m_pData = nullptr;
	return true;
}

bool SIRString::tryBindPool( SIRStringPool& rPool ) noexcept
{
	if ( !acceptsPool( rPool ) || ( m_Atom && m_pPool != &rPool ) ) {
		return false;
	}
	m_pPool = &rPool;
	return true;
}

bool SIRString::tryAssignInPool( SIRStringPool& rPool, SIRStringView view ) noexcept
{
	if ( !acceptsPool( rPool ) || ( m_pPool && m_pPool != &rPool ) ) {
		return false;
	}
	SIRStringPool *pPrevious = m_pPool;
	m_pPool = &rPool;
	if ( tryAssign( view ) ) {
		return true;
	}
	m_pPool = pPrevious;
	return false;
}

bool SIRString::tryAssignAtom( SIRStringPool& rPool, SIRStringAtom atom ) noexcept
{
	if ( !acceptsPool( rPool ) || ( m_pPool && m_pPool != &rPool ) ) {
		return false;
	}
	if ( !rPool.tryRetain( atom ) ) {
		return false;
	}
	const size_type nLength = rPool.getDecodedByteLength( atom );
	bool bValid = nLength <= m_nLimit;
	if ( bValid && m_eEncoding != SIRStringEncoding::Raw ) {
		char szText[14];
		uint32_t nWritten = 0;
		uint64_t nWord = 0;
		bValid = rPool.try_decode_into( atom, szText, sizeof( szText ), nWritten ) &&
			SIRStringWordCodec::tryEncode( { szText, nWritten }, m_eEncoding, m_nWordBits, nWord );
	}
	if ( bValid && m_nSegmentLimit ) {
		bValid = SIRSegmentedText::count( rPool.peekEncodedExternal( atom ), nLength ) <= m_nSegmentLimit;
	}
	if ( !bValid ) {
		rPool.releaseOwned( atom );
		return false;
	}
	adopt( rPool, atom, nLength );
	return true;
}

SIRStringAtom SIRString::getAtom( void ) const noexcept
{
	return m_Atom;
}

SIRStringPool *SIRString::getPool( void ) const noexcept
{
	return m_pPool;
}

bool SIRString::isBlob( void ) const noexcept
{
	return m_pPool && m_pPool->getScope() == SIRStringPoolScope::ScopedBlob;
}

bool SIRString::tryGetView( SIRStringView& rView ) const noexcept
{
	if ( !m_Atom ) {
		rView = { "", 0 };
		return true;
	}
	if ( !m_pData ) {
		uint32_t nBytes = 0;
		m_pData = m_pPool->peekRaw( m_Atom, nBytes );
		if ( !m_pData ) {
			SIRStringLease lease;
			if ( !m_pPool->try_acquire( m_Atom, lease ) ) {
				return false;
			}
			// Raw entries were already resolved above. Only an encoded slot
			// reaches this branch, and its pin is transferred to this owner.
			SIR_CHECK( lease.m_nSlot < m_pPool->m_nCacheSlots );
			m_nDecodedSlot = lease.m_nSlot + 1;
			m_pData = lease.m_pData;
			lease.m_pPool = nullptr;
		}
	}
	rView = { m_pData, m_nLength };
	return true;
}

void SIRString::releaseDecoded( void ) const noexcept
{
	if ( m_nDecodedSlot ) {
		const uint32_t iSlot = m_nDecodedSlot - 1;
		m_nDecodedSlot = 0;
		m_pData = nullptr;
		m_pPool->releaseOwnerPin( iSlot );
	}
}

void SIRString::release( void ) noexcept
{
	releaseDecoded();
	if ( m_Atom ) {
		m_pPool->releaseOwned( m_Atom );
	}
	m_Atom.reset();
	m_nLength = 0;
	m_pData = nullptr;
}

void SIRString::adopt( SIRStringPool& rPool, SIRStringAtom atom, size_type nLength ) noexcept
{
	// Caller already holds one reference, including when replacing with the same atom.
	release();
	m_pPool = &rPool;
	m_Atom = atom;
	m_nLength = nLength;
}

bool SIRString::tryTextLength( const char *szText, size_type *pnBytes ) noexcept
{
	if ( !szText || !pnBytes ) {
		return false;
	}
	const size_t nLength = strlen( szText );
	if ( nLength > max_size() ) {
		return false;
	}
	*pnBytes = static_cast<size_type>( nLength );
	return true;
}

bool SIRString::tryAssignBytes( const char *pBytes, size_type nBytes ) noexcept
{
	if ( nBytes > m_nLimit || ( !pBytes && nBytes ) ) {
		return false;
	}
	if ( nBytes == 0 ) {
		clear();
		return true;
	}
	SIRStringPool *pPool = m_pPool ? m_pPool : SIRStringPool::getProcessPool();
	if ( !pPool || !acceptsPool( *pPool ) ) {
		return false;
	}
	if ( m_pData ) {
		const uintptr_t nBase = reinterpret_cast<uintptr_t>( m_pData );
		const uintptr_t nSource = reinterpret_cast<uintptr_t>( pBytes );
		if ( nSource >= nBase && nSource - nBase <= m_nLength && nBytes > m_nLength + 1 - ( nSource - nBase ) ) {
			return false;
		}
	}
	if ( m_nSegmentLimit ) {
		return SIRSegmentedText::tryReplace( *this, 0, size(), { pBytes, nBytes } );
	}
	SIRStringAtom atom;
	bool bInterned = false;
	if ( m_eEncoding == SIRStringEncoding::Raw ) {
		bInterned = pPool->tryInternOwned( { pBytes, nBytes }, atom );
	} else {
		uint64_t nWord = 0;
		bInterned = SIRStringWordCodec::tryEncode( { pBytes, nBytes }, m_eEncoding, m_nWordBits, nWord ) &&
			pPool->tryInternEncoded( { pBytes, nBytes }, m_eEncoding, nWord, atom );
	}
	if ( !bInterned ) {
		return false;
	}
	adopt( *pPool, atom, nBytes );
	return true;
}

bool SIRString::tryAssign( const SIRString& rOther ) noexcept
{
	if ( this == &rOther ) {
		return true;
	}
	if ( !acceptsValue( rOther ) || ( m_pPool && rOther.m_pPool && m_pPool != rOther.m_pPool ) ) {
		return false;
	}
	if ( !rOther.m_Atom ) {
		clear();
		if ( !m_pPool ) {
			m_pPool = rOther.m_pPool;
		}
		return true;
	}
	if ( !rOther.m_pPool->tryRetain( rOther.m_Atom ) ) {
		return false;
	}
	adopt( *rOther.m_pPool, rOther.m_Atom, rOther.m_nLength );
	return true;
}

bool SIRString::tryReplaceBytes( size_type iIndex, size_type nCount, const char *pBytes, size_type nBytes ) noexcept
{
	if ( !pBytes && nBytes ) {
		return false;
	}
	return tryReplaceInternal( iIndex, nCount, pBytes, nBytes, nullptr );
}

bool SIRString::tryReplaceFill( size_type iIndex, size_type nCount, size_type nBytes, char nValue ) noexcept
{
	return tryReplaceInternal( iIndex, nCount, nullptr, nBytes, &nValue );
}

bool SIRString::tryReplaceInternal( size_type iIndex, size_type nCount, const char *pBytes, size_type nBytes, const char *pFill ) noexcept
{
	if ( iIndex > size() ) {
		return false;
	}
	const size_type nRemoved = minCount( nCount, size() - iIndex );
	const uint64_t nRequired = static_cast<uint64_t>( size() - nRemoved ) + nBytes;
	if ( nRequired > m_nLimit ) {
		return false;
	}
	if ( m_pData && pBytes ) {
		const uintptr_t nBase = reinterpret_cast<uintptr_t>( m_pData );
		const uintptr_t nSource = reinterpret_cast<uintptr_t>( pBytes );
		if ( nSource >= nBase && nSource - nBase <= size() && nBytes > size() + 1 - ( nSource - nBase ) ) {
			return false;
		}
	}
	if ( m_nSegmentLimit && !pFill ) {
		return SIRSegmentedText::tryReplace( *this, iIndex, nRemoved, { pBytes, nBytes } );
	}
	SIRStringEditScratch scratch( getScratchAllocator() );
	if ( !scratch.tryAcquire( static_cast<size_type>( nRequired ) + 1 ) ) {
		return false;
	}
	char *pDestination = scratch.data();
	const size_type iTail = iIndex + nRemoved;
	if ( !tryReadBytes( 0, pDestination, iIndex ) || !tryReadBytes( iTail, pDestination + iIndex + nBytes, size() - iTail ) ) {
		return false;
	}
	if ( nBytes ) {
		if ( pFill ) {
			memset( pDestination + iIndex, *pFill, nBytes );
		} else {
			memcpy( pDestination + iIndex, pBytes, nBytes );
		}
	}
	pDestination[nRequired] = '\0';
	return tryAssignBytes( pDestination, static_cast<size_type>( nRequired ) );
}

bool SIRString::trySetByte( size_type iIndex, char nValue ) noexcept
{
	return iIndex < size() && tryReplaceBytes( iIndex, 1, &nValue, 1 );
}

bool SIRString::try_reserve_rounded( size_type nCharacters ) noexcept
{
	return tryReserve( nCharacters );
}

bool SIRString::try_append_batch( const SIRStringView *pViews, uint32_t nCount ) noexcept
{
	if ( nCount == 0 ) {
		return true;
	}
	if ( !pViews ) {
		return false;
	}
	SIRStringView original;
	const bool bContiguous = tryGetView( original );
	uint64_t nRequired = size();
	for ( uint32_t iView = 0; iView < nCount; ++iView ) {
		const SIRStringView view = pViews[iView];
		if ( !SIRStringOps::isValid( view ) || ( bContiguous && SIRByteOps::rangesOverlap( view.data(), view.size(), original.data(), original.size() + 1 ) ) ) {
			return false;
		}
		nRequired += view.size();
		if ( nRequired > m_nLimit ) {
			return false;
		}
	}
	SIRStringEditScratch scratch( getScratchAllocator() );
	if ( !scratch.tryAcquire( static_cast<size_type>( nRequired ) + 1 ) ) {
		return false;
	}
	char *pDestination = scratch.data();
	if ( !tryReadBytes( 0, pDestination, size() ) ) {
		return false;
	}
	pDestination += size();
	for ( uint32_t iView = 0; iView < nCount; ++iView ) {
		if ( pViews[iView].size() ) {
			memcpy( pDestination, pViews[iView].data(), pViews[iView].size() );
			pDestination += pViews[iView].size();
		}
	}
	*pDestination = '\0';
	return tryAssignBytes( scratch.data(), static_cast<size_type>( nRequired ) );
}

void SIRString::swap( SIRString& rOther ) noexcept
{
	if ( this == &rOther ) {
		return;
	}
	SIR_CHECK( acceptsValue( rOther ) && rOther.acceptsValue( *this ) );
	SIR_CHECK( !m_pPool || !rOther.m_pPool || m_pPool == rOther.m_pPool );
	releaseDecoded();
	rOther.releaseDecoded();
	if ( !m_pPool ) {
		m_pPool = rOther.m_pPool;
	}
	if ( !rOther.m_pPool ) {
		rOther.m_pPool = m_pPool;
	}
	std::swap( m_Atom, rOther.m_Atom );
	std::swap( m_nLength, rOther.m_nLength );
	std::swap( m_pData, rOther.m_pData );
}

bool SIRString::tryAssignExternal( SIRStringExternalStorage& rStorage, size_type nBytes, bool& rAdopted ) noexcept
{
	rAdopted = false;
	if ( nBytes > m_nLimit ) {
		return false;
	}
	if ( nBytes == 0 ) {
		clear();
		return true;
	}
	SIRStringPool *pPool = m_pPool ? m_pPool : SIRStringPool::getProcessPool();
	SIRStringAtom atom;
	if ( !pPool || !acceptsPool( *pPool ) || !pPool->tryInternExternal( rStorage, nBytes, atom, rAdopted ) ) {
		return false;
	}
	adopt( *pPool, atom, nBytes );
	return true;
}

bool SIRString::acceptsPool( const SIRStringPool& rPool ) const noexcept
{
	return rPool.isInitialized() && ( !m_bBlobOnly || rPool.getScope() == SIRStringPoolScope::ScopedBlob );
}

bool SIRString::acceptsValue( const SIRString& rOther ) const noexcept
{
	if ( rOther.size() > m_nLimit || ( rOther.m_pPool && !acceptsPool( *rOther.m_pPool ) ) ) {
		return false;
	}
	if ( m_nSegmentLimit && SIRSegmentedText::count( rOther.getEncodedExternal(), rOther.size() ) > m_nSegmentLimit ) {
		return false;
	}
	const bool bSameEncoding = m_eEncoding == rOther.m_eEncoding && m_nWordBits == rOther.m_nWordBits;
	if ( m_eEncoding == SIRStringEncoding::Raw || rOther.empty() || bSameEncoding ) {
		return true;
	}
	char szText[14];
	uint32_t nWritten = 0;
	uint64_t nWord = 0;
	return rOther.m_pPool->try_decode_into( rOther.m_Atom, szText, sizeof( szText ), nWritten ) &&
		SIRStringWordCodec::tryEncode( { szText, nWritten }, m_eEncoding, m_nWordBits, nWord );
}

bool SIRString::tryAssignExisting( SIRStringView view ) noexcept
{
	SIRStringPool *pPool = m_pPool ? m_pPool : SIRStringPool::getProcessPool();
	if ( !pPool || !acceptsPool( *pPool ) || view.size() > m_nLimit ) {
		return false;
	}
	if ( m_eEncoding != SIRStringEncoding::Raw ) {
		return false;
	}
	SIRStringAtom atom;
	if ( !pPool->tryFindOwned( view, atom ) ) {
		return false;
	}
	adopt( *pPool, atom, view.size() );
	return true;
}

bool SIRString::tryAssignEncodedExternal( SIRStringView view, SIRStringExternalStorage& rStorage, bool& rAdopted ) noexcept
{
	rAdopted = false;
	if ( view.size() > m_nLimit || m_eEncoding != SIRStringEncoding::Raw ) {
		return false;
	}
	if ( view.empty() ) {
		clear();
		return true;
	}
	SIRStringPool *pPool = m_pPool ? m_pPool : SIRStringPool::getProcessPool();
	SIRStringAtom atom;
	if ( !pPool || !acceptsPool( *pPool ) || !pPool->tryInternEncodedExternal( view, rStorage, atom, rAdopted ) ) {
		return false;
	}
	if ( m_nSegmentLimit && SIRSegmentedText::count( pPool->peekEncodedExternal( atom ), view.size() ) > m_nSegmentLimit ) {
		pPool->releaseOwned( atom );
		return false;
	}
	adopt( *pPool, atom, view.size() );
	return true;
}

const SIRStringExternalStorage *SIRString::getEncodedExternal( void ) const noexcept
{
	return m_Atom ? m_pPool->peekEncodedExternal( m_Atom ) : nullptr;
}

const SIRContainerAllocator *SIRString::getScratchAllocator( void ) const noexcept
{
	SIRStringPool *pPool = m_pPool ? m_pPool : SIRStringPool::getProcessPool();
	const SIRContainerAllocator *pAllocator = pPool ? pPool->getStorageAllocator() : nullptr;
	return pPool ? pAllocator : m_pAllocator;
}

bool SIRString::tryReadBytes( size_type iOffset, char *pOutput, size_type nBytes ) const noexcept
{
	if ( iOffset > size() || nBytes > size() - iOffset || ( !pOutput && nBytes ) ) {
		return false;
	}
	if ( nBytes == 0 ) {
		return true;
	}
	if ( m_pData ) {
		memcpy( pOutput, m_pData + iOffset, nBytes );
		return true;
	}
	return m_pPool && m_pPool->tryReadBytes( m_Atom, iOffset, pOutput, nBytes );
}

bool SIRString::tryCopyTo( char *pOutput, size_type nCapacity ) const noexcept
{
	if ( !pOutput || nCapacity <= size() || !tryReadBytes( 0, pOutput, size() ) ) {
		return false;
	}
	pOutput[size()] = '\0';
	return true;
}

bool SIRString::try_substr( size_type iIndex, size_type nCount, SIRString& rOutput ) const noexcept
{
	if ( iIndex > size() || ( m_pPool && rOutput.m_pPool && m_pPool != rOutput.m_pPool ) ) {
		return false;
	}
	const size_type nBytes = minCount( nCount, size() - iIndex );
	if ( nBytes > rOutput.m_nLimit ) {
		return false;
	}
	SIRStringEditScratch scratch( getScratchAllocator() );
	if ( !scratch.tryAcquire( nBytes + 1 ) || !tryReadBytes( iIndex, scratch.data(), nBytes ) ) {
		return false;
	}
	if ( m_pPool && !rOutput.m_pPool ) {
		return rOutput.tryAssignInPool( *m_pPool, { scratch.data(), nBytes } );
	}
	return rOutput.tryAssignBytes( scratch.data(), nBytes );
}

bool SIRString::tryReplace( size_type iIndex, size_type nCount, const SIRString& rOther ) noexcept
{
	if ( iIndex > size() || ( m_pPool && rOther.m_pPool && m_pPool != rOther.m_pPool ) ) {
		return false;
	}
	if ( empty() && !m_pPool ) {
		return tryAssign( rOther );
	}
	SIRStringView view;
	if ( rOther.tryGetView( view ) ) {
		return tryReplace( iIndex, nCount, view );
	}
	SIRStringEditScratch scratch( getScratchAllocator() );
	if ( !scratch.tryAcquire( rOther.size() + 1 ) || !rOther.tryReadBytes( 0, scratch.data(), rOther.size() ) ) {
		return false;
	}
	return tryReplaceBytes( iIndex, nCount, scratch.data(), rOther.size() );
}

int SIRString::compare( SIRStringView text ) const noexcept
{
	SIR_CHECK( SIRStringOps::isValid( text ) );
	SIRStringView view;
	if ( tryGetView( view ) ) {
		return SIRStringOps::compare( view, text );
	}
	char szBytes[256];
	const uint32_t nCommon = minCount( size(), text.size() );
	uint32_t iByte = 0;
	while ( iByte < nCommon ) {
		const uint32_t nBytes = minCount( nCommon - iByte, sizeof( szBytes ) );
		SIR_CHECK( tryReadBytes( iByte, szBytes, nBytes ) );
		const int nCompare = memcmp( szBytes, text.data() + iByte, nBytes );
		if ( nCompare ) {
			return nCompare;
		}
		iByte += nBytes;
	}
	return size() < text.size() ? -1 : static_cast<int>( size() > text.size() );
}

int SIRString::compare( const SIRString& rOther ) const noexcept
{
	if ( m_pPool == rOther.m_pPool && m_Atom == rOther.m_Atom ) {
		return 0;
	}
	SIRStringView view;
	if ( rOther.tryGetView( view ) ) {
		return compare( view );
	}
	char szLeft[256];
	char szRight[256];
	const uint32_t nCommon = minCount( size(), rOther.size() );
	uint32_t iByte = 0;
	while ( iByte < nCommon ) {
		const uint32_t nBytes = minCount( nCommon - iByte, sizeof( szLeft ) );
		SIR_CHECK( tryReadBytes( iByte, szLeft, nBytes ) && rOther.tryReadBytes( iByte, szRight, nBytes ) );
		const int nCompare = memcmp( szLeft, szRight, nBytes );
		if ( nCompare ) {
			return nCompare;
		}
		iByte += nBytes;
	}
	return size() < rOther.size() ? -1 : static_cast<int>( size() > rOther.size() );
}


bool SIRString::matchesAt( size_type iOffset, SIRStringView view ) const noexcept
{
	if ( !SIRStringOps::isValid( view ) || iOffset > size() || view.size() > size() - iOffset ) {
		return false;
	}
	if ( view.empty() ) {
		return true;
	}
	SIRStringView text;
	if ( tryGetView( text ) ) {
		return memcmp( text.data() + iOffset, view.data(), view.size() ) == 0;
	}
	char szBytes[256];
	for ( uint32_t i = 0; i < view.size(); ) {
		const uint32_t nBytes = minCount( view.size() - i, sizeof( szBytes ) );
		if ( !tryReadBytes( iOffset + i, szBytes, nBytes ) || memcmp( szBytes, view.data() + i, nBytes ) != 0 ) {
			return false;
		}
		i += nBytes;
	}
	return true;
}

SIRString::size_type SIRString::find( SIRStringView needle, size_type iStart ) const noexcept
{
	if ( !SIRStringOps::isValid( needle ) || iStart > size() || needle.size() > size() - iStart ) {
		return npos;
	}
	SIRStringView text;
	if ( tryGetView( text ) ) {
		const size_type iFound = SIRStringOps::find( { text.data() + iStart, size() - iStart }, needle );
		return iFound == npos ? npos : iStart + iFound;
	}
	for ( size_type i = iStart; i <= size() - needle.size(); ++i ) {
		if ( matchesAt( i, needle ) ) {
			return i;
		}
	}
	return npos;
}

bool SIRString::matchesAt( size_type iOffset, const SIRString& rNeedle ) const noexcept
{
	if ( iOffset > size() || rNeedle.size() > size() - iOffset ) {
		return false;
	}
	char szNeedle[256];
	char szText[256];
	for ( size_type iCompared = 0; iCompared < rNeedle.size(); ) {
		const size_type nBytes = minCount( rNeedle.size() - iCompared, sizeof( szNeedle ) );
		if ( !rNeedle.tryReadBytes( iCompared, szNeedle, nBytes ) || !tryReadBytes( iOffset + iCompared, szText, nBytes ) ) {
			return false;
		}
		if ( memcmp( szNeedle, szText, nBytes ) != 0 ) {
			return false;
		}
		iCompared += nBytes;
	}
	return true;
}

SIRString::size_type SIRString::find( const SIRString& needle, size_type iStart ) const noexcept
{
	if ( iStart > size() || needle.size() > size() - iStart ) {
		return npos;
	}
	SIRStringView view;
	if ( needle.tryGetView( view ) ) {
		return find( view, iStart );
	}
	for ( size_type i = iStart; i <= size() - needle.size(); ++i ) {
		if ( matchesAt( i, needle ) ) {
			return i;
		}
	}
	return npos;
}

SIRString::size_type SIRString::find( char nValue, size_type iStart ) const noexcept
{
	if ( iStart >= size() ) {
		return npos;
	}
	SIRStringView view;
	if ( tryGetView( view ) ) {
		const uint32_t iFound = SIRStringOps::findByte( { view.data() + iStart, size() - iStart }, nValue );
		return iFound == npos ? npos : iStart + iFound;
	}
	char szBytes[256];
	while ( iStart < size() ) {
		const uint32_t nBytes = minCount( size() - iStart, sizeof( szBytes ) );
		if ( !tryReadBytes( iStart, szBytes, nBytes ) ) {
			return npos;
		}
		const uint32_t iFound = SIRStringOps::findByte( { szBytes, nBytes }, nValue );
		if ( iFound != npos ) {
			return iStart + iFound;
		}
		iStart += nBytes;
	}
	return npos;
}

SIRString::size_type SIRString::rfind( SIRStringView needle, size_type iStart ) const noexcept
{
	if ( !SIRStringOps::isValid( needle ) || needle.size() > size() ) {
		return npos;
	}
	size_type iLast = minCount( iStart, size() - needle.size() );
	if ( needle.empty() ) {
		return iLast;
	}
	SIRStringView view;
	if ( tryGetView( view ) ) {
		return SIRStringOps::rfind( view, needle, iLast );
	}
	for ( ;; ) {
		if ( matchesAt( iLast, needle ) ) {
			return iLast;
		}
		if ( iLast == 0 ) {
			return npos;
		}
		--iLast;
	}
}

SIRString::size_type SIRString::rfind( const SIRString& needle, size_type iStart ) const noexcept
{
	if ( needle.size() > size() ) {
		return npos;
	}
	SIRStringView view;
	if ( needle.tryGetView( view ) ) {
		return rfind( view, iStart );
	}
	size_type iLast = minCount( iStart, size() - needle.size() );
	for ( ;; ) {
		if ( matchesAt( iLast, needle ) ) {
			return iLast;
		}
		if ( iLast == 0 ) {
			return npos;
		}
		--iLast;
	}
}

SIRString::size_type SIRString::rfind( char nValue, size_type iStart ) const noexcept
{
	return rfind( SIRStringView( &nValue, 1 ), iStart );
}

bool SIRString::starts_with( SIRStringView prefix ) const noexcept
{
	return matchesAt( 0, prefix );
}

bool SIRString::ends_with( SIRStringView suffix ) const noexcept
{
	return suffix.size() <= size() && matchesAt( size() - suffix.size(), suffix );
}
