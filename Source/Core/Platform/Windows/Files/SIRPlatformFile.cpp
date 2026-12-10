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

SIRFileResult SIRPlatformFile::nativeError( DWORD nError, bool bRoot ) noexcept
{
	if ( bRoot ) {
		if ( nError == ERROR_CANT_ACCESS_FILE ) {
			return SIRFileResult::FileAccessDenied;
		}
		if ( nError == ERROR_FILENAME_EXCED_RANGE ) {
			return SIRFileResult::FileOutOfRange;
		}
		if ( nError == ERROR_LOCK_VIOLATION || nError == ERROR_HANDLE_EOF || nError == ERROR_NEGATIVE_SEEK || nError == ERROR_ARITHMETIC_OVERFLOW ) {
			return SIRFileResult::FileIoError;
		}
	}
	switch ( nError ) {
	case ERROR_FILE_NOT_FOUND:
	case ERROR_PATH_NOT_FOUND:
		return SIRFileResult::FileNotFound;
	case ERROR_FILE_EXISTS:
	case ERROR_ALREADY_EXISTS:
		return SIRFileResult::FileAlreadyExists;
	case ERROR_ACCESS_DENIED:
	case ERROR_SHARING_VIOLATION:
	case ERROR_LOCK_VIOLATION:
		return SIRFileResult::FileAccessDenied;
	case ERROR_DISK_FULL:
	case ERROR_HANDLE_DISK_FULL:
		return SIRFileResult::FileNoSpace;
	case ERROR_HANDLE_EOF:
		return SIRFileResult::FileEndOfFile;
	case ERROR_NEGATIVE_SEEK:
	case ERROR_ARITHMETIC_OVERFLOW:
		return SIRFileResult::FileOutOfRange;
	case ERROR_INVALID_PARAMETER:
	case ERROR_INVALID_NAME:
		return SIRFileResult::FileInvalidArgument;
	default:
		return SIRFileResult::FileIoError;
	}
}

bool SIRPlatformFile::convertPath( const char *pszUtf8Path, wchar_t *pszOutput, int nCapacity ) noexcept
{
	return pszUtf8Path != nullptr && pszUtf8Path[0] != '\0' && MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, pszUtf8Path, -1, pszOutput, nCapacity ) != 0;
}

uint64_t SIRPlatformFile::unixNanoseconds( uint64_t nTicks ) noexcept
{
	constexpr uint64_t EPOCH = 116444736000000000ull;
	return nTicks >= EPOCH && nTicks - EPOCH <= UINT64_MAX / 100 ? ( nTicks - EPOCH ) * 100 : 0;
}

// Each positional I/O has its own OVERLAPPED/event; no shared file pointer.
static SIRFileResult sirFileTransferWindows(
	HANDLE hFile,
	uint64_t nOffset,
	void *pBuffer,
	DWORD nBytes,
	bool bWrite,
	bool bAppend,
	DWORD *pTransferred
) noexcept
{
	OVERLAPPED request{};
	request.Offset = bAppend ? MAXDWORD : static_cast<DWORD>( nOffset );
	request.OffsetHigh = bAppend ? MAXDWORD : static_cast<DWORD>( nOffset >> 32 );
	request.hEvent = CreateEventW( nullptr, TRUE, FALSE, nullptr );
	if ( request.hEvent == nullptr ) {
		return SIRPlatformFile::nativeError( GetLastError() );
	}
	DWORD nResultBytes = 0;
	BOOL bSuccess = bWrite ? WriteFile( hFile, pBuffer, nBytes, &nResultBytes, &request ) : ReadFile( hFile, pBuffer, nBytes, &nResultBytes, &request );
	DWORD nError = bSuccess ? ERROR_SUCCESS : GetLastError();
	if ( !bSuccess && nError == ERROR_IO_PENDING ) {
		bSuccess = GetOverlappedResult( hFile, &request, &nResultBytes, TRUE );
		nError = bSuccess ? ERROR_SUCCESS : GetLastError();
	}
	CloseHandle( request.hEvent );
	if ( !bSuccess ) {
		return SIRPlatformFile::nativeError( nError );
	}
	*pTransferred = nResultBytes;
	return SIRFileResult::FileOk;
}

SIRPlatformFile::SIRPlatformFile( void ) noexcept
	: m_hNativeHandle( INVALID_HANDLE_VALUE ),
	  m_nCursor( 0 ),
	  m_nFlags( 0 )
{
}

