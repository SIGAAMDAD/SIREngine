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

#include <Core/Algorithms/SIRArithmeticOps.h>
#include <Core/Platform/Shared/Files/SIRPlatformFileSystem.h>
#include <Core/Platform/Shared/Files/SIRPlatformFile.h>

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

static_assert( sizeof( off_t ) >= sizeof( int64_t ), "SIREngine requires 64-bit file offsets" );

SIRFileResult SIRPlatformFile::nativeError( int nError, bool bRoot ) noexcept
{
	if ( bRoot ) {
		if ( nError == ELOOP || nError == ENOTDIR ) {
			return SIRFileResult::FileAccessDenied;
		}
		if ( nError == ENAMETOOLONG ) {
			return SIRFileResult::FileOutOfRange;
		}
		if ( nError == EMFILE || nError == ENFILE || nError == ENOMEM ) {
			return SIRFileResult::FileNoSpace;
		}
		if ( nError == EOVERFLOW || nError == EFBIG ) {
			return SIRFileResult::FileIoError;
		}
	}
	switch ( nError ) {
	case ENOENT:
		return SIRFileResult::FileNotFound;
	case EEXIST:
		return SIRFileResult::FileAlreadyExists;
	case EACCES:
	case EPERM:
	case EISDIR:
		return SIRFileResult::FileAccessDenied;
	case ENOSPC:
	case EDQUOT:
		return SIRFileResult::FileNoSpace;
	case EINVAL:
		return SIRFileResult::FileInvalidArgument;
	case EOVERFLOW:
	case EFBIG:
		return SIRFileResult::FileOutOfRange;
	default:
		return SIRFileResult::FileIoError;
	}
}

SIRPlatformFile::SIRPlatformFile( void ) noexcept
	: m_hNativeHandle( -1 ),
	  m_nCursor( 0 ),
	  m_nFlags( 0 )
{
}

SIRPlatformFile::SIRPlatformFile( SIRPlatformFile&& other ) noexcept
	: m_hNativeHandle( other.m_hNativeHandle ),
	  m_nCursor( other.m_nCursor ),
	  m_nFlags( other.m_nFlags )
{
	other.m_hNativeHandle = -1;
	other.m_nCursor = 0;
	other.m_nFlags = 0;
}

SIRPlatformFile::~SIRPlatformFile( void ) noexcept
{
	static_cast<void>( close() );
}

SIRFileResult SIRPlatformFile::open( const char *pszUtf8Path, uint32_t nFlags ) noexcept
{
	if ( isOpen() || pszUtf8Path == nullptr || pszUtf8Path[0] == '\0' || !validFlags( nFlags ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	int nNativeFlags = O_CLOEXEC;
	if ( ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) ) && ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) ) ) {
		nNativeFlags |= O_RDWR;
	} else {
		nNativeFlags |= ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) ) ? O_WRONLY : O_RDONLY;
	}
	if ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) ) {
		nNativeFlags |= O_CREAT;
	}
	if ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate ) ) {
		nNativeFlags |= O_TRUNC;
	}
	if ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenExclusive ) ) {
		nNativeFlags |= O_EXCL;
	}
	if ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenAppend ) ) {
		nNativeFlags |= O_APPEND;
	}

	const int nHandle = ::open( pszUtf8Path, nNativeFlags, 0666 );
	if ( nHandle < 0 ) {
		return SIRPlatformFile::nativeError( errno );
	}

	// Apply sequential/random hints using posix_fadvise
	if ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenSequential ) ) {
		posix_fadvise( nHandle, 0, 0, POSIX_FADV_SEQUENTIAL );
	} else if ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRandom ) ) {
		posix_fadvise( nHandle, 0, 0, POSIX_FADV_RANDOM );
	}

	struct stat info{};

	if ( fstat( nHandle, &info ) != 0 || !S_ISREG( info.st_mode ) || info.st_size < 0 ) {
		::close( nHandle );
		return SIRFileResult::FileIoError;
	}

	m_hNativeHandle = nHandle;
	m_nCursor = ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenAppend ) ) ? static_cast<uint64_t>( info.st_size ) : 0;
	m_nFlags = nFlags;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformFile::close( void ) noexcept
{
	if ( !isOpen() ) {
		return SIRFileResult::FileOk;
	}
	const int nHandle = m_hNativeHandle;
	m_hNativeHandle = -1;
	m_nFlags = 0;
	m_nCursor = 0;
	// Do not retry close on EINTR; the descriptor may already have been reused.
	return ::close( nHandle ) == 0 ? SIRFileResult::FileOk : SIRPlatformFile::nativeError( errno );
}

bool SIRPlatformFile::isOpen( void ) const noexcept
{
	return m_hNativeHandle != -1;
}

