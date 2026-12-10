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

#include <Core/Platform/Shared/Files/SIRPlatformFileSystem.h>

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

static SIRFileSystemResult sirFileSystemError( int nError ) noexcept
{
	switch ( nError ) {
	case ENOENT:
	case ENOTDIR:
		return SIRFileSystemResult::FilesystemNotFound;
	case EEXIST:
		return SIRFileSystemResult::FilesystemAlreadyExists;
	case EACCES:
	case EPERM:
		return SIRFileSystemResult::FilesystemAccessDenied;
	case ENAMETOOLONG:
		return SIRFileSystemResult::FilesystemBufferTooSmall;
	default:
		return SIRFileSystemResult::FilesystemIoError;
	}
}

static void sirFileSystemStatInfo( const struct stat& rStat, SIRFileSystemInfo *pInfo ) noexcept
{
	pInfo->nSizeBytes = rStat.st_size > 0 ? static_cast<uint64_t>( rStat.st_size ) : 0;
	const uint64_t nSeconds = rStat.st_mtim.tv_sec >= 0 ? static_cast<uint64_t>( rStat.st_mtim.tv_sec ) : 0;
	pInfo->nModifiedNanoseconds = nSeconds <= ( UINT64_MAX - 999999999ULL ) / 1000000000ULL
									  ? nSeconds * 1000000000ULL + ( rStat.st_mtim.tv_sec >= 0 ? static_cast<uint64_t>( rStat.st_mtim.tv_nsec ) : 0 )
									  : UINT64_MAX;
	pInfo->eType = S_ISREG( rStat.st_mode )	  ? SIRFileSystemEntryType::FilesystemRegularFile
				   : S_ISDIR( rStat.st_mode ) ? SIRFileSystemEntryType::FilesystemDirectory
				   : S_ISLNK( rStat.st_mode ) ? SIRFileSystemEntryType::FilesystemSymlink
											  : SIRFileSystemEntryType::FilesystemOther;
}

SIRFileSystemResult SIRPlatformFileSystem::query( const char *pszPath, SIRFileSystemInfo *pInfo ) noexcept
{
	if ( pszPath == nullptr || pszPath[0] == '\0' || pInfo == nullptr ) {
		return SIRFileSystemResult::FilesystemInvalidArgument;
	}
	struct stat metadata;
	if ( lstat( pszPath, &metadata ) != 0 ) {
		return sirFileSystemError( errno );
	}
	sirFileSystemStatInfo( metadata, pInfo );
	return SIRFileSystemResult::FilesystemOk;
}

SIRFileSystemResult SIRPlatformFileSystem::createDirectory( const char *pszPath, bool bRecursive ) noexcept
{
	if ( pszPath == nullptr || pszPath[0] == '\0' ) {
		return SIRFileSystemResult::FilesystemInvalidArgument;
	}
	if ( !bRecursive ) {
		if ( mkdir( pszPath, 0755 ) == 0 ) {
			return SIRFileSystemResult::FilesystemOk;
		}
		return sirFileSystemError( errno );
	}
	const size_t nLength = strlen( pszPath );
	if ( nLength >= PATH_MAX ) {
		return SIRFileSystemResult::FilesystemBufferTooSmall;
	}
	char szPath[PATH_MAX];
	memcpy( szPath, pszPath, nLength + 1 );
	for ( size_t i = 1; i <= nLength; ++i ) {
		if ( szPath[i] != '/' && szPath[i] != '\0' ) {
			continue;
		}
		const char cSaved = szPath[i];
		szPath[i] = '\0';
		if ( szPath[0] != '\0' && mkdir( szPath, 0755 ) != 0 ) {
			if ( errno != EEXIST ) {
				return sirFileSystemError( errno );
			}
			struct stat metadata;
			if ( stat( szPath, &metadata ) != 0 || !S_ISDIR( metadata.st_mode ) ) {
				return SIRFileSystemResult::FilesystemAlreadyExists;
			}
		}
		szPath[i] = cSaved;
	}
	return SIRFileSystemResult::FilesystemOk;
}

