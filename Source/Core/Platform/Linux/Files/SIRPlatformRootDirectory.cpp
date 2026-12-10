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

#include <Core/Platform/Shared/Files/SIRPlatformRootDirectory.h>

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

SIRPlatformRootDirectory::SIRPlatformRootDirectory( void ) noexcept
	: m_hNativeDirectory( -1 )
{
}

SIRPlatformRootDirectory::SIRPlatformRootDirectory( SIRPlatformRootDirectory&& other ) noexcept
	: m_hNativeDirectory( other.m_hNativeDirectory )
{
	other.m_hNativeDirectory = -1;
}

SIRPlatformRootDirectory::~SIRPlatformRootDirectory( void ) noexcept
{
	static_cast<void>( close() );
}

bool SIRPlatformRootDirectory::isOpen( void ) const noexcept
{
	return m_hNativeDirectory != -1;
}

SIRFileResult SIRPlatformRootDirectory::openRoot( const char *pszRootPath ) noexcept
{
	if ( isOpen() || pszRootPath == nullptr || pszRootPath[0] == '\0' ) {
		return SIRFileResult::FileInvalidArgument;
	}
	const int nRoot = ::open( pszRootPath, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC );
	if ( nRoot < 0 ) {
		return SIRPlatformFile::nativeError( errno, true );
	}
	m_hNativeDirectory = nRoot;
	return SIRFileResult::FileOk;
}

static void sirRootInfoLinux( const struct stat& rStat, SIRFileInfo *pInfo ) noexcept
{
	pInfo->nSizeBytes = rStat.st_size >= 0 ? static_cast<uint64_t>( rStat.st_size ) : 0;
	pInfo->nModifiedUnixNanoseconds = rStat.st_mtim.tv_sec >= 0 ? static_cast<uint64_t>( rStat.st_mtim.tv_sec ) * 1000000000ull + rStat.st_mtim.tv_nsec : 0;
	pInfo->bRegularFile = S_ISREG( rStat.st_mode );
	pInfo->bDirectory = S_ISDIR( rStat.st_mode );
}

