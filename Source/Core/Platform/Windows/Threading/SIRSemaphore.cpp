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

#include <Core/Platform/Shared/Threading/SIRSemaphore.h>

#include <limits.h>

SIRSemaphore::SIRSemaphore( void ) noexcept
	: m_hSemaphore( nullptr )
{
}

SIRSemaphore::~SIRSemaphore( void ) noexcept
{
	static_cast<void>( close() );
}

SIRSemaphoreResult SIRSemaphore::create( uint32_t nInitialCount ) noexcept
{
	if ( m_hSemaphore != nullptr || nInitialCount > INT32_MAX ) {
		return SIRSemaphoreResult::SemaphoreInvalidArgument;
	}
	HANDLE hSemaphore = CreateSemaphoreW( nullptr, static_cast<LONG>( nInitialCount ), LONG_MAX, nullptr );
	if ( hSemaphore == nullptr ) {
		return SIRSemaphoreResult::SemaphoreOsError;
	}
	m_hSemaphore = hSemaphore;
	return SIRSemaphoreResult::SemaphoreOk;
}

SIRSemaphoreResult SIRSemaphore::post( void ) noexcept
{
	if ( m_hSemaphore == nullptr ) {
		return SIRSemaphoreResult::SemaphoreClosed;
	}
	if ( ReleaseSemaphore( m_hSemaphore, 1, nullptr ) != FALSE ) {
		return SIRSemaphoreResult::SemaphoreOk;
	}
	return GetLastError() == ERROR_TOO_MANY_POSTS ? SIRSemaphoreResult::SemaphoreLimitReached : SIRSemaphoreResult::SemaphoreOsError;
}

SIRSemaphoreResult SIRSemaphore::wait( void ) noexcept
{
	if ( m_hSemaphore == nullptr ) {
		return SIRSemaphoreResult::SemaphoreClosed;
	}
	return WaitForSingleObject( m_hSemaphore, INFINITE ) == WAIT_OBJECT_0 ? SIRSemaphoreResult::SemaphoreOk : SIRSemaphoreResult::SemaphoreOsError;
}

SIRSemaphoreResult SIRSemaphore::tryWait( void ) noexcept
{
	if ( m_hSemaphore == nullptr ) {
		return SIRSemaphoreResult::SemaphoreClosed;
	}
	const DWORD nResult = WaitForSingleObject( m_hSemaphore, 0 );
	if ( nResult == WAIT_OBJECT_0 ) {
		return SIRSemaphoreResult::SemaphoreOk;
	}
	return nResult == WAIT_TIMEOUT ? SIRSemaphoreResult::SemaphoreWouldBlock : SIRSemaphoreResult::SemaphoreOsError;
}

SIRSemaphoreResult SIRSemaphore::waitFor( uint32_t nMilliseconds ) noexcept
{
	if ( m_hSemaphore == nullptr ) {
		return SIRSemaphoreResult::SemaphoreClosed;
	}
	if ( nMilliseconds == 0 ) {
		return tryWait();
	}
	const DWORD nTimeout = nMilliseconds == INFINITE ? INFINITE - 1 : static_cast<DWORD>( nMilliseconds );
	const DWORD nResult = WaitForSingleObject( m_hSemaphore, nTimeout );
	if ( nResult == WAIT_OBJECT_0 ) {
		return SIRSemaphoreResult::SemaphoreOk;
	}
	return nResult == WAIT_TIMEOUT ? SIRSemaphoreResult::SemaphoreTimedOut : SIRSemaphoreResult::SemaphoreOsError;
}

SIRSemaphoreResult SIRSemaphore::close( void ) noexcept
{
	if ( m_hSemaphore == nullptr ) {
		return SIRSemaphoreResult::SemaphoreOk;
	}
	if ( CloseHandle( m_hSemaphore ) == FALSE ) {
		return SIRSemaphoreResult::SemaphoreOsError;
	}
	m_hSemaphore = nullptr;
	return SIRSemaphoreResult::SemaphoreOk;
}

bool SIRSemaphore::isOpen( void ) const noexcept
{
	return m_hSemaphore != nullptr;
}

SIRSemaphoreResult SIRSemaphore::waitForNanoseconds( uint64_t nNanoseconds ) noexcept
{
	if ( !m_hSemaphore ) {
		return SIRSemaphoreResult::SemaphoreClosed;
	}
	if ( !nNanoseconds ) {
		return tryWait();
	}
	// One native timer per calling thread, created on its first timed wait.
	// Resolve the optional high-resolution entry point dynamically on older OSes.
	struct DeadlineTimer
	{
		HANDLE m_handle = nullptr;
		~DeadlineTimer( void ) noexcept
		{
			if ( m_handle ) {
				CloseHandle( m_handle );
			}
		}
	};
	static thread_local DeadlineTimer timer;
	if ( !timer.m_handle ) {
		using CreateTimerFunction = HANDLE ( WINAPI * )( LPSECURITY_ATTRIBUTES, LPCWSTR, DWORD, DWORD );
		static const CreateTimerFunction pCreateTimer = reinterpret_cast<CreateTimerFunction>( GetProcAddress( GetModuleHandleW( L"kernel32.dll" ), "CreateWaitableTimerExW" ) );
		timer.m_handle = pCreateTimer ? pCreateTimer( nullptr, nullptr, 2u, TIMER_ALL_ACCESS ) : nullptr;
		if ( !timer.m_handle ) {
			timer.m_handle = CreateWaitableTimerW( nullptr, FALSE, nullptr );
		}
		if ( !timer.m_handle ) {
			return SIRSemaphoreResult::SemaphoreOsError;
		}
	}
	const HANDLE hTimer = timer.m_handle;
	LARGE_INTEGER due{};
	due.QuadPart = -static_cast<LONGLONG>( nNanoseconds / 100 + ( nNanoseconds % 100 != 0 ) );
	if ( !SetWaitableTimer( hTimer, &due, 0, nullptr, nullptr, FALSE ) ) {
		return SIRSemaphoreResult::SemaphoreOsError;
	}
	const HANDLE handles[2] = { m_hSemaphore, hTimer };
	const DWORD nResult = WaitForMultipleObjects( 2, handles, FALSE, INFINITE );
	CancelWaitableTimer( hTimer );
	if ( nResult == WAIT_OBJECT_0 ) {
		return SIRSemaphoreResult::SemaphoreOk;
	}
	return nResult == WAIT_OBJECT_0 + 1 ? SIRSemaphoreResult::SemaphoreTimedOut : SIRSemaphoreResult::SemaphoreOsError;
}
