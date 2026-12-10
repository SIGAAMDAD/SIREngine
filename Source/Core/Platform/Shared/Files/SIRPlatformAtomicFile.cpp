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
#include <Core/Strings/SIRStringOps.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Platform/Shared/Files/SIRPlatformRootDirectory.h>
#include <Core/Platform/Shared/Files/SIRPlatformStorageQuery.h>

#include <string.h>

const char *SIRPlatformFileSystem::lastSeparator( const char *pszPath ) noexcept
{
	const char *pszLast = nullptr;
	for ( const char *pszCurrent = pszPath; *pszCurrent != '\0'; ++pszCurrent ) {
#if SIR_PLATFORM_WIN32
		if ( *pszCurrent == '/' || *pszCurrent == '\\' ) {
#else
		if ( *pszCurrent == '/' ) {
#endif
			pszLast = pszCurrent;
		}
	}
	return pszLast;
}

static size_t sirFileSystemBoundedLength( const char *pszText ) noexcept
{
	size_t nBytes = 0;
	while ( nBytes < SIR_FILESYSTEM_MAX_PATH_BYTES && pszText[nBytes] != '\0' ) {
		++nBytes;
	}
	return nBytes;
}

bool SIRPlatformFileSystem::validPaths( const char *pszDestination, const char *pszTemporary ) noexcept
{
	if ( pszDestination == nullptr || pszTemporary == nullptr ) {
		return false;
	}
	const size_t nDestination = sirFileSystemBoundedLength( pszDestination );
	const size_t nTemporary = sirFileSystemBoundedLength( pszTemporary );
	if ( nDestination == 0 || nTemporary == 0 || nDestination == SIR_FILESYSTEM_MAX_PATH_BYTES || nTemporary == SIR_FILESYSTEM_MAX_PATH_BYTES ||
		 strcmp( pszDestination, pszTemporary ) == 0 ) {
		return false;
	}
	const char *pszDestinationEnd = lastSeparator( pszDestination );
	const char *pszTemporaryEnd = lastSeparator( pszTemporary );
	if ( ( pszDestinationEnd == nullptr ) != ( pszTemporaryEnd == nullptr ) ) {
		return false;
	}
	if ( pszDestinationEnd == nullptr ) {
		return true;
	}
	const size_t nDestinationParent = static_cast<size_t>( pszDestinationEnd - pszDestination );
	const size_t nTemporaryParent = static_cast<size_t>( pszTemporaryEnd - pszTemporary );
	return nDestinationParent == nTemporaryParent && SIRMemoryOps::equalBytes( pszDestination, pszTemporary, nDestinationParent ) &&
		   pszDestinationEnd[1] != '\0' && pszTemporaryEnd[1] != '\0';
}

SIRFileSystemResult SIRPlatformFileSystem::readFile( const char *pszPath, char *pszOutput, size_t nCapacity, size_t *pOutBytes ) noexcept
{
	if ( pOutBytes == nullptr ) {
		return SIRFileSystemResult::FilesystemInvalidArgument;
	}
	*pOutBytes = 0;
	if ( ( pszOutput == nullptr ) != ( nCapacity == 0 ) ) {
		return SIRFileSystemResult::FilesystemInvalidArgument;
	}
	if ( pszPath == nullptr ) {
		return SIRFileSystemResult::FilesystemInvalidPath;
	}
	const size_t nPathBytes = sirFileSystemBoundedLength( pszPath );
	if ( nPathBytes == 0 || nPathBytes == SIR_FILESYSTEM_MAX_PATH_BYTES ) {
		return SIRFileSystemResult::FilesystemInvalidPath;
	}
	return readFilePlatform( pszPath, pszOutput, nCapacity, pOutBytes );
}

SIRPlatformAtomicResult SIRPlatformFileSystem::writeAtomically( const SIRFileSystemAtomicWriteRequest& request ) noexcept
{
	if ( request.pBytes == nullptr || request.nBytes == 0 || ( request.pExpectedBytes == nullptr && request.nExpectedBytes != 0 ) ) {
		return SIRPlatformAtomicResult::AtomicSaveInvalidArgument;
	}
	if ( !validPaths( request.pszDestination, request.pszTemporary ) ) {
		return SIRPlatformAtomicResult::AtomicSaveInvalidPath;
	}
	return writeAtomicTransaction(
		{ nullptr, SIRStringView::fromCString( request.pszDestination ), SIRStringView::fromCString( request.pszTemporary ) },
		SIRSpan<const uint8_t>( reinterpret_cast<const uint8_t *>( request.pBytes ), request.nBytes ),
		SIRSpan<const uint8_t>( reinterpret_cast<const uint8_t *>( request.pExpectedBytes ), request.nExpectedBytes )
	);
}

SIRPlatformAtomicResult SIRPlatformFileSystem::writeAtomically(
	SIRStringView destination,
	SIRStringView temporary,
	SIRSpan<const uint8_t> bytes,
	SIRSpan<const uint8_t> expected
) noexcept
{
	char szDestination[SIR_FILESYSTEM_MAX_PATH_BYTES];
	char szTemporary[SIR_FILESYSTEM_MAX_PATH_BYTES];
	if ( !copyNativePath( destination, szDestination, sizeof( szDestination ) ) || !copyNativePath( temporary, szTemporary, sizeof( szTemporary ) ) ) {
		return SIRPlatformAtomicResult::AtomicSaveInvalidPath;
	}
	return writeAtomically(
		{ szDestination,
			szTemporary,
			reinterpret_cast<const char *>( bytes.data() ),
			bytes.size(),
			reinterpret_cast<const char *>( expected.data() ),
			expected.size() }
	);
}

bool SIRPlatformFileSystem::copyNativePath( SIRStringView path, char *pStorage, uint32_t nCapacity ) noexcept
{
	return !path.isEmpty() && path.getSize() < nCapacity && !path.contains( '\0' ) && SIRStringOps::copyTerminated( path, pStorage, nCapacity ) == true;
}

bool SIRPlatformFile::validFlags( uint32_t nFlags ) noexcept
{
	constexpr uint32_t READ = static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead );
	constexpr uint32_t WRITE = static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite );
	constexpr uint32_t CREATE = static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate );
	constexpr uint32_t TRUNCATE = static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate );
	constexpr uint32_t APPEND = static_cast<uint32_t>( SIRFileOpenFlag::FileOpenAppend );
	constexpr uint32_t EXCLUSIVE = static_cast<uint32_t>( SIRFileOpenFlag::FileOpenExclusive );
	return !( nFlags & ~( READ | WRITE | CREATE | TRUNCATE | APPEND | EXCLUSIVE ) ) && ( nFlags & ( READ | WRITE ) ) &&
		   ( !( nFlags & ( CREATE | TRUNCATE | APPEND ) ) || ( nFlags & WRITE ) ) && ( !( nFlags & EXCLUSIVE ) || ( nFlags & CREATE ) ) &&
		   !( ( nFlags & APPEND ) && ( nFlags & TRUNCATE ) );
}