SIRFileResult SIRPlatformRootDirectory::openDirectory( SIRStringView path, bool bCreate, SIRPlatformRootDirectory *pDirectory ) const noexcept
{
	if ( !pDirectory || pDirectory->isOpen() || ( !path.isEmpty() && !validRelative( path ) ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	if ( !isOpen() ) {
		return SIRFileResult::FileClosed;
	}
	constexpr int FLAGS = O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC;
	int nParent = ::openat( m_hNativeDirectory, ".", FLAGS );
	if ( nParent < 0 ) {
		return SIRPlatformFile::nativeError( errno, true );
	}
	for ( uint32_t nStart = 0; nStart < path.getSize(); ) {
		uint32_t nEnd = nStart;
		while ( nEnd < path.getSize() && path.at( nEnd ) != '/' ) {
			++nEnd;
		}
		char szPart[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES];
		static_cast<void>( SIRPlatformFileSystem::copyNativePath( path.substr( nStart, nEnd - nStart ), szPart, sizeof( szPart ) ) );
		if ( bCreate && ::mkdirat( nParent, szPart, 0777 ) != 0 && errno != EEXIST ) {
			const int nError = errno;
			::close( nParent );
			return SIRPlatformFile::nativeError( nError, true );
		}
		const int nChild = ::openat( nParent, szPart, FLAGS );
		const int nError = errno;
		::close( nParent );
		if ( nChild < 0 ) {
			return SIRPlatformFile::nativeError( nError, true );
		}
		nParent = nChild;
		nStart = nEnd + 1;
	}
	pDirectory->m_hNativeDirectory = nParent;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformRootDirectory::openFile( SIRStringView path, uint32_t nFlags, SIRPlatformFile *pFile ) const noexcept
{
	if ( !pFile || pFile->isOpen() || !SIRPlatformFile::validFlags( nFlags ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	SIRPlatformRootDirectory parent;
	SIRStringView leaf;
	const SIRFileResult eParent = openParent( path, &parent, &leaf );
	if ( eParent != SIRFileResult::FileOk ) {
		return eParent;
	}
	char szLeaf[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES];
	static_cast<void>( SIRPlatformFileSystem::copyNativePath( leaf, szLeaf, sizeof( szLeaf ) ) );
	const bool bRead = ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) ) != 0;
	const bool bWrite = ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) ) != 0;
	int nNativeFlags = O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK | ( bWrite ? ( bRead ? O_RDWR : O_WRONLY ) : O_RDONLY );
	if ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) ) {
		nNativeFlags |= O_CREAT;
	}
	if ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenExclusive ) ) {
		nNativeFlags |= O_EXCL;
	}
	if ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenAppend ) ) {
		nNativeFlags |= O_APPEND;
	}
	const int nFile = ::openat( parent.m_hNativeDirectory, szLeaf, nNativeFlags, ( nNativeFlags & O_EXCL ) ? 0600 : 0666 );
	if ( nFile < 0 ) {
		return SIRPlatformFile::nativeError( errno, true );
	}
	struct stat metadata{};
	if ( ::fstat( nFile, &metadata ) != 0 || !S_ISREG( metadata.st_mode ) || metadata.st_size < 0 ) {
		::close( nFile );
		return SIRFileResult::FileAccessDenied;
	}
	if ( ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate ) ) && ::ftruncate( nFile, 0 ) != 0 ) {
		const int nError = errno;
		::close( nFile );
		return SIRPlatformFile::nativeError( nError, true );
	}
	pFile->m_hNativeHandle = nFile;
	pFile->m_nFlags = nFlags;
	pFile->m_nCursor = ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenAppend ) ) ? static_cast<uint64_t>( metadata.st_size ) : 0;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformRootDirectory::query( SIRStringView path, SIRFileInfo *pInfo ) const noexcept
{
	if ( !pInfo ) {
		return SIRFileResult::FileInvalidArgument;
	}
	if ( !isOpen() ) {
		return SIRFileResult::FileClosed;
	}
	struct stat metadata{};
	if ( path.isEmpty() ) {
		if ( ::fstat( m_hNativeDirectory, &metadata ) != 0 ) {
			return SIRPlatformFile::nativeError( errno, true );
		}
	} else {
		SIRPlatformRootDirectory parent;
		SIRStringView leaf;
		const SIRFileResult eParent = openParent( path, &parent, &leaf );
		if ( eParent != SIRFileResult::FileOk ) {
			return eParent;
		}
		char szLeaf[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES];
		static_cast<void>( SIRPlatformFileSystem::copyNativePath( leaf, szLeaf, sizeof( szLeaf ) ) );
		if ( ::fstatat( parent.m_hNativeDirectory, szLeaf, &metadata, AT_SYMLINK_NOFOLLOW ) != 0 ) {
			return SIRPlatformFile::nativeError( errno, true );
		}
	}
	if ( !S_ISREG( metadata.st_mode ) && !S_ISDIR( metadata.st_mode ) ) {
		return SIRFileResult::FileAccessDenied;
	}
	sirRootInfoLinux( metadata, pInfo );
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformRootDirectory::enumerate( SIRStringView path, sirRootVisitor_t pVisitor, void *pContext ) const noexcept
{
	if ( !pVisitor ) {
		return SIRFileResult::FileInvalidArgument;
	}
	SIRPlatformRootDirectory directory;
	const SIRFileResult eOpen = openDirectory( path, false, &directory );
	if ( eOpen != SIRFileResult::FileOk ) {
		return eOpen;
	}
	DIR *pDirectory = ::fdopendir( directory.m_hNativeDirectory );
	if ( !pDirectory ) {
		return SIRPlatformFile::nativeError( errno, true );
	}
	directory.m_hNativeDirectory = -1;
	SIRFileResult eResult = SIRFileResult::FileOk;
	for ( ;; ) {
		errno = 0;
		const struct dirent *pEntry = ::readdir( pDirectory );
		if ( !pEntry ) {
			if ( errno ) {
				eResult = SIRPlatformFile::nativeError( errno, true );
			}
			break;
		}
		const SIRStringView name = SIRStringView::fromCString( pEntry->d_name );
		if ( !validRelative( name ) ) {
			continue;
		}
		struct stat metadata{};
		if ( ::fstatat( ::dirfd( pDirectory ), pEntry->d_name, &metadata, AT_SYMLINK_NOFOLLOW ) != 0 ) {
			if ( errno == ENOENT ) {
				continue;
			}
			eResult = SIRPlatformFile::nativeError( errno, true );
			break;
		}
		if ( !S_ISREG( metadata.st_mode ) && !S_ISDIR( metadata.st_mode ) ) {
			continue;
		}
		SIRFileInfo info{};
		sirRootInfoLinux( metadata, &info );
		if ( !pVisitor( name, &info, pContext ) ) {
			break;
		}
	}
	::closedir( pDirectory );
	return eResult;
}

SIRFileResult SIRPlatformRootDirectory::createDirectory( SIRStringView path, bool bRecursive ) const noexcept
{
	if ( !validRelative( path ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	SIRPlatformRootDirectory parent;
	if ( bRecursive ) {
		return openDirectory( path, true, &parent );
	}
	SIRStringView leaf;
	const SIRFileResult eParent = openParent( path, &parent, &leaf );
	if ( eParent != SIRFileResult::FileOk ) {
		return eParent;
	}
	char szLeaf[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES];
	static_cast<void>( SIRPlatformFileSystem::copyNativePath( leaf, szLeaf, sizeof( szLeaf ) ) );
	return ::mkdirat( parent.m_hNativeDirectory, szLeaf, 0777 ) == 0 ? SIRFileResult::FileOk : SIRPlatformFile::nativeError( errno, true );
}

SIRFileResult SIRPlatformRootDirectory::remove( SIRStringView path ) const noexcept
{
	SIRPlatformRootDirectory parent;
	SIRStringView leaf;
	const SIRFileResult eParent = openParent( path, &parent, &leaf );
	if ( eParent != SIRFileResult::FileOk ) {
		return eParent;
	}
	char szLeaf[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES];
	static_cast<void>( SIRPlatformFileSystem::copyNativePath( leaf, szLeaf, sizeof( szLeaf ) ) );
	struct stat metadata{};
	if ( ::fstatat( parent.m_hNativeDirectory, szLeaf, &metadata, AT_SYMLINK_NOFOLLOW ) != 0 ) {
		return SIRPlatformFile::nativeError( errno, true );
	}
	if ( !S_ISREG( metadata.st_mode ) && !S_ISDIR( metadata.st_mode ) ) {
		return SIRFileResult::FileAccessDenied;
	}
	return ::unlinkat( parent.m_hNativeDirectory, szLeaf, S_ISDIR( metadata.st_mode ) ? AT_REMOVEDIR : 0 ) == 0 ? SIRFileResult::FileOk
																												: SIRPlatformFile::nativeError( errno, true );
}

SIRFileResult SIRPlatformRootDirectory::rename( SIRStringView source, SIRStringView destination ) const noexcept
{
	SIRPlatformRootDirectory sourceParent, destParent;
	SIRStringView sourceLeaf, destLeaf;
	SIRFileResult eResult = openParent( source, &sourceParent, &sourceLeaf );
	if ( eResult != SIRFileResult::FileOk ) {
		return eResult;
	}
	eResult = openParent( destination, &destParent, &destLeaf );
	if ( eResult != SIRFileResult::FileOk ) {
		return eResult;
	}
	char szSource[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES], szDest[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES];
	static_cast<void>( SIRPlatformFileSystem::copyNativePath( sourceLeaf, szSource, sizeof( szSource ) ) );
	static_cast<void>( SIRPlatformFileSystem::copyNativePath( destLeaf, szDest, sizeof( szDest ) ) );
	struct stat metadata{};
	if ( ::fstatat( sourceParent.m_hNativeDirectory, szSource, &metadata, AT_SYMLINK_NOFOLLOW ) != 0 ) {
		return SIRPlatformFile::nativeError( errno, true );
	}
	if ( !S_ISREG( metadata.st_mode ) && !S_ISDIR( metadata.st_mode ) ) {
		return SIRFileResult::FileAccessDenied;
	}
	if ( ::fstatat( destParent.m_hNativeDirectory, szDest, &metadata, AT_SYMLINK_NOFOLLOW ) == 0 ) {
		if ( !S_ISREG( metadata.st_mode ) && !S_ISDIR( metadata.st_mode ) ) {
			return SIRFileResult::FileAccessDenied;
		}
	} else if ( errno != ENOENT ) {
		return SIRPlatformFile::nativeError( errno, true );
	}
	return ::renameat( sourceParent.m_hNativeDirectory, szSource, destParent.m_hNativeDirectory, szDest ) == 0 ? SIRFileResult::FileOk
																											   : SIRPlatformFile::nativeError( errno, true );
}

bool SIRPlatformRootDirectory::prepareReplacement( SIRStringView leaf, SIRPlatformFile& staged ) const noexcept
{
	char szLeaf[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES];
	if ( !SIRPlatformFileSystem::copyNativePath( leaf, szLeaf, sizeof( szLeaf ) ) ) {
		return false;
	}
	struct stat metadata{};
	if ( ::fstatat( m_hNativeDirectory, szLeaf, &metadata, AT_SYMLINK_NOFOLLOW ) != 0 ) {
		return errno == ENOENT;
	}
	return S_ISREG( metadata.st_mode ) && ::fchmod( staged.m_hNativeHandle, metadata.st_mode & 0777 ) == 0;
}

bool SIRPlatformRootDirectory::syncDirectory() const noexcept
{
	return isOpen() && ::fsync( m_hNativeDirectory ) == 0;
}

SIRFileResult SIRPlatformRootDirectory::close( void ) noexcept
{
	if ( !isOpen() ) {
		return SIRFileResult::FileOk;
	}
	const int nRoot = m_hNativeDirectory;
	m_hNativeDirectory = -1;
	return ::close( nRoot ) == 0 ? SIRFileResult::FileOk : SIRPlatformFile::nativeError( errno, true );
}