SIRFileSystemResult SIRPlatformFileSystem::removeDirectory( const char *pszPath ) noexcept
{
	if ( pszPath == nullptr || pszPath[0] == '\0' ) {
		return SIRFileSystemResult::FilesystemInvalidArgument;
	}
	return rmdir( pszPath ) == 0 ? SIRFileSystemResult::FilesystemOk : sirFileSystemError( errno );
}

SIRFileSystemResult SIRPlatformFileSystem::renameReplace( const char *pszOldPath, const char *pszNewPath ) noexcept
{
	if ( pszOldPath == nullptr || pszOldPath[0] == '\0' || pszNewPath == nullptr || pszNewPath[0] == '\0' ) {
		return SIRFileSystemResult::FilesystemInvalidArgument;
	}
	// Atomic within one filesystem; caller is responsible for file/directory fsync durability.
	return renameat( AT_FDCWD, pszOldPath, AT_FDCWD, pszNewPath ) == 0 ? SIRFileSystemResult::FilesystemOk : sirFileSystemError( errno );
}

SIRFileSystemResult SIRPlatformFileSystem::enumerate( const char *pszDirectory, sirFileSystemVisitor_t pVisitor, void *pContext ) noexcept
{
	if ( pszDirectory == nullptr || pszDirectory[0] == '\0' || pVisitor == nullptr ) {
		return SIRFileSystemResult::FilesystemInvalidArgument;
	}

	DIR *pDirectory = opendir( pszDirectory );
	if ( pDirectory == nullptr ) {
		return sirFileSystemError( errno );
	}

	SIRFileSystemResult eResult = SIRFileSystemResult::FilesystemOk;
	for ( ;; ) {
		errno = 0;

		const struct dirent *pEntry = readdir( pDirectory );
		if ( pEntry == nullptr ) {
			if ( errno != 0 ) {
				eResult = sirFileSystemError( errno );
			}
			break;
		}
		if ( strcmp( pEntry->d_name, "." ) == 0 || strcmp( pEntry->d_name, ".." ) == 0 ) {
			continue;
		}

		struct stat metadata;
		if ( fstatat( dirfd( pDirectory ), pEntry->d_name, &metadata, AT_SYMLINK_NOFOLLOW ) != 0 ) {
			eResult = sirFileSystemError( errno );
			break;
		}

		SIRFileSystemInfo info{};
		sirFileSystemStatInfo( metadata, &info );
		if ( !pVisitor( pEntry->d_name, &info, pContext ) ) {
			eResult = SIRFileSystemResult::FilesystemStopped;
			break;
		}
	}
	if ( closedir( pDirectory ) != 0 && eResult == SIRFileSystemResult::FilesystemOk ) {
		eResult = SIRFileSystemResult::FilesystemIoError;
	}
	return eResult;
}

// Core-owned atomic scene replacement and bounded regular-file reads.
SIRFileSystemResult SIRPlatformFileSystem::readFilePlatform( const char *pszPath, char *pszOutput, size_t nCapacity, size_t *pOutBytes ) noexcept
{
	const int nFile = open( pszPath, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK );
	if ( nFile < 0 ) {
		return errno == ELOOP ? SIRFileSystemResult::FilesystemInvalidPath : SIRFileSystemResult::FilesystemIoError;
	}

	struct stat metadata{};
	if ( fstat( nFile, &metadata ) != 0 ) {
		close( nFile );
		return SIRFileSystemResult::FilesystemIoError;
	}

	if ( !S_ISREG( metadata.st_mode ) || metadata.st_size < 0 ) {
		close( nFile );
		return SIRFileSystemResult::FilesystemInvalidPath;
	}

	const uint64_t nFileBytes = static_cast<uint64_t>( metadata.st_size );
	if ( nFileBytes > SIZE_MAX ) {
		close( nFile );
		return SIRFileSystemResult::FilesystemOutOfCapacity;
	}

	*pOutBytes = static_cast<size_t>( nFileBytes );
	if ( pszOutput == nullptr ) {
		return close( nFile ) == 0 ? SIRFileSystemResult::FilesystemOk : SIRFileSystemResult::FilesystemIoError;
	}
	if ( nCapacity < nFileBytes ) {
		close( nFile );
		return SIRFileSystemResult::FilesystemOutOfCapacity;
	}

	size_t nRead = 0;
	while ( nRead < nFileBytes ) {
		const ssize_t nActual = read( nFile, pszOutput + nRead, static_cast<size_t>( nFileBytes - nRead ) );
		if ( nActual < 0 && errno == EINTR ) {
			continue;
		}
		if ( nActual <= 0 ) {
			close( nFile );
			return SIRFileSystemResult::FilesystemIoError;
		}
		nRead += static_cast<size_t>( nActual );
	}

	char szExtra[1]{};
	return read( nFile, szExtra, sizeof( szExtra ) ) == 0 && close( nFile ) == 0 ? SIRFileSystemResult::FilesystemOk : SIRFileSystemResult::FilesystemIoError;
}

