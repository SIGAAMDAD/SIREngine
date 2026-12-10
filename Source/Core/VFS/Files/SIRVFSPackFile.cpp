/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================*/

#include <Core/VFS/Files/SIRVFSPackFile.h>

// Pack mutation is excluded from runtime builds by the editor/runtime build
// definition. No runtime flag can enable pack writes.
#ifndef SIR_BUILD_EDITOR
#define SIR_VFS_PACK_WRITE_FORBIDDEN 1
#endif

SIRVFSPackFile::SIRVFSPackFile( void ) noexcept
	: m_pPack( nullptr ),
	  m_Resource{},
	  m_Source{},
	  m_nCursor( 0 ),
	  m_bOpen( false )
{
}

SIRVFSPackFile::~SIRVFSPackFile( void ) noexcept
{
}

bool SIRVFSPackFile::isOpen( void ) const noexcept
{
	return m_bOpen;
}

SIRFileResult SIRVFSPackFile::bind( const SIRPack *pPack, const SIRPackResource& rResource, const SIRPackChunkSource& rSource ) noexcept
{
	if ( pPack == nullptr || !pPack->isOpen() ) {
		return SIRFileResult::FileInvalidArgument;
	}
	if ( m_bOpen ) {
		return SIRFileResult::FileInvalidArgument;
	}
	m_pPack = pPack;
	m_Resource = rResource;
	m_Source = rSource;
	m_nCursor = 0;
	m_bOpen = true;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRVFSPackFile::read( void *pDestination, uint64_t nBytes, uint64_t *pTransferred ) noexcept
{
	return readShard( m_nCursor, pDestination, nBytes, pTransferred );
}

SIRFileResult SIRVFSPackFile::readAt( uint64_t nOffset, void *pDestination, uint64_t nBytes, uint64_t *pTransferred ) const noexcept
{
	return const_cast<SIRVFSPackFile *>( this )->readShard( nOffset, pDestination, nBytes, pTransferred );
}

SIRFileResult SIRVFSPackFile::write( const void *pSource, uint64_t nBytes, uint64_t *pTransferred ) noexcept
{
	return SIRFileResult::FileAccessDenied;
}

SIRFileResult SIRVFSPackFile::writeAt( uint64_t nOffset, const void *pSource, uint64_t nBytes, uint64_t *pTransferred ) noexcept
{
	return SIRFileResult::FileAccessDenied;
}

SIRFileResult SIRVFSPackFile::seek( int64_t nOffset, SIRFileSeekOrigin eOrigin, uint64_t *pPosition ) noexcept
{
	if ( pPosition == nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}
	if ( !m_bOpen ) {
		return SIRFileResult::FileClosed;
	}

	uint64_t nNewPosition = m_nCursor;
	switch ( eOrigin ) {
	case SIRFileSeekOrigin::SeekSet:
		nNewPosition = ( nOffset < 0 ) ? 0 : static_cast<uint64_t>( nOffset );
		break;
	case SIRFileSeekOrigin::SeekCur: {
		const int64_t nCandidate = static_cast<int64_t>( m_nCursor ) + nOffset;
		nNewPosition = ( nCandidate < 0 ) ? 0 : static_cast<uint64_t>( nCandidate );
		break;
	}
	case SIRFileSeekOrigin::SeekEnd: {
		const int64_t nCandidate = static_cast<int64_t>( m_Resource.nLogicalBytes ) + nOffset;
		nNewPosition = ( nCandidate < 0 ) ? 0 : static_cast<uint64_t>( nCandidate );
		break;
	}
	default:
		return SIRFileResult::FileInvalidArgument;
	}

	if ( nNewPosition > m_Resource.nLogicalBytes ) {
		nNewPosition = m_Resource.nLogicalBytes;
	}
	m_nCursor = nNewPosition;
	*pPosition = m_nCursor;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRVFSPackFile::tell( uint64_t *pPosition ) const noexcept
{
	if ( pPosition == nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}
	if ( !m_bOpen ) {
		return SIRFileResult::FileClosed;
	}
	*pPosition = m_nCursor;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRVFSPackFile::getSize( uint64_t *pBytes ) const noexcept
{
	if ( pBytes == nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}
	if ( !m_bOpen ) {
		return SIRFileResult::FileClosed;
	}
	*pBytes = m_Resource.nLogicalBytes;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRVFSPackFile::flush( void ) noexcept
{
	return SIRFileResult::FileOk;
}

SIRFileResult SIRVFSPackFile::truncate( uint64_t nBytes ) noexcept
{
	return SIRFileResult::FileAccessDenied;
}

SIRFileResult SIRVFSPackFile::readShard( uint64_t nOffset, void *pDestination, uint64_t nBytes, uint64_t *pTransferred ) const noexcept
{
	if ( pTransferred == nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}
	*pTransferred = 0;
	if ( !m_bOpen || m_pPack == nullptr || pDestination == nullptr ) {
		return SIRFileResult::FileClosed;
	}

	const SIRPackResult eResult =
		m_pPack->readAt( m_Source.chunk.nShardIndex, m_Source.chunk.nOffset + nOffset, { static_cast<uint8_t *>( pDestination ), nBytes }, pTransferred );
	if ( eResult == SIRPackResult::PackOk ) {
		m_nCursor += *pTransferred;
		return SIRFileResult::FileOk;
	}
	if ( eResult == SIRPackResult::PackTruncated ) {
		return SIRFileResult::FileEndOfFile;
	}
	return SIRFileResult::FileIoError;
}
