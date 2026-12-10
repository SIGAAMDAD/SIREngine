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

#ifndef __SIR_CHILD_PROCESS_H__
#define __SIR_CHILD_PROCESS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#if SIR_PLATFORM_WIN32
#elif PlatformLinux
#include <sys/types.h>
#else
#error "SIRChildProcess currently supports Windows and Linux only"
#endif

#include <stdint.h>

enum class SIRChildProcessResult : uint8_t
{
	ChildProcessOk = 0,
	ChildProcessInvalidArgument = 1,
	ChildProcessAlreadyOpen = 2,
	ChildProcessClosed = 3,
	ChildProcessRunning = 4,
	ChildProcessTimedOut = 5,
	ChildProcessSpawnFailed = 6,
	ChildProcessOsError = 7
};

struct SIRChildProcessLaunch
{
	const char *pszExecutable;
	const char *const *ppszArguments;
	uint32_t nArgumentCount;
	const char *pszWorkingDirectory;
};

// Owns a child process. close() and destruction terminate a still-running
// child and reap/wait for it; no detached zombies remain on Linux.
// Call close() after observing an exit before reusing this object.
// Environment is inherited. Standard stream redirection will be provided
// by a later integration with SIRPlatformPipe after its branch is merged.
class SIRChildProcess final
{
public:
	explicit SIRChildProcess( void ) noexcept;
	explicit SIRChildProcess( const SIRChildProcess& ) = delete;
	explicit SIRChildProcess( SIRChildProcess&& ) = delete;
	~SIRChildProcess() noexcept;

	SIRChildProcess& operator=( const SIRChildProcess& ) = delete;
	SIRChildProcess& operator=( SIRChildProcess&& ) = delete;

	[[nodiscard]] SIRChildProcessResult start( const SIRChildProcessLaunch& rLaunch ) noexcept;
	[[nodiscard]] SIRChildProcessResult poll( bool *pbExited, uint32_t *pnExitCode ) noexcept;
	[[nodiscard]] SIRChildProcessResult wait( uint32_t *pnExitCode ) noexcept;
	[[nodiscard]] SIRChildProcessResult waitFor( uint32_t nMilliseconds, uint32_t *pnExitCode ) noexcept;
	[[nodiscard]] SIRChildProcessResult terminate( void ) noexcept;
	[[nodiscard]] SIRChildProcessResult close( void ) noexcept;
	bool isOpen( void ) const noexcept;
	uint32_t getProcessId( void ) const noexcept;

private:
#if SIR_PLATFORM_WIN32
	HANDLE m_hProcess;
	DWORD m_nProcessId;
#elif PlatformLinux
	pid_t m_nProcessId;
#else
#error "SIRChildProcess currently supports Windows and Linux only"
#endif
	uint32_t m_nExitCode;
	bool m_bExited;
};

#endif // __SIR_CHILD_PROCESS_H__