SIRPlatformAtomicResult SIRPlatformFileSystem::probeAtomicNative( SIRStringView path ) noexcept
{
	struct stat info{};
	if ( lstat( path.getData(), &info ) != 0 ) {
		return errno == ENOENT ? SIRPlatformAtomicResult::AtomicSaveOk : SIRPlatformAtomicResult::AtomicSaveIoError;
	}
	if ( S_ISDIR( info.st_mode ) ) {
		return SIRPlatformAtomicResult::AtomicSaveReplaceFailed;
	}
	return S_ISREG( info.st_mode ) ? SIRPlatformAtomicResult::AtomicSaveOk : SIRPlatformAtomicResult::AtomicSaveInvalidPath;
}

SIRPlatformAtomicResult SIRPlatformFileSystem::openAtomicNative( SIRStringView path, bool bStage, SIRPlatformFile *pFile ) noexcept
{
	const int nFlags = bStage ? O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC : O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK;
	const int nFile = ::open( path.getData(), nFlags, 0600 );
	if ( nFile < 0 ) {
		if ( bStage && errno == EEXIST ) {
			return SIRPlatformAtomicResult::AtomicSaveTempExists;
		}
		if ( !bStage && errno == ENOENT ) {
			return SIRPlatformAtomicResult::AtomicSaveConflict;
		}
		return SIRPlatformAtomicResult::AtomicSaveIoError;
	}
	struct stat info{};
	if ( fstat( nFile, &info ) != 0 ) {
		::close( nFile );
		if ( bStage ) {
			::unlink( path.getData() );
		}
		return SIRPlatformAtomicResult::AtomicSaveIoError;
	}
	if ( !S_ISREG( info.st_mode ) ) {
		::close( nFile );
		return SIRPlatformAtomicResult::AtomicSaveInvalidPath;
	}
	pFile->m_hNativeHandle = nFile;
	pFile->m_nFlags = static_cast<uint32_t>( bStage ? SIRFileOpenFlag::FileOpenWrite : SIRFileOpenFlag::FileOpenRead );
	return SIRPlatformAtomicResult::AtomicSaveOk;
}

bool SIRPlatformFileSystem::prepareAtomicNative( SIRStringView path, SIRPlatformFile& staged ) noexcept
{
	struct stat info{};
	if ( lstat( path.getData(), &info ) != 0 ) {
		return errno == ENOENT;
	}
	return S_ISREG( info.st_mode ) && fchmod( staged.m_hNativeHandle, info.st_mode & 0777 ) == 0;
}

bool SIRPlatformFileSystem::syncAtomicNative( SIRStringView path ) noexcept
{
	char szDirectory[SIR_FILESYSTEM_MAX_PATH_BYTES];
	const char *pszSlash = lastSeparator( path.getData() );
	const SIRStringView directory = !pszSlash					 ? SIRStringView( "." )
									: pszSlash == path.getData() ? SIRStringView( "/" )
																 : path.substr( 0, static_cast<uint32_t>( pszSlash - path.getData() ) );
	if ( !copyNativePath( directory, szDirectory, sizeof( szDirectory ) ) ) {
		return false;
	}
	const int nDirectoryFd = ::open( szDirectory, O_RDONLY | O_DIRECTORY | O_CLOEXEC );
	if ( nDirectoryFd < 0 ) {
		return false;
	}
	const bool bSynced = fsync( nDirectoryFd ) == 0;
	return ::close( nDirectoryFd ) == 0 && bSynced;
}
