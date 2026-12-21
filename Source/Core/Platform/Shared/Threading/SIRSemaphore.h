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

#ifndef __SIR_SEMAPHORE_H__
#define __SIR_SEMAPHORE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <stdint.h>

#if SIR_PLATFORM_WIN32
#elif PlatformLinux
#include <semaphore.h>
#else
#error "SIRSemaphore currently supports Windows and Linux only"
#endif

enum class SIRSemaphoreResult : uint8_t
{
	SemaphoreOk = 0,
	SemaphoreWouldBlock = 1,
	SemaphoreTimedOut = 2,
	SemaphoreClosed = 3,
	SemaphoreLimitReached = 4,
	SemaphoreInvalidArgument = 5,
	SemaphoreOsError = 6
};

// Thread-shared, process-local counting semaphore.
// create()/close() are lifecycle operations and must not race with any wait
// or post call. All waiters must be finished before close() or destruction.
// A successful post() publishes one permit. A successful wait consumes one.
// No engine heap allocations; kernel state is owned by the OS backend.
class SIRSemaphore final
{
public:
	explicit SIRSemaphore( void ) noexcept;
	explicit SIRSemaphore( const SIRSemaphore& ) = delete;
	explicit SIRSemaphore( SIRSemaphore&& ) = delete;
	~SIRSemaphore() noexcept;

	SIRSemaphore& operator=( const SIRSemaphore& ) = delete;
	SIRSemaphore& operator=( SIRSemaphore&& ) = delete;

	[[nodiscard]] SIRSemaphoreResult create( uint32_t nInitialCount = 0 ) noexcept;
	[[nodiscard]] SIRSemaphoreResult post( void ) noexcept;
	[[nodiscard]] SIRSemaphoreResult wait( void ) noexcept;
	[[nodiscard]] SIRSemaphoreResult tryWait( void ) noexcept;
	[[nodiscard]] SIRSemaphoreResult waitFor( uint32_t nMilliseconds ) noexcept;
	// Interruptible relative deadline; zero is a nonblocking probe.
	[[nodiscard]] SIRSemaphoreResult waitForNanoseconds( uint64_t nNanoseconds ) noexcept;
	[[nodiscard]] SIRSemaphoreResult close( void ) noexcept;
	bool isOpen( void ) const noexcept;

private:
#if SIR_PLATFORM_WIN32
	HANDLE m_hSemaphore;
#elif PlatformLinux
	sem_t m_Semaphore;
	bool m_bOpen;
#else
#error "SIRSemaphore currently supports Windows and Linux only"
#endif
};

#endif // __SIR_SEMAPHORE_H__