SIRPlatformFile::SIRPlatformFile( SIRPlatformFile&& other ) noexcept
	: m_hNativeHandle( other.m_hNativeHandle ),
	  m_nCursor( other.m_nCursor ),
	  m_nFlags( other.m_nFlags )
{
	other.m_hNativeHandle = INVALID_HANDLE_VALUE;
	other.m_nCursor = 0;
	other.m_nFlags = 0;
}

SIRPlatformFile::~SIRPlatformFile( void ) noexcept
{
	static_cast<void>( close() );
}

SIRFileResult SIRPlatformFile::open( const char *pszUtf8Path, uint32_t nFlags ) noexcept
{
	if ( isOpen() || !validFlags( nFlags ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	wchar_t szPath[32768];
	if ( !SIRPlatformFile::convertPath( pszUtf8Path, szPath, 32768 ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	DWORD nAccess = 0;
	if ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) ) {
		nAccess |= GENERIC_READ;
	}
	if ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) ) {
		nAccess |= GENERIC_WRITE;
	}
	DWORD nDisposition = OPEN_EXISTING;
	if ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenExclusive ) ) {
		nDisposition = CREATE_NEW;
	} else if ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) ) {
		nDisposition = ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate ) ) ? CREATE_ALWAYS : OPEN_ALWAYS;
	} else if ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate ) ) {
		nDisposition = TRUNCATE_EXISTING;
	}
	DWORD nFlagsAndAttributes = FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED;
	if ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenSequential ) ) {
		nFlagsAndAttributes |= FILE_FLAG_SEQUENTIAL_SCAN;
	} else if ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRandom ) ) {
		nFlagsAndAttributes |= FILE_FLAG_RANDOM_ACCESS;
	}
	HANDLE hFile = CreateFileW(
		szPath, nAccess, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, nDisposition, nFlagsAndAttributes, nullptr
	);
	if ( hFile == INVALID_HANDLE_VALUE ) {
		return SIRPlatformFile::nativeError( GetLastError() );
	}
	LARGE_INTEGER nSize{};
	if ( GetFileType( hFile ) != FILE_TYPE_DISK || !GetFileSizeEx( hFile, &nSize ) || nSize.QuadPart < 0 ) {
		CloseHandle( hFile );
		return SIRFileResult::FileIoError;
	}
	m_hNativeHandle = hFile;
	m_nCursor = ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenAppend ) ) ? static_cast<uint64_t>( nSize.QuadPart ) : 0;
	m_nFlags = nFlags;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformFile::close( void ) noexcept
{
	if ( !isOpen() ) {
		return SIRFileResult::FileOk;
	}
	HANDLE hFile = m_hNativeHandle;
	m_hNativeHandle = INVALID_HANDLE_VALUE;
	m_nCursor = 0;
	m_nFlags = 0;
	return CloseHandle( hFile ) ? SIRFileResult::FileOk : SIRPlatformFile::nativeError( GetLastError() );
}

