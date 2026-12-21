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

#include <Core/VFS/Files/SIRVFSNativeFile.h>
#include <new>

SIRVFSNativeFile::SIRVFSNativeFile( void ) noexcept
	: m_File(),
	  m_nGrantedOps( 0 ),
	  m_bOpen( false )
{
}

SIRVFSNativeFile::~SIRVFSNativeFile( void ) noexcept
{
	static_cast<void>( close() );
}

bool SIRVFSNativeFile::isOpen( void ) const noexcept
{
	return m_bOpen;
}

SIRFileResult SIRVFSNativeFile::open( SIRStringView path, uint32_t nFlags, uint32_t nGrantedOps ) noexcept
{
	if ( path.getData() == nullptr || m_bOpen ) {
		return SIRFileResult::FileInvalidArgument;
	}
	const SIRFileResult eOpen = m_File.open( path, nFlags );
	if ( eOpen != SIRFileResult::FileOk ) {
		return eOpen;
	}
	m_nGrantedOps = nGrantedOps;
	m_bOpen = true;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRVFSNativeFile::adopt( SIRPlatformFile&& pFile, uint32_t nGrantedOps ) noexcept
{
	if ( m_bOpen || !pFile.isOpen() ) {
		return SIRFileResult::FileInvalidArgument;
	}
	m_File.~SIRPlatformFile();
	::new ( static_cast<void *>( &m_File ) ) SIRPlatformFile( static_cast<SIRPlatformFile&&>( pFile ) );
	m_nGrantedOps = nGrantedOps;
	m_bOpen = true;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRVFSNativeFile::close( void ) noexcept
{
	if ( !m_bOpen ) {
		return SIRFileResult::FileOk;
	}
	const SIRFileResult eClose = m_File.close();
	m_bOpen = false;
	m_nGrantedOps = 0;
	return eClose;
}

SIRFileResult SIRVFSNativeFile::mapReadOnly( uint64_t nOffset, uint64_t nBytes, SIRPlatformFileMapping& rMapping ) const noexcept
{
	if ( !m_bOpen || ( m_nGrantedOps & static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ) ) == 0 ) {
		return SIRFileResult::FileAccessDenied;
	}
	return rMapping.map( m_File, nOffset, nBytes, SIRFileMapMode::FileMapReadOnly );
}

SIRFileResult SIRVFSNativeFile::read( void *pDestination, uint64_t nBytes, uint64_t *pTransferred ) noexcept
{
	if ( !m_bOpen || ( m_nGrantedOps & static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ) ) == 0 ) {
		return SIRFileResult::FileAccessDenied;
	}
	return m_File.read( pDestination, nBytes, pTransferred );
}

SIRFileResult SIRVFSNativeFile::readAt( uint64_t nOffset, void *pDestination, uint64_t nBytes, uint64_t *pTransferred ) const noexcept
{
	if ( !m_bOpen || ( m_nGrantedOps & static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ) ) == 0 ) {
		return SIRFileResult::FileAccessDenied;
	}
	return m_File.readAt( nOffset, pDestination, nBytes, pTransferred );
}

SIRFileResult SIRVFSNativeFile::write( const void *pSource, uint64_t nBytes, uint64_t *pTransferred ) noexcept
{
	if ( !m_bOpen || ( m_nGrantedOps & static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite ) ) == 0 ) {
		return SIRFileResult::FileAccessDenied;
	}
	return m_File.write( pSource, nBytes, pTransferred );
}

SIRFileResult SIRVFSNativeFile::writeAt( uint64_t nOffset, const void *pSource, uint64_t nBytes, uint64_t *pTransferred ) noexcept
{
	if ( !m_bOpen || ( m_nGrantedOps & static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite ) ) == 0 ) {
		return SIRFileResult::FileAccessDenied;
	}
	return m_File.writeAt( nOffset, pSource, nBytes, pTransferred );
}

SIRFileResult SIRVFSNativeFile::seek( int64_t nOffset, SIRFileSeekOrigin eOrigin, uint64_t *pPosition ) noexcept
{
	if ( !m_bOpen ) {
		return SIRFileResult::FileAccessDenied;
	}
	return m_File.seek( nOffset, eOrigin, pPosition );
}

SIRFileResult SIRVFSNativeFile::tell( uint64_t *pPosition ) const noexcept
{
	if ( !m_bOpen ) {
		return SIRFileResult::FileAccessDenied;
	}
	return m_File.tell( pPosition );
}

SIRFileResult SIRVFSNativeFile::getSize( uint64_t *pBytes ) const noexcept
{
	if ( !m_bOpen ) {
		return SIRFileResult::FileAccessDenied;
	}
	return m_File.getSize( pBytes );
}

SIRFileResult SIRVFSNativeFile::flush( void ) noexcept
{
	if ( !m_bOpen ) {
		return SIRFileResult::FileAccessDenied;
	}
	return m_File.flush();
}

SIRFileResult SIRVFSNativeFile::truncate( uint64_t nBytes ) noexcept
{
	if ( !m_bOpen || ( m_nGrantedOps & static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite ) ) == 0 ) {
		return SIRFileResult::FileAccessDenied;
	}
	return m_File.truncate( nBytes );
}
