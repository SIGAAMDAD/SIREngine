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

#include <Core/Platform/Shared/Files/SIRFileLock.h>

SIRFileLock::SIRFileLock( void ) noexcept
	: m_hHandle( INVALID_HANDLE_VALUE )
{
}

SIRFileLock::SIRFileLock( const char *pszLockPath ) noexcept
	: m_hHandle( INVALID_HANDLE_VALUE )
{
	if ( pszLockPath == nullptr || pszLockPath[0] == '\0' ) {
		return;
	}

	const int nCharacters = MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, pszLockPath, -1, nullptr, 0 );
	if ( nCharacters <= 0 || nCharacters > 4096 ) {
		return;
	}

	wchar_t szWidePath[4096];
	if ( MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, pszLockPath, -1, szWidePath, nCharacters ) != nCharacters ) {
		return;
	}

	const HANDLE pHandle =
		CreateFileW( szWidePath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr );
	if ( pHandle == INVALID_HANDLE_VALUE ) {
		return;
	}

	OVERLAPPED overlapped{};
	if ( LockFileEx( pHandle, LOCKFILE_EXCLUSIVE_LOCK, 0, 1, 0, &overlapped ) == FALSE ) {
		static_cast<void>( CloseHandle( pHandle ) );
		return;
	}

	m_hHandle = pHandle;
}

SIRFileLock::~SIRFileLock( void ) noexcept
{
	unlock();
}

void SIRFileLock::unlock( void ) noexcept
{
	if ( m_hHandle != INVALID_HANDLE_VALUE ) {
		OVERLAPPED overlapped{};
		static_cast<void>( UnlockFileEx( m_hHandle, 0, 1, 0, &overlapped ) );
		static_cast<void>( CloseHandle( m_hHandle ) );
		m_hHandle = INVALID_HANDLE_VALUE;
	}
}

bool SIRFileLock::isLocked( void ) const noexcept
{
	return m_hHandle != INVALID_HANDLE_VALUE;
}

SIRFileResult SIRFileLock::tryLock( const SIRPlatformRootDirectory& rRoot, SIRStringView path ) noexcept
{
	if ( isLocked() ) {
		return SIRFileResult::FileAlreadyExists;
	}
	SIRPlatformFile file;
	const uint32_t nFlags = static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) |
							static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate );
	const SIRFileResult eOpen = rRoot.openFile( path, static_cast<SIRFileOpenFlag>( nFlags ), &file );
	if ( eOpen != SIRFileResult::FileOk ) {
		return eOpen;
	}
	OVERLAPPED overlapped{};
	if ( LockFileEx( file.m_hNativeHandle, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &overlapped ) == FALSE ) {
		const DWORD nError = GetLastError();
		return nError == ERROR_LOCK_VIOLATION ? SIRFileResult::FileAlreadyExists : SIRPlatformFile::nativeError( nError );
	}
	m_hHandle = file.m_hNativeHandle;
	file.m_hNativeHandle = INVALID_HANDLE_VALUE;
	return SIRFileResult::FileOk;
}