SIRFileResult SIRPlatformFile::open( SIRStringView path, uint32_t nFlags ) noexcept
{
	char szPath[SIR_FILESYSTEM_MAX_PATH_BYTES];
	return SIRPlatformFileSystem::copyNativePath( path, szPath, sizeof( szPath ) ) ? open( szPath, nFlags ) : SIRFileResult::FileInvalidArgument;
}

SIRFileResult SIRPlatformFileSystem::removeFile( SIRStringView path ) noexcept
{
	char szPath[SIR_FILESYSTEM_MAX_PATH_BYTES];
	return copyNativePath( path, szPath, sizeof( szPath ) ) ? removeFile( szPath ) : SIRFileResult::FileInvalidArgument;
}

SIRFileResult SIRPlatformFileSystem::renameFileReplace( SIRStringView source, SIRStringView destination ) noexcept
{
	char szSource[SIR_FILESYSTEM_MAX_PATH_BYTES], szDestination[SIR_FILESYSTEM_MAX_PATH_BYTES];
	if ( !copyNativePath( source, szSource, sizeof( szSource ) ) || !copyNativePath( destination, szDestination, sizeof( szDestination ) ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	return renameFileReplace( szSource, szDestination );
}

SIRFileResult SIRPlatformRootDirectory::openRoot( SIRStringView path ) noexcept
{
	char szPath[SIR_FILESYSTEM_MAX_PATH_BYTES];
	return SIRPlatformFileSystem::copyNativePath( path, szPath, sizeof( szPath ) ) ? openRoot( szPath ) : SIRFileResult::FileInvalidArgument;
}

SIRFileResult SIRPlatformRootDirectory::openRead( SIRStringView path, SIRPlatformFile *pFile ) const noexcept
{
	return openFile( path, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), pFile );
}

SIRPlatformStorageResult SIRPlatformStorageQuery::queryPath( SIRStringView path, SIRPlatformStorageObservation *pObservation ) noexcept
{
	char szPath[SIR_FILESYSTEM_MAX_PATH_BYTES];
	return queryPath( SIRPlatformFileSystem::copyNativePath( path, szPath, sizeof( szPath ) ) ? szPath : nullptr, pObservation );
}

// Native and rooted saves share one transaction; only their path access differs.
SIRPlatformAtomicResult SIRPlatformFileSystem::checkAtomicExpected( const SIRAtomicFilePaths& rPaths, SIRSpan<const uint8_t> expected ) noexcept
{
	if ( !expected.data() ) {
		return SIRPlatformAtomicResult::AtomicSaveOk;
	}
	SIRPlatformFile file;
	if ( rPaths.pRoot ) {
		const SIRFileResult eOpen = rPaths.pRoot->openRead( rPaths.Destination, &file );
		if ( eOpen == SIRFileResult::FileNotFound ) {
			return SIRPlatformAtomicResult::AtomicSaveConflict;
		}
		if ( eOpen != SIRFileResult::FileOk ) {
			return SIRPlatformAtomicResult::AtomicSaveIoError;
		}
	} else {
		const SIRPlatformAtomicResult eOpen = openAtomicNative( rPaths.Destination, false, &file );
		if ( eOpen != SIRPlatformAtomicResult::AtomicSaveOk ) {
			return eOpen;
		}
	}
	const SIRPlatformAtomicResult eReadFailure = rPaths.pRoot ? SIRPlatformAtomicResult::AtomicSaveConflict : SIRPlatformAtomicResult::AtomicSaveIoError;
	uint64_t nSize = 0;
	if ( file.getSize( &nSize ) != SIRFileResult::FileOk ) {
		return eReadFailure;
	}
	if ( nSize != expected.size() ) {
		return SIRPlatformAtomicResult::AtomicSaveConflict;
	}
	uint8_t szBuffer[4096];
	for ( size_t nOffset = 0; nOffset < expected.size(); ) {
		const size_t nRemaining = expected.size() - nOffset;
		const size_t nChunk = nRemaining < sizeof( szBuffer ) ? nRemaining : sizeof( szBuffer );
		uint64_t nRead = 0;
		if ( file.read( szBuffer, nChunk, &nRead ) != SIRFileResult::FileOk || nRead != nChunk ) {
			return eReadFailure;
		}
		if ( !SIRMemoryOps::equalBytes( szBuffer, expected.data() + nOffset, nChunk ) ) {
			return SIRPlatformAtomicResult::AtomicSaveConflict;
		}
		nOffset += nChunk;
	}
	if ( rPaths.pRoot ) {
		return SIRPlatformAtomicResult::AtomicSaveOk;
	}
	return file.close() == SIRFileResult::FileOk ? SIRPlatformAtomicResult::AtomicSaveOk : SIRPlatformAtomicResult::AtomicSaveIoError;
}

SIRPlatformAtomicResult SIRPlatformFileSystem::writeAtomicTransaction(
	const SIRAtomicFilePaths& rPaths,
	SIRSpan<const uint8_t> bytes,
	SIRSpan<const uint8_t> expected
) noexcept
{
	const SIRPlatformRootDirectory *pRoot = rPaths.pRoot;
	if ( pRoot ) {
		SIRFileInfo prior{};
		const SIRFileResult eQuery = pRoot->query( rPaths.Destination, &prior );
		if ( eQuery == SIRFileResult::FileOk && !prior.bRegularFile ) {
			return SIRPlatformAtomicResult::AtomicSaveReplaceFailed;
		}
		if ( eQuery != SIRFileResult::FileOk && eQuery != SIRFileResult::FileNotFound ) {
			return SIRPlatformAtomicResult::AtomicSaveInvalidPath;
		}
	} else {
		const SIRPlatformAtomicResult eProbe = probeAtomicNative( rPaths.Destination );
		if ( eProbe != SIRPlatformAtomicResult::AtomicSaveOk ) {
			return eProbe;
		}
	}
	SIRPlatformAtomicResult eResult = checkAtomicExpected( rPaths, expected );
	if ( eResult != SIRPlatformAtomicResult::AtomicSaveOk ) {
		return eResult;
	}
	SIRPlatformFile staged;
	if ( pRoot ) {
		constexpr uint32_t FLAGS = static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) |
								   static_cast<uint32_t>( SIRFileOpenFlag::FileOpenExclusive );
		const SIRFileResult eOpen = pRoot->openFile( rPaths.Temporary, FLAGS, &staged );
		if ( eOpen != SIRFileResult::FileOk ) {
			return eOpen == SIRFileResult::FileAlreadyExists ? SIRPlatformAtomicResult::AtomicSaveTempExists
				   : eOpen == SIRFileResult::FileNoSpace	 ? SIRPlatformAtomicResult::AtomicSaveOutOfCapacity
															 : SIRPlatformAtomicResult::AtomicSaveIoError;
		}
	} else {
		eResult = openAtomicNative( rPaths.Temporary, true, &staged );
		if ( eResult != SIRPlatformAtomicResult::AtomicSaveOk ) {
			return eResult;
		}
	}
	uint64_t nWritten = 0;
	eResult = SIRPlatformAtomicResult::AtomicSaveIoError;
	const bool bPrepared = pRoot ? pRoot->prepareReplacement( rPaths.Destination, staged ) : prepareAtomicNative( rPaths.Destination, staged );
	if ( bPrepared && staged.write( bytes.data(), bytes.size(), &nWritten ) == SIRFileResult::FileOk && nWritten == bytes.size() &&
		 staged.flush() == SIRFileResult::FileOk && staged.close() == SIRFileResult::FileOk ) {
		eResult = checkAtomicExpected( rPaths, expected );
		if ( eResult == SIRPlatformAtomicResult::AtomicSaveOk ) {
			const SIRFileResult eRename =
				pRoot ? pRoot->rename( rPaths.Temporary, rPaths.Destination ) : renameFileReplace( rPaths.Temporary, rPaths.Destination );
			if ( eRename == SIRFileResult::FileOk ) {
				const bool bDurable = pRoot ? pRoot->syncDirectory() : syncAtomicNative( rPaths.Destination );
				return bDurable ? SIRPlatformAtomicResult::AtomicSaveOk : SIRPlatformAtomicResult::AtomicSaveCommittedNotDurable;
			}
			eResult = SIRPlatformAtomicResult::AtomicSaveReplaceFailed;
		}
	}
	static_cast<void>( staged.close() );
	if ( pRoot ) {
		static_cast<void>( pRoot->remove( rPaths.Temporary ) );
	} else {
		static_cast<void>( removeFile( rPaths.Temporary ) );
	}
	return eResult;
}