bool SIRPlatformFile::isOpen( void ) const noexcept
{
	return m_hNativeHandle != INVALID_HANDLE_VALUE;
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
		DWORD nStep = static_cast<DWORD>( nRemaining < 1024 * 1024 ? nRemaining : 1024 * 1024 );
		DWORD nRead = 0;
		SIRFileResult eResult = sirFileTransferWindows( m_hNativeHandle, nOffset + *pTransferred, pOutput + *pTransferred, nStep, false, false, &nRead );
		if ( eResult == SIRFileResult::FileEndOfFile ) {
			return SIRFileResult::FileEndOfFile;
		}
		if ( eResult != SIRFileResult::FileOk ) {
			return eResult;
		}
		if ( nRead == 0 ) {
			return SIRFileResult::FileEndOfFile;
		}
		*pTransferred += nRead;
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
		DWORD nStep = static_cast<DWORD>( nRemaining < 1024 * 1024 ? nRemaining : 1024 * 1024 );
		DWORD nWritten = 0;
		SIRFileResult eResult =
			sirFileTransferWindows( m_hNativeHandle, nOffset + *pTransferred, const_cast<uint8_t *>( pInput + *pTransferred ), nStep, true, false, &nWritten );
		if ( eResult != SIRFileResult::FileOk ) {
			return eResult;
		}
		if ( nWritten == 0 ) {
			return SIRFileResult::FileIoError;
		}
		*pTransferred += nWritten;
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
	if ( !isOpen() ) {
		return SIRFileResult::FileClosed;
	}
	if ( nBytes != 0 && pSource == nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}
	const uint8_t *pInput = static_cast<const uint8_t *>( pSource );
	while ( *pTransferred < nBytes ) {
		uint64_t nRemaining = nBytes - *pTransferred;
		DWORD nStep = static_cast<DWORD>( nRemaining < 1024 * 1024 ? nRemaining : 1024 * 1024 );
		DWORD nWritten = 0;
		SIRFileResult eResult = sirFileTransferWindows( m_hNativeHandle, 0, const_cast<uint8_t *>( pInput + *pTransferred ), nStep, true, true, &nWritten );
		if ( eResult != SIRFileResult::FileOk ) {
			return eResult;
		}
		if ( nWritten == 0 ) {
			return SIRFileResult::FileIoError;
		}
		*pTransferred += nWritten;
	}
	uint64_t nSize = 0;
	if ( getSize( &nSize ) == SIRFileResult::FileOk ) {
		m_nCursor = nSize;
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
	} else if ( eOrigin != SIRFileSeekOrigin::FileSeekBegin ) {
		return SIRFileResult::FileInvalidArgument;
	}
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
	LARGE_INTEGER nSize{};
	if ( !GetFileSizeEx( m_hNativeHandle, &nSize ) ) {
		return SIRPlatformFile::nativeError( GetLastError() );
	}
	if ( nSize.QuadPart < 0 ) {
		return SIRFileResult::FileOutOfRange;
	}
	*pBytes = static_cast<uint64_t>( nSize.QuadPart );
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformFile::flush( void ) const noexcept
{
	if ( !isOpen() ) {
		return SIRFileResult::FileClosed;
	}
	if ( !( m_nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) ) ) {
		return SIRFileResult::FileOk;
	}
	return FlushFileBuffers( m_hNativeHandle ) ? SIRFileResult::FileOk : SIRPlatformFile::nativeError( GetLastError() );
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
	FILE_END_OF_FILE_INFO nEndInfo{};
	nEndInfo.EndOfFile.QuadPart = static_cast<LONGLONG>( nBytes );
	return SetFileInformationByHandle( m_hNativeHandle, FileEndOfFileInfo, &nEndInfo, sizeof( nEndInfo ) ) ? SIRFileResult::FileOk
																										   : SIRPlatformFile::nativeError( GetLastError() );
}

SIRFileResult SIRPlatformFileSystem::getFileInfo( const char *pszUtf8Path, SIRFileInfo *pInfo ) noexcept
{
	if ( pInfo == nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}
	wchar_t szPath[32768];
	if ( !SIRPlatformFile::convertPath( pszUtf8Path, szPath, 32768 ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	WIN32_FILE_ATTRIBUTE_DATA data{};
	if ( !GetFileAttributesExW( szPath, GetFileExInfoStandard, &data ) ) {
		return SIRPlatformFile::nativeError( GetLastError() );
	}
	SIRFileInfo info{};
	info.bDirectory = ( data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0;
	info.bRegularFile = !info.bDirectory;
	info.nSizeBytes = ( static_cast<uint64_t>( data.nFileSizeHigh ) << 32 ) | data.nFileSizeLow;
	info.nModifiedUnixNanoseconds =
		SIRPlatformFile::unixNanoseconds( ( uint64_t( data.ftLastWriteTime.dwHighDateTime ) << 32 ) | data.ftLastWriteTime.dwLowDateTime );
	*pInfo = info;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformFileSystem::removeFile( const char *pszUtf8Path ) noexcept
{
	wchar_t szPath[32768];
	if ( !SIRPlatformFile::convertPath( pszUtf8Path, szPath, 32768 ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	return DeleteFileW( szPath ) ? SIRFileResult::FileOk : SIRPlatformFile::nativeError( GetLastError() );
}

SIRFileResult SIRPlatformFileSystem::renameFileReplace( const char *pszOldPath, const char *pszNewPath ) noexcept
{
	wchar_t szOld[32768];
	wchar_t szNew[32768];
	if ( !SIRPlatformFile::convertPath( pszOldPath, szOld, 32768 ) || !SIRPlatformFile::convertPath( pszNewPath, szNew, 32768 ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	return MoveFileExW( szOld, szNew, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ) ? SIRFileResult::FileOk
																						   : SIRPlatformFile::nativeError( GetLastError() );
}
