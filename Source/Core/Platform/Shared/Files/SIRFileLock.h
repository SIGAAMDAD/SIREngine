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

#ifndef __SIR_FILELOCK_H__
#define __SIR_FILELOCK_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Files/SIRPlatformRootDirectory.h>
#include <stdint.h>

#if SIR_PLATFORM_WIN32
#elif !PlatformLinux
#error "SIRFileLock currently supports Windows and Linux only"
#endif

// Locks a persistent, caller-chosen file path across processes. The lock file
// must not be unlinked while any process may hold or acquire its lock.
class SIRFileLock
{
public:
	SIRFileLock( void ) noexcept;
	explicit SIRFileLock( const char *pszLockPath ) noexcept;
	explicit SIRFileLock( const SIRFileLock& ) = delete;
	explicit SIRFileLock( SIRFileLock&& ) = delete;
	~SIRFileLock() noexcept;

	SIRFileLock& operator=( const SIRFileLock& ) = delete;
	SIRFileLock& operator=( SIRFileLock&& ) = delete;

	bool isLocked( void ) const noexcept;
	[[nodiscard]] SIRFileResult tryLock( const SIRPlatformRootDirectory& rRoot, SIRStringView path ) noexcept;
	void unlock( void ) noexcept;

private:
#if SIR_PLATFORM_WIN32
	HANDLE m_hHandle;
#elif PlatformLinux
	int m_hHandle;
#endif
};

#endif // __SIR_FILELOCK_H__