SIRFileResult SIRPlatformFile::readAt( uint64_t nOffset, void *pDestination, uint64_t nBytes, uint64_t *pTransferred ) const noexcept
{
	if ( pTransferred == nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}
	*pTransferred = 0;
	if ( !isOpen() ) {
		return SIRFileResult::FileClosed;
	}
	if ( !( m_nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) ) ) {
		return SIRFileResult::FileAccessDenied;
	}
	if ( nBytes != 0 && pDestination == nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}
	if ( nOffset > static_cast<uint64_t>( INT64_MAX ) || nBytes > static_cast<uint64_t>( INT64_MAX ) - nOffset ) {
		return SIRFileResult::FileOutOfRange;
	}
	uint8_t *pOutput = static_cast<uint8_t *>( pDestination );
	while ( *pTransferred < nBytes ) {
		uint64_t nRemaining = nBytes - *pTransferred;
		size_t nStep = static_cast<size_t>( nRemaining < 1024 * 1024 ? nRemaining : 1024 * 1024 );
		const ssize_t nRead = pread( m_hNativeHandle, pOutput + *pTransferred, nStep, static_cast<off_t>( nOffset + *pTransferred ) );
		if ( nRead < 0 && errno == EINTR ) {
			continue;
		}
		if ( nRead < 0 ) {
			return SIRPlatformFile::nativeError( errno );
		}
		if ( nRead == 0 ) {
			return SIRFileResult::FileEndOfFile;
		}
		*pTransferred += static_cast<uint64_t>( nRead );
	}
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformFile::writeAt( uint64_t nOffset, const void *pSource, uint64_t nBytes, uint64_t *pTransferred ) const noexcept
{
	if ( pTransferred == nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}
	*pTransferred = 0;
	if ( !isOpen() ) {
		return SIRFileResult::FileClosed;
	}
	if ( !( m_nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) ) ) {
		return SIRFileResult::FileAccessDenied;
	}
	if ( m_nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenAppend ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	if ( nBytes != 0 && pSource == nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}
	if ( nOffset > static_cast<uint64_t>( INT64_MAX ) || nBytes > static_cast<uint64_t>( INT64_MAX ) - nOffset ) {
		return SIRFileResult::FileOutOfRange;
	}
	const uint8_t *pInput = static_cast<const uint8_t *>( pSource );
	while ( *pTransferred < nBytes ) {
		uint64_t nRemaining = nBytes - *pTransferred;
		size_t nStep = static_cast<size_t>( nRemaining < 1024 * 1024 ? nRemaining : 1024 * 1024 );
		const ssize_t nWritten = pwrite( m_hNativeHandle, pInput + *pTransferred, nStep, static_cast<off_t>( nOffset + *pTransferred ) );
		if ( nWritten < 0 && errno == EINTR ) {
			continue;
		}
		if ( nWritten < 0 ) {
			return SIRPlatformFile::nativeError( errno );
		}
		if ( nWritten == 0 ) {
			return SIRFileResult::FileIoError;
		}
		*pTransferred += static_cast<uint64_t>( nWritten );
	}
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformFile::read( void *pDestination, uint64_t nBytes, uint64_t *pTransferred ) noexcept
{
	SIRFileResult eResult = readAt( m_nCursor, pDestination, nBytes, pTransferred );
	if ( pTransferred != nullptr ) {
		m_nCursor += *pTransferred;
	}
	return eResult;
}

SIRFileResult SIRPlatformFile::write( const void *pSource, uint64_t nBytes, uint64_t *pTransferred ) noexcept
{
	if ( !( m_nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenAppend ) ) ) {
		SIRFileResult eResult = writeAt( m_nCursor, pSource, nBytes, pTransferred );
		if ( pTransferred != nullptr ) {
			m_nCursor += *pTransferred;
		}
		return eResult;
	}
	if ( pTransferred == nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}
	*pTransferred = 0;
	// An append flag is present only while a native handle is open:
	// close() clears m_nFlags before closing the descriptor.
	if ( nBytes != 0 && pSource == nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}
	const uint8_t *pInput = static_cast<const uint8_t *>( pSource );
	while ( *pTransferred < nBytes ) {
		uint64_t nRemaining = nBytes - *pTransferred;
		size_t nStep = static_cast<size_t>( nRemaining < 1024 * 1024 ? nRemaining : 1024 * 1024 );
		const ssize_t nWritten = ::write( m_hNativeHandle, pInput + *pTransferred, nStep );
		if ( nWritten < 0 && errno == EINTR ) {
			continue;
		}
		if ( nWritten < 0 ) {
			return SIRPlatformFile::nativeError( errno );
		}
		if ( nWritten == 0 ) {
			return SIRFileResult::FileIoError;
		}
		*pTransferred += static_cast<uint64_t>( nWritten );
	}
	uint64_t nFileBytes = 0;
	if ( getSize( &nFileBytes ) == SIRFileResult::FileOk ) {
		m_nCursor = nFileBytes;
	}
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformFile::seek( int64_t nOffset, SIRFileSeekOrigin eOrigin, uint64_t *pPosition ) noexcept
{
	if ( !isOpen() ) {
		return SIRFileResult::FileClosed;
	}
	uint64_t nBase = 0;
	if ( eOrigin == SIRFileSeekOrigin::FileSeekCurrent ) {
		nBase = m_nCursor;
	} else if ( eOrigin == SIRFileSeekOrigin::FileSeekEnd ) {
		SIRFileResult eResult = getSize( &nBase );
		if ( eResult != SIRFileResult::FileOk ) {
			return eResult;
		}
	} else if ( eOrigin != SIRFileSeekOrigin::FileSeekBegin )
		return SIRFileResult::FileInvalidArgument;
	uint64_t nNext = 0;
	if ( !SIRArithmeticOps::applySignedOffset( nBase, nOffset, &nNext ) ) {
		return SIRFileResult::FileOutOfRange;
	}
	m_nCursor = nNext;
	if ( pPosition != nullptr ) {
		*pPosition = nNext;
	}
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformFile::tell( uint64_t *pPosition ) const noexcept
{
	if ( pPosition == nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}
	if ( !isOpen() ) {
		return SIRFileResult::FileClosed;
	}
	*pPosition = m_nCursor;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformFile::getSize( uint64_t *pBytes ) const noexcept
{
	if ( pBytes == nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}
	if ( !isOpen() ) {
		return SIRFileResult::FileClosed;
	}

	struct stat info{};

	if ( fstat( m_hNativeHandle, &info ) != 0 ) {
		return SIRPlatformFile::nativeError( errno );
	}
	if ( info.st_size < 0 ) {
		return SIRFileResult::FileOutOfRange;
	}
	*pBytes = static_cast<uint64_t>( info.st_size );
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformFile::flush( void ) const noexcept
{
	if ( !isOpen() ) {
		return SIRFileResult::FileClosed;
	}
	return fsync( m_hNativeHandle ) == 0 ? SIRFileResult::FileOk : SIRPlatformFile::nativeError( errno );
}

SIRFileResult SIRPlatformFile::truncate( uint64_t nBytes ) noexcept
{
	if ( !isOpen() ) {
		return SIRFileResult::FileClosed;
	}
	if ( !( m_nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) ) ) {
		return SIRFileResult::FileAccessDenied;
	}
	if ( nBytes > static_cast<uint64_t>( INT64_MAX ) ) {
		return SIRFileResult::FileOutOfRange;
	}
	return ftruncate( m_hNativeHandle, static_cast<off_t>( nBytes ) ) == 0 ? SIRFileResult::FileOk : SIRPlatformFile::nativeError( errno );
}

SIRFileResult SIRPlatformFileSystem::getFileInfo( const char *pszUtf8Path, SIRFileInfo *pInfo ) noexcept
{
	if ( pszUtf8Path == nullptr || pszUtf8Path[0] == '\0' || pInfo == nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}

	struct stat info{};

	if ( stat( pszUtf8Path, &info ) != 0 ) {
		return SIRPlatformFile::nativeError( errno );
	}
	SIRFileInfo result{};
	if ( info.st_size >= 0 ) {
		result.nSizeBytes = static_cast<uint64_t>( info.st_size );
	}
	if ( info.st_mtim.tv_sec >= 0 && static_cast<uint64_t>( info.st_mtim.tv_sec ) <= UINT64_MAX / 1000000000u ) {
		result.nModifiedUnixNanoseconds = static_cast<uint64_t>( info.st_mtim.tv_sec ) * 1000000000u + static_cast<uint64_t>( info.st_mtim.tv_nsec );
	}
	result.bRegularFile = S_ISREG( info.st_mode );
	result.bDirectory = S_ISDIR( info.st_mode );
	*pInfo = result;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformFileSystem::removeFile( const char *pszUtf8Path ) noexcept
{
	if ( pszUtf8Path == nullptr || pszUtf8Path[0] == '\0' ) {
		return SIRFileResult::FileInvalidArgument;
	}
	return unlink( pszUtf8Path ) == 0 ? SIRFileResult::FileOk : SIRPlatformFile::nativeError( errno );
}

SIRFileResult SIRPlatformFileSystem::renameFileReplace( const char *pszOldPath, const char *pszNewPath ) noexcept
{
	if ( pszOldPath == nullptr || pszNewPath == nullptr || pszOldPath[0] == '\0' || pszNewPath[0] == '\0' ) {
		return SIRFileResult::FileInvalidArgument;
	}
	return renameat( AT_FDCWD, pszOldPath, AT_FDCWD, pszNewPath ) == 0 ? SIRFileResult::FileOk : SIRPlatformFile::nativeError( errno );
}
