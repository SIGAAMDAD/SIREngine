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

#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

SIRFileLock::SIRFileLock( void ) noexcept
	: m_hHandle( -1 )
{
}

SIRFileLock::SIRFileLock( const char *pszLockPath ) noexcept
	: m_hHandle( -1 )
{
	if ( pszLockPath == nullptr || pszLockPath[0] == '\0' ) {
		return;
	}

	const int nDescriptor = open( pszLockPath, O_RDWR | O_CREAT | O_CLOEXEC, 0600 );
	if ( nDescriptor < 0 ) {
		return;
	}

	while ( flock( nDescriptor, LOCK_EX ) != 0 ) {
		if ( errno != EINTR ) {
			static_cast<void>( close( nDescriptor ) );
			return;
		}
	}

	m_hHandle = nDescriptor;
}

SIRFileLock::~SIRFileLock( void ) noexcept
{
	unlock();
}

void SIRFileLock::unlock( void ) noexcept
{
	if ( m_hHandle >= 0 ) {
		static_cast<void>( flock( m_hHandle, LOCK_UN ) );
		static_cast<void>( ::close( m_hHandle ) );
		m_hHandle = -1;
	}
}

bool SIRFileLock::isLocked( void ) const noexcept
{
	return m_hHandle >= 0;
}

SIRFileResult SIRFileLock::tryLock( const SIRPlatformRootDirectory& rRoot, SIRStringView path ) noexcept
{
	if ( isLocked() ) {
		return SIRFileResult::FileAlreadyExists;
	}
	SIRPlatformFile file;
	const SIRFileOpenFlag eFlags = SIRFileOpenFlag::FileOpenRead | SIRFileOpenFlag::FileOpenWrite | SIRFileOpenFlag::FileOpenCreate;
	const SIRFileResult eOpen = rRoot.openFile( path, eFlags, &file );
	if ( eOpen != SIRFileResult::FileOk ) {
		return eOpen;
	}
	while ( flock( file.m_hNativeHandle, LOCK_EX | LOCK_NB ) != 0 ) {
		const int nError = errno;
		if ( nError == EINTR ) {
			continue;
		}
		return nError == EWOULDBLOCK ? SIRFileResult::FileAlreadyExists : SIRPlatformFile::nativeError( nError );
	}
	m_hHandle = file.m_hNativeHandle;
	file.m_hNativeHandle = -1;
	return SIRFileResult::FileOk;
}
