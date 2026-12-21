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
	pInfo->bSymlink = S_ISLNK( rStat.st_mode );
}

static uint32_t sirRootParentBytesLinux( SIRStringView path ) noexcept
{
	uint32_t nIndex = path.getSize();
	while ( nIndex && path.at( nIndex - 1 ) != '/' ) {
		--nIndex;
	}
	return nIndex;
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

SIRFileResult SIRPlatformRootDirectory::openFile( SIRStringView path, SIRFileOpenFlag eFlags, SIRPlatformFile *pFile ) const noexcept
{
	const uint32_t nFlags = static_cast<uint32_t>( eFlags );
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

static bool sirRootPrivateProjectPathLinux( SIRStringView path ) noexcept
{
	if ( path.getSize() < 4 || path.at( 0 ) != '.' || ( path.at( 1 ) != 's' && path.at( 1 ) != 'S' ) ||
		 ( path.at( 2 ) != 'i' && path.at( 2 ) != 'I' ) || ( path.at( 3 ) != 'r' && path.at( 3 ) != 'R' ) ) {
		return false;
	}
	return path.getSize() == 4 || path.at( 4 ) == '/';
}

static bool sirRootPrivateOwnerLockLinux( SIRStringView path ) noexcept
{
	constexpr char NAME[] = ".owner.lock";
	if ( path.getSize() != sizeof( NAME ) - 1 ) {
		return false;
	}
	for ( uint32_t i = 0; i < path.getSize(); ++i ) {
		char c = path.at( i );
		if ( c >= 'A' && c <= 'Z' ) {
			c = static_cast<char>( c - 'A' + 'a' );
		}
		if ( c != NAME[i] ) {
			return false;
		}
	}
	return true;
}

SIRFileResult SIRPlatformRootDirectory::resolveRead(
	SIRStringView logicalPath,
	bool bHideProjectPrivate,
	char *pszResolvedPath,
	uint32_t nResolvedCapacity,
	uint32_t *pnResolvedBytes,
	uint64_t *pnDevice,
	uint64_t *pnFileId,
	bool *pbDirectory,
	bool *pbEncounteredLink,
	bool bHideOwnerLock
) const noexcept
{
	if ( !isOpen() ) {
		return SIRFileResult::FileClosed;
	}
	if ( !validRelative( logicalPath ) || !pszResolvedPath || !nResolvedCapacity || !pnResolvedBytes || !pnDevice || !pnFileId || !pbDirectory ||
			 !pbEncounteredLink ) {
		return SIRFileResult::FileInvalidArgument;
	}
	char szCurrent[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES]{};
	uint32_t nCurrentBytes = 0;
	char szPending[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES * 33]{};
	uint32_t nPendingBytes = logicalPath.getSize();
	memcpy( szPending, logicalPath.getData(), nPendingBytes );
	struct sirRootSeenLink
	{
		dev_t nDevice;
		ino_t nInode;
	};
	sirRootSeenLink seen[32]{};
	uint32_t nSeen = 0;
	uint32_t nExpansions = 0;
	uint32_t nSteps = 0;
	bool bEncounteredLink = false;
	bool bRequireDirectory = false;
	for ( ;; ) {
		if ( ++nSteps > SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES * 33 ) {
			return SIRFileResult::FileAccessDenied;
		}
		while ( nPendingBytes && szPending[0] == '/' ) {
			memmove( szPending, szPending + 1, --nPendingBytes );
		}
		if ( !nPendingBytes ) {
			SIRPlatformRootDirectory directory;
			const SIRFileResult eOpen = openDirectory( SIRStringView( szCurrent, nCurrentBytes ), false, &directory );
			if ( eOpen != SIRFileResult::FileOk ) {
				return eOpen;
			}
			struct stat finalInfo{};
			if ( ::fstat( directory.m_hNativeDirectory, &finalInfo ) != 0 ) {
				return SIRPlatformFile::nativeError( errno, true );
			}
			if ( nCurrentBytes >= nResolvedCapacity ) {
				return SIRFileResult::FileInvalidArgument;
			}
			memcpy( pszResolvedPath, szCurrent, nCurrentBytes );
			pszResolvedPath[nCurrentBytes] = '\0';
			*pnResolvedBytes = nCurrentBytes;
			*pnDevice = static_cast<uint64_t>( finalInfo.st_dev );
			*pnFileId = static_cast<uint64_t>( finalInfo.st_ino );
			*pbDirectory = true;
			*pbEncounteredLink = bEncounteredLink;
			return SIRFileResult::FileOk;
		}

		uint32_t nEnd = 0;
		while ( nEnd < nPendingBytes && szPending[nEnd] != '/' ) {
			++nEnd;
		}
		uint32_t nRestStart = nEnd;
		while ( nRestStart < nPendingBytes && szPending[nRestStart] == '/' ) {
			++nRestStart;
		}
		const uint32_t nRestBytes = nPendingBytes - nRestStart;
		const SIRStringView segment( szPending, nEnd );
		if ( segment.equals( "." ) ) {
			memmove( szPending, szPending + nRestStart, nRestBytes );
			nPendingBytes = nRestBytes;
			continue;
		}
		if ( segment.equals( ".." ) ) {
			if ( !nCurrentBytes ) {
				return SIRFileResult::FileAccessDenied;
			}
			while ( nCurrentBytes && szCurrent[nCurrentBytes - 1] != '/' ) {
				--nCurrentBytes;
			}
			if ( nCurrentBytes ) {
				--nCurrentBytes;
			}
			szCurrent[nCurrentBytes] = '\0';
			memmove( szPending, szPending + nRestStart, nRestBytes );
			nPendingBytes = nRestBytes;
			continue;
		}

		char szCandidate[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES]{};
		const uint32_t nSeparatorBytes = nCurrentBytes ? 1u : 0u;
		if ( nCurrentBytes > sizeof( szCandidate ) - 1 || nSeparatorBytes > sizeof( szCandidate ) - 1 - nCurrentBytes ) {
			return SIRFileResult::FileInvalidArgument;
		}
		const uint32_t nCandidatePrefixBytes = nCurrentBytes + nSeparatorBytes;
		if ( nEnd > sizeof( szCandidate ) - 1 - nCandidatePrefixBytes ) {
			return SIRFileResult::FileInvalidArgument;
		}
		uint32_t nCandidateBytes = nCurrentBytes;
		if ( nCurrentBytes ) {
			memcpy( szCandidate, szCurrent, nCurrentBytes );
			szCandidate[nCandidateBytes++] = '/';
		}
		memcpy( szCandidate + nCandidateBytes, szPending, nEnd );
		nCandidateBytes += nEnd;
		szCandidate[nCandidateBytes] = '\0';
		const SIRStringView candidate( szCandidate, nCandidateBytes );
		if ( !validRelative( candidate ) || ( bHideProjectPrivate && sirRootPrivateProjectPathLinux( candidate ) ) ||
			 ( bHideOwnerLock && sirRootPrivateOwnerLockLinux( candidate ) ) ) {
			return SIRFileResult::FileAccessDenied;
		}
		SIRPlatformRootDirectory parent;
		SIRStringView leaf;
		const SIRFileResult eParent = openParent( candidate, &parent, &leaf );
		if ( eParent != SIRFileResult::FileOk ) {
			return eParent;
		}
		char szLeaf[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES];
		static_cast<void>( SIRPlatformFileSystem::copyNativePath( leaf, szLeaf, sizeof( szLeaf ) ) );
		struct stat entry{};
		if ( ::fstatat( parent.m_hNativeDirectory, szLeaf, &entry, AT_SYMLINK_NOFOLLOW ) != 0 ) {
			return SIRPlatformFile::nativeError( errno, true );
		}
		if ( nEnd < nPendingBytes && nRestBytes == 0 ) {
			bRequireDirectory = true;
		}
		if ( S_ISLNK( entry.st_mode ) ) {
			if ( nExpansions >= 32 ) {
				return SIRFileResult::FileAccessDenied;
			}
			for ( uint32_t i = 0; i < nSeen; ++i ) {
				if ( seen[i].nDevice == entry.st_dev && seen[i].nInode == entry.st_ino ) {
					return SIRFileResult::FileAccessDenied;
				}
			}
			seen[nSeen++] = { entry.st_dev, entry.st_ino };
			char szTarget[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES]{};
			const ssize_t nTarget = ::readlinkat( parent.m_hNativeDirectory, szLeaf, szTarget, sizeof( szTarget ) );
			if ( nTarget <= 0 || static_cast<uint64_t>( nTarget ) >= sizeof( szTarget ) ) {
				return nTarget < 0 ? SIRPlatformFile::nativeError( errno, true ) : SIRFileResult::FileInvalidArgument;
			}
			struct stat after{};
			if ( ::fstatat( parent.m_hNativeDirectory, szLeaf, &after, AT_SYMLINK_NOFOLLOW ) != 0 || after.st_dev != entry.st_dev ||
				 after.st_ino != entry.st_ino || !S_ISLNK( after.st_mode ) ) {
				return SIRFileResult::FileAccessDenied;
			}
			if ( szTarget[0] == '/' ) {
				return SIRFileResult::FileUnsupported;
			}
			const uint32_t nNewPending = static_cast<uint32_t>( nTarget ) + ( nRestBytes ? 1u + nRestBytes : 0u );
			if ( nNewPending >= sizeof( szPending ) ) {
				return SIRFileResult::FileInvalidArgument;
			}
			char szNewPending[sizeof( szPending )]{};
			memcpy( szNewPending, szTarget, static_cast<uint32_t>( nTarget ) );
			uint32_t nWritten = static_cast<uint32_t>( nTarget );
			if ( nRestBytes ) {
				szNewPending[nWritten++] = '/';
				memcpy( szNewPending + nWritten, szPending + nRestStart, nRestBytes );
			}
			memcpy( szPending, szNewPending, nNewPending );
			nPendingBytes = nNewPending;
			++nExpansions;
			bEncounteredLink = true;
			continue;
		}

		if ( nRestBytes ) {
			if ( !S_ISDIR( entry.st_mode ) ) {
				return SIRFileResult::FileAccessDenied;
			}
			if ( nCandidateBytes >= sizeof( szCurrent ) ) {
				return SIRFileResult::FileInvalidArgument;
			}
			memcpy( szCurrent, szCandidate, nCandidateBytes + 1 );
			nCurrentBytes = nCandidateBytes;
			memmove( szPending, szPending + nRestStart, nRestBytes );
			nPendingBytes = nRestBytes;
			continue;
		}
		if ( ( !S_ISREG( entry.st_mode ) && !S_ISDIR( entry.st_mode ) ) || ( bRequireDirectory && !S_ISDIR( entry.st_mode ) ) ) {
			return SIRFileResult::FileAccessDenied;
		}
		if ( nCandidateBytes >= nResolvedCapacity ) {
			return SIRFileResult::FileInvalidArgument;
		}
		memcpy( pszResolvedPath, szCandidate, nCandidateBytes + 1 );
		*pnResolvedBytes = nCandidateBytes;
		*pnDevice = static_cast<uint64_t>( entry.st_dev );
		*pnFileId = static_cast<uint64_t>( entry.st_ino );
		*pbDirectory = S_ISDIR( entry.st_mode );
		*pbEncounteredLink = bEncounteredLink;
		return SIRFileResult::FileOk;
	}
}

SIRFileResult SIRPlatformRootDirectory::openReadResolved(
	SIRStringView logicalPath,
	SIRStringView expectedTargetPath,
	bool bHideProjectPrivate,
	uint64_t nDevice,
	uint64_t nFileId,
	SIRPlatformFile *pFile,
	bool bHideOwnerLock
) const noexcept
{
	static_cast<void>( logicalPath );
	static_cast<void>( expectedTargetPath );
	static_cast<void>( bHideProjectPrivate );
	static_cast<void>( bHideOwnerLock );
	static_cast<void>( nDevice );
	static_cast<void>( nFileId );
	return pFile && !pFile->isOpen() ? SIRFileResult::FileUnsupported : SIRFileResult::FileInvalidArgument;
}

SIRFileResult SIRPlatformRootDirectory::enumerateResolved(
	SIRStringView logicalPath,
	SIRStringView expectedTargetPath,
	bool bHideProjectPrivate,
	uint64_t nDevice,
	uint64_t nFileId,
	sirRootVisitor_t pVisitor,
	void *pContext,
	bool bHideOwnerLock
) const noexcept
{
	static_cast<void>( logicalPath );
	static_cast<void>( expectedTargetPath );
	static_cast<void>( bHideProjectPrivate );
	static_cast<void>( bHideOwnerLock );
	static_cast<void>( nDevice );
	static_cast<void>( nFileId );
	static_cast<void>( pContext );
	return pVisitor ? SIRFileResult::FileUnsupported : SIRFileResult::FileInvalidArgument;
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
		if ( !S_ISREG( metadata.st_mode ) && !S_ISDIR( metadata.st_mode ) && !S_ISLNK( metadata.st_mode ) ) {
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

SIRFileResult SIRPlatformRootDirectory::removeLink( SIRStringView path ) const noexcept
{
	if ( !validRelative( path ) ) {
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
	struct stat metadata{};
	if ( ::fstatat( parent.m_hNativeDirectory, szLeaf, &metadata, AT_SYMLINK_NOFOLLOW ) != 0 ) {
		return SIRPlatformFile::nativeError( errno, true );
	}
	if ( !S_ISLNK( metadata.st_mode ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	return ::unlinkat( parent.m_hNativeDirectory, szLeaf, 0 ) == 0 ? SIRFileResult::FileOk : SIRPlatformFile::nativeError( errno, true );
}

static bool sirRootNextSegment( SIRStringView path, uint32_t *pOffset, SIRStringView *pSegment ) noexcept
{
	if ( *pOffset >= path.getSize() ) {
		return false;
	}
	uint32_t nEnd = *pOffset;
	while ( nEnd < path.getSize() && path.at( nEnd ) != '/' ) {
		++nEnd;
	}
	*pSegment = path.substr( *pOffset, nEnd - *pOffset );
	*pOffset = nEnd < path.getSize() ? nEnd + 1 : nEnd;
	return true;
}

SIRFileResult SIRPlatformRootDirectory::createLink( SIRStringView linkPath, SIRStringView targetPath ) const noexcept
{
	if ( !validRelative( linkPath ) || !validRelative( targetPath ) || !isOpen() ) {
		return !isOpen() ? SIRFileResult::FileClosed : SIRFileResult::FileInvalidArgument;
	}
	SIRFileInfo targetInfo{};
	const SIRFileResult eTarget = query( targetPath, &targetInfo );
	if ( eTarget != SIRFileResult::FileOk ) {
		return eTarget;
	}
	if ( targetInfo.bSymlink || ( !targetInfo.bRegularFile && !targetInfo.bDirectory ) ) {
		return SIRFileResult::FileAccessDenied;
	}

	const uint32_t nParentBytes = sirRootParentBytesLinux( linkPath );
	const SIRStringView parent = linkPath.substr( 0, nParentBytes ? nParentBytes - 1 : 0 );
	uint32_t nParentOffset = 0;
	uint32_t nTargetOffset = 0;
	uint32_t nCommonParentOffset = 0;
	uint32_t nCommonTargetOffset = 0;
	while ( nParentOffset < parent.getSize() && nTargetOffset < targetPath.getSize() ) {
		SIRStringView parentSegment, targetSegment;
		static_cast<void>( sirRootNextSegment( parent, &nParentOffset, &parentSegment ) );
		static_cast<void>( sirRootNextSegment( targetPath, &nTargetOffset, &targetSegment ) );
		if ( !parentSegment.equals( targetSegment ) ) {
			break;
		}
		nCommonParentOffset = nParentOffset;
		nCommonTargetOffset = nTargetOffset;
	}
	char szPayload[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES * 2] = {};
	uint32_t nPayloadBytes = 0;
	nParentOffset = nCommonParentOffset;
	while ( nParentOffset < parent.getSize() ) {
		SIRStringView unused;
		static_cast<void>( sirRootNextSegment( parent, &nParentOffset, &unused ) );
		if ( nPayloadBytes + 3 >= sizeof( szPayload ) ) {
			return SIRFileResult::FileInvalidArgument;
		}
		szPayload[nPayloadBytes++] = '.';
		szPayload[nPayloadBytes++] = '.';
		szPayload[nPayloadBytes++] = '/';
	}
	if ( nCommonTargetOffset < targetPath.getSize() ) {
		const uint32_t nRemaining = targetPath.getSize() - nCommonTargetOffset;
		if ( nPayloadBytes + nRemaining >= sizeof( szPayload ) ) {
			return SIRFileResult::FileInvalidArgument;
		}
		memcpy( szPayload + nPayloadBytes, targetPath.getData() + nCommonTargetOffset, nRemaining );
		nPayloadBytes += nRemaining;
	} else if ( nPayloadBytes ) {
		--nPayloadBytes;
		szPayload[nPayloadBytes] = '\0';
	} else {
		szPayload[nPayloadBytes++] = '.';
	}
	if ( nPayloadBytes + 1 > SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES ) {
		return SIRFileResult::FileInvalidArgument;
	}
	SIRPlatformRootDirectory parentDirectory;
	SIRStringView leaf;
	const SIRFileResult eParent = openParent( linkPath, &parentDirectory, &leaf );
	if ( eParent != SIRFileResult::FileOk ) {
		return eParent;
	}
	char szLeaf[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES];
	static_cast<void>( SIRPlatformFileSystem::copyNativePath( leaf, szLeaf, sizeof( szLeaf ) ) );
	if ( ::symlinkat( szPayload, parentDirectory.m_hNativeDirectory, szLeaf ) == 0 ) {
		return SIRFileResult::FileOk;
	}
	return SIRPlatformFile::nativeError( errno, true );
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
