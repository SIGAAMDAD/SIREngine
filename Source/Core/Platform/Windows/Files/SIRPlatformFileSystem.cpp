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

#include <stddef.h>
#include <string.h>
#include <wchar.h>

static SIRFileSystemResult sirWindowsFileSystemError( DWORD nError ) noexcept
{
	switch ( nError ) {
	case ERROR_FILE_NOT_FOUND:
	case ERROR_PATH_NOT_FOUND:
	case ERROR_INVALID_NAME:
		return SIRFileSystemResult::FilesystemNotFound;
	case ERROR_ALREADY_EXISTS:
	case ERROR_FILE_EXISTS:
		return SIRFileSystemResult::FilesystemAlreadyExists;
	case ERROR_ACCESS_DENIED:
	case ERROR_SHARING_VIOLATION:
		return SIRFileSystemResult::FilesystemAccessDenied;
	case ERROR_FILENAME_EXCED_RANGE:
	case ERROR_BUFFER_OVERFLOW:
		return SIRFileSystemResult::FilesystemBufferTooSmall;
	default:
		return SIRFileSystemResult::FilesystemIoError;
	}
}

static uint64_t sirWindowsFileTimeNanoseconds( const FILETIME& rTime ) noexcept
{
	return SIRPlatformFile::unixNanoseconds( ( uint64_t( rTime.dwHighDateTime ) << 32 ) | rTime.dwLowDateTime );
}

static void sirWindowsFillFileInfo( DWORD nAttributes, DWORD nSizeHigh, DWORD nSizeLow, const FILETIME& rTime, SIRFileSystemInfo *pInfo ) noexcept
{
	pInfo->nSizeBytes = ( static_cast<uint64_t>( nSizeHigh ) << 32 ) | nSizeLow;
	pInfo->nModifiedNanoseconds = sirWindowsFileTimeNanoseconds( rTime );
	pInfo->eType = ( nAttributes & FILE_ATTRIBUTE_REPARSE_POINT ) != 0 ? SIRFileSystemEntryType::FilesystemSymlink
				   : ( nAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0   ? SIRFileSystemEntryType::FilesystemDirectory
																	   : SIRFileSystemEntryType::FilesystemRegularFile;
}

SIRFileSystemResult SIRPlatformFileSystem::query( const char *pszPath, SIRFileSystemInfo *pInfo ) noexcept
{
	if ( pszPath == nullptr || pszPath[0] == '\0' || pInfo == nullptr ) {
		return SIRFileSystemResult::FilesystemInvalidArgument;
	}
	wchar_t szPath[32768];
	if ( !SIRPlatformFile::convertPath( pszPath, szPath, 32768 ) ) {
		return SIRFileSystemResult::FilesystemInvalidArgument;
	}
	WIN32_FILE_ATTRIBUTE_DATA data{};
	if ( !GetFileAttributesExW( szPath, GetFileExInfoStandard, &data ) ) {
		return sirWindowsFileSystemError( GetLastError() );
	}
	sirWindowsFillFileInfo( data.dwFileAttributes, data.nFileSizeHigh, data.nFileSizeLow, data.ftLastWriteTime, pInfo );
	return SIRFileSystemResult::FilesystemOk;
}

SIRFileSystemResult SIRPlatformFileSystem::createDirectory( const char *pszPath, bool bRecursive ) noexcept
{
	if ( pszPath == nullptr || pszPath[0] == '\0' ) {
		return SIRFileSystemResult::FilesystemInvalidArgument;
	}
	wchar_t szPath[32768];
	if ( !SIRPlatformFile::convertPath( pszPath, szPath, 32768 ) ) {
		return SIRFileSystemResult::FilesystemInvalidArgument;
	}
	if ( !bRecursive ) {
		return CreateDirectoryW( szPath, nullptr ) ? SIRFileSystemResult::FilesystemOk : sirWindowsFileSystemError( GetLastError() );
	}
	const size_t nLength = wcslen( szPath );
	size_t nRoot = 0;
	if ( nLength >= 2 && szPath[1] == L':' ) {
		nRoot = nLength >= 3 && ( szPath[2] == L'\\' || szPath[2] == L'/' ) ? 3 : 2;
	} else if ( nLength > 2 && szPath[0] == L'\\' && szPath[1] == L'\\' ) {
		// Skip UNC server and share prefixes; those are not creatable directories.
		size_t i = 2;
		for ( uint32_t nPart = 0; nPart < 2 && i < nLength; ++nPart ) {
			while ( i < nLength && szPath[i] != L'\\' && szPath[i] != L'/' ) {
				++i;
			}
			if ( i < nLength ) {
				++i;
			}
		}
		nRoot = i;
	}
	for ( size_t i = nRoot; i <= nLength; ++i ) {
		if ( szPath[i] != L'\\' && szPath[i] != L'/' && szPath[i] != L'\0' ) {
			continue;
		}
		if ( i == nRoot || ( i > 0 && ( szPath[i - 1] == L'\\' || szPath[i - 1] == L'/' ) ) ) {
			continue;
		}
		const wchar_t cSaved = szPath[i];
		szPath[i] = L'\0';
		if ( !CreateDirectoryW( szPath, nullptr ) ) {
			const DWORD nError = GetLastError();
			if ( nError != ERROR_ALREADY_EXISTS ) {
				return sirWindowsFileSystemError( nError );
			}
			const DWORD nAttributes = GetFileAttributesW( szPath );
			if ( nAttributes == INVALID_FILE_ATTRIBUTES || ( nAttributes & FILE_ATTRIBUTE_DIRECTORY ) == 0 ) {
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
	wchar_t szPath[32768];
	if ( !SIRPlatformFile::convertPath( pszPath, szPath, 32768 ) ) {
		return SIRFileSystemResult::FilesystemInvalidArgument;
	}
	return RemoveDirectoryW( szPath ) ? SIRFileSystemResult::FilesystemOk : sirWindowsFileSystemError( GetLastError() );
}

SIRFileSystemResult SIRPlatformFileSystem::renameReplace( const char *pszOldPath, const char *pszNewPath ) noexcept
{
	if ( pszOldPath == nullptr || pszNewPath == nullptr || pszOldPath[0] == '\0' || pszNewPath[0] == '\0' ) {
		return SIRFileSystemResult::FilesystemInvalidArgument;
	}
	wchar_t szOldPath[32768];
	wchar_t szNewPath[32768];
	if ( !SIRPlatformFile::convertPath( pszOldPath, szOldPath, 32768 ) || !SIRPlatformFile::convertPath( pszNewPath, szNewPath, 32768 ) ) {
		return SIRFileSystemResult::FilesystemInvalidArgument;
	}
	return MoveFileExW( szOldPath, szNewPath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ) ? SIRFileSystemResult::FilesystemOk
																								   : sirWindowsFileSystemError( GetLastError() );
}

SIRFileSystemResult SIRPlatformFileSystem::enumerate( const char *pszDirectory, sirFileSystemVisitor_t pVisitor, void *pContext ) noexcept
{
	if ( pszDirectory == nullptr || pszDirectory[0] == '\0' || pVisitor == nullptr ) {
		return SIRFileSystemResult::FilesystemInvalidArgument;
	}
	wchar_t szPath[32768];
	if ( !SIRPlatformFile::convertPath( pszDirectory, szPath, 32768 ) ) {
		return SIRFileSystemResult::FilesystemInvalidArgument;
	}
	size_t nLength = wcslen( szPath );
	if ( nLength + 3 >= 32768 ) {
		return SIRFileSystemResult::FilesystemBufferTooSmall;
	}
	if ( szPath[nLength - 1] != L'\\' && szPath[nLength - 1] != L'/' ) {
		szPath[nLength++] = L'\\';
	}
	szPath[nLength++] = L'*';
	szPath[nLength] = L'\0';
	WIN32_FIND_DATAW entry{};
	HANDLE hFind = FindFirstFileW( szPath, &entry );
	if ( hFind == INVALID_HANDLE_VALUE ) {
		return sirWindowsFileSystemError( GetLastError() );
	}
	SIRFileSystemResult eResult = SIRFileSystemResult::FilesystemOk;
	do {
		if ( wcscmp( entry.cFileName, L"." ) == 0 || wcscmp( entry.cFileName, L".." ) == 0 ) {
			continue;
		}
		char szName[2048];
		if ( WideCharToMultiByte( CP_UTF8, WC_ERR_INVALID_CHARS, entry.cFileName, -1, szName, static_cast<int>( sizeof( szName ) ), nullptr, nullptr ) == 0 ) {
			eResult = SIRFileSystemResult::FilesystemBufferTooSmall;
			break;
		}
		SIRFileSystemInfo info{};
		sirWindowsFillFileInfo( entry.dwFileAttributes, entry.nFileSizeHigh, entry.nFileSizeLow, entry.ftLastWriteTime, &info );
		if ( !pVisitor( szName, &info, pContext ) ) {
			eResult = SIRFileSystemResult::FilesystemStopped;
			break;
		}
	} while ( FindNextFileW( hFind, &entry ) );
	if ( eResult == SIRFileSystemResult::FilesystemOk && GetLastError() != ERROR_NO_MORE_FILES ) {
		eResult = sirWindowsFileSystemError( GetLastError() );
	}
	FindClose( hFind );
	return eResult;
}

// Core-owned atomic scene replacement and bounded regular-file reads.
SIRFileSystemResult SIRPlatformFileSystem::readFilePlatform( const char *pszPath, char *pszOutput, size_t nCapacity, size_t *pOutBytes ) noexcept
{
	wchar_t szPath[4096];
	memset( szPath, 0, sizeof( szPath ) );
	if ( !SIRPlatformFile::convertPath( pszPath, szPath, 4096 ) ) {
		return SIRFileSystemResult::FilesystemInvalidPath;
	}
	HANDLE hFile = CreateFileW(
		szPath,
		GENERIC_READ,
		FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
		nullptr,
		OPEN_EXISTING,
		FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
		nullptr
	);
	if ( hFile == INVALID_HANDLE_VALUE ) {
		return SIRFileSystemResult::FilesystemIoError;
	}
	BY_HANDLE_FILE_INFORMATION information{};
	LARGE_INTEGER nLength{};
	if ( !GetFileInformationByHandle( hFile, &information ) || !GetFileSizeEx( hFile, &nLength ) ) {
		CloseHandle( hFile );
		return SIRFileSystemResult::FilesystemIoError;
	}
	if ( ( information.dwFileAttributes & ( FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_DEVICE | FILE_ATTRIBUTE_REPARSE_POINT ) ) != 0 || nLength.QuadPart < 0 ) {
		CloseHandle( hFile );
		return SIRFileSystemResult::FilesystemInvalidPath;
	}
	if ( static_cast<uint64_t>( nLength.QuadPart ) > SIZE_MAX ) {
		CloseHandle( hFile );
		return SIRFileSystemResult::FilesystemOutOfCapacity;
	}
	const size_t nFileBytes = static_cast<size_t>( nLength.QuadPart );
	*pOutBytes = nFileBytes;
	if ( pszOutput == nullptr ) {
		return CloseHandle( hFile ) ? SIRFileSystemResult::FilesystemOk : SIRFileSystemResult::FilesystemIoError;
	}
	if ( nCapacity < nFileBytes ) {
		CloseHandle( hFile );
		return SIRFileSystemResult::FilesystemOutOfCapacity;
	}
	size_t nRead = 0;
	while ( nRead < nFileBytes ) {
		const size_t nRemaining = nFileBytes - nRead;
		const DWORD nChunk = nRemaining > 1048576 ? 1048576 : static_cast<DWORD>( nRemaining );
		DWORD nActual = 0;
		if ( !ReadFile( hFile, pszOutput + nRead, nChunk, &nActual, nullptr ) || nActual == 0 ) {
			CloseHandle( hFile );
			return SIRFileSystemResult::FilesystemIoError;
		}
		nRead += nActual;
	}
	char szExtra[1];
	memset( szExtra, 0, sizeof( szExtra ) );
	DWORD nExtra = 0;
	const bool bComplete = ReadFile( hFile, szExtra, 1, &nExtra, nullptr ) != 0 && nExtra == 0;
	const bool bClosed = CloseHandle( hFile ) != 0;
	return bComplete && bClosed ? SIRFileSystemResult::FilesystemOk : SIRFileSystemResult::FilesystemIoError;
}

SIRPlatformAtomicResult SIRPlatformFileSystem::probeAtomicNative( SIRStringView path ) noexcept
{
	wchar_t szPath[4096];
	if ( !SIRPlatformFile::convertPath( path.getData(), szPath, 4096 ) ) {
		return SIRPlatformAtomicResult::AtomicSaveInvalidPath;
	}
	const DWORD nAttributes = GetFileAttributesW( szPath );
	if ( nAttributes == INVALID_FILE_ATTRIBUTES ) {
		return GetLastError() == ERROR_FILE_NOT_FOUND ? SIRPlatformAtomicResult::AtomicSaveOk : SIRPlatformAtomicResult::AtomicSaveIoError;
	}
	if ( nAttributes & ( FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE ) ) {
		return SIRPlatformAtomicResult::AtomicSaveInvalidPath;
	}
	return nAttributes & FILE_ATTRIBUTE_DIRECTORY ? SIRPlatformAtomicResult::AtomicSaveReplaceFailed : SIRPlatformAtomicResult::AtomicSaveOk;
}

SIRPlatformAtomicResult SIRPlatformFileSystem::openAtomicNative( SIRStringView path, bool bStage, SIRPlatformFile *pFile ) noexcept
{
	wchar_t szPath[4096];
	if ( !SIRPlatformFile::convertPath( path.getData(), szPath, 4096 ) ) {
		return SIRPlatformAtomicResult::AtomicSaveInvalidPath;
	}
	const HANDLE hFile = CreateFileW(
		szPath,
		bStage ? GENERIC_WRITE : GENERIC_READ,
		bStage ? 0 : FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
		nullptr,
		bStage ? CREATE_NEW : OPEN_EXISTING,
		FILE_FLAG_OVERLAPPED | ( bStage ? FILE_ATTRIBUTE_NORMAL : FILE_FLAG_OPEN_REPARSE_POINT ),
		nullptr
	);
	if ( hFile == INVALID_HANDLE_VALUE ) {
		const DWORD nError = GetLastError();
		if ( bStage && ( nError == ERROR_FILE_EXISTS || nError == ERROR_ALREADY_EXISTS ) ) {
			return SIRPlatformAtomicResult::AtomicSaveTempExists;
		}
		if ( !bStage && nError == ERROR_FILE_NOT_FOUND ) {
			return SIRPlatformAtomicResult::AtomicSaveConflict;
		}
		return SIRPlatformAtomicResult::AtomicSaveIoError;
	}
	BY_HANDLE_FILE_INFORMATION info{};
	if ( !GetFileInformationByHandle( hFile, &info ) ) {
		CloseHandle( hFile );
		if ( bStage ) {
			DeleteFileW( szPath );
		}
		return SIRPlatformAtomicResult::AtomicSaveIoError;
	}
	if ( info.dwFileAttributes & ( FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE ) ) {
		CloseHandle( hFile );
		return SIRPlatformAtomicResult::AtomicSaveInvalidPath;
	}
	pFile->m_hNativeHandle = hFile;
	pFile->m_nFlags = static_cast<uint32_t>( bStage ? SIRFileOpenFlag::FileOpenWrite : SIRFileOpenFlag::FileOpenRead );
	return SIRPlatformAtomicResult::AtomicSaveOk;
}

bool SIRPlatformFileSystem::prepareAtomicNative( SIRStringView, SIRPlatformFile& ) noexcept
{
	return true;
}

// renameFileReplace already requests MOVEFILE_WRITE_THROUGH.
bool SIRPlatformFileSystem::syncAtomicNative( SIRStringView ) noexcept
{
	return true;
}
