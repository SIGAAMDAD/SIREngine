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
#include <limits>
#if defined(__GLIBC__) && defined(_GNU_SOURCE)
#if __GLIBC_PREREQ(2, 30)
#define SIR_SEMAPHORE_MONOTONIC 1
#endif
#endif

#include <errno.h>
#include <semaphore.h>
#include <limits.h>
#include <time.h>

SIRSemaphore::SIRSemaphore( void ) noexcept
	: m_Semaphore{},
	  m_bOpen( false )
{
}

SIRSemaphore::~SIRSemaphore( void ) noexcept
{
	static_cast<void>( close() );
}

SIRSemaphoreResult SIRSemaphore::create( uint32_t nInitialCount ) noexcept
{
	if ( m_bOpen || nInitialCount > INT32_MAX ) {
		return SIRSemaphoreResult::SemaphoreInvalidArgument;
	}
#if defined( SEM_VALUE_MAX )
	if ( nInitialCount > SEM_VALUE_MAX ) {
		return SIRSemaphoreResult::SemaphoreInvalidArgument;
	}
#endif
	if ( sem_init( &m_Semaphore, 0, nInitialCount ) != 0 ) {
		return SIRSemaphoreResult::SemaphoreOsError;
	}
	m_bOpen = true;
	return SIRSemaphoreResult::SemaphoreOk;
}

SIRSemaphoreResult SIRSemaphore::post( void ) noexcept
{
	if ( !m_bOpen ) {
		return SIRSemaphoreResult::SemaphoreClosed;
	}
	if ( sem_post( &m_Semaphore ) == 0 ) {
		return SIRSemaphoreResult::SemaphoreOk;
	}
	return errno == EOVERFLOW ? SIRSemaphoreResult::SemaphoreLimitReached : SIRSemaphoreResult::SemaphoreOsError;
}

SIRSemaphoreResult SIRSemaphore::wait( void ) noexcept
{
	if ( !m_bOpen ) {
		return SIRSemaphoreResult::SemaphoreClosed;
	}
	for ( ;; ) {
		if ( sem_wait( &m_Semaphore ) == 0 ) {
			return SIRSemaphoreResult::SemaphoreOk;
		}
		if ( errno != EINTR ) {
			return SIRSemaphoreResult::SemaphoreOsError;
		}
	}
}

SIRSemaphoreResult SIRSemaphore::tryWait( void ) noexcept
{
	if ( !m_bOpen ) {
		return SIRSemaphoreResult::SemaphoreClosed;
	}
	for ( ;; ) {
		if ( sem_trywait( &m_Semaphore ) == 0 ) {
			return SIRSemaphoreResult::SemaphoreOk;
		}
		if ( errno == EAGAIN ) {
			return SIRSemaphoreResult::SemaphoreWouldBlock;
		}
		if ( errno != EINTR ) {
			return SIRSemaphoreResult::SemaphoreOsError;
		}
	}
}

SIRSemaphoreResult SIRSemaphore::waitFor( uint32_t nMilliseconds ) noexcept
{
	return waitForNanoseconds( uint64_t( nMilliseconds ) * 1000000ULL );
}

SIRSemaphoreResult SIRSemaphore::waitForNanoseconds( uint64_t nNanoseconds ) noexcept
{
	if ( !m_bOpen ) {
		return SIRSemaphoreResult::SemaphoreClosed;
	}
	if ( !nNanoseconds ) {
		return tryWait();
	}
	struct timespec deadline{};
#if defined(SIR_SEMAPHORE_MONOTONIC)
	constexpr clockid_t CLOCK_ID = CLOCK_MONOTONIC;
#else
	constexpr clockid_t CLOCK_ID = CLOCK_REALTIME;
#endif
	if ( clock_gettime( CLOCK_ID, &deadline ) != 0 ) {
		return SIRSemaphoreResult::SemaphoreOsError;
	}
	const uint64_t nTail = uint64_t( deadline.tv_nsec ) + nNanoseconds % 1000000000ULL;
	const uint64_t nSeconds = nNanoseconds / 1000000000ULL + nTail / 1000000000ULL;
	if ( nSeconds > uint64_t( std::numeric_limits<time_t>::max() ) - uint64_t( deadline.tv_sec ) ) {
		return SIRSemaphoreResult::SemaphoreInvalidArgument;
	}
	deadline.tv_sec += static_cast<time_t>( nSeconds );
	deadline.tv_nsec = static_cast<long>( nTail % 1000000000ULL );
	for ( ;; ) {
#if defined(SIR_SEMAPHORE_MONOTONIC)
		const int nResult = sem_clockwait( &m_Semaphore, CLOCK_ID, &deadline );
#else
		const int nResult = sem_timedwait( &m_Semaphore, &deadline );
#endif
		if ( nResult == 0 ) {
			return SIRSemaphoreResult::SemaphoreOk;
		}
		if ( errno == ETIMEDOUT ) {
			return SIRSemaphoreResult::SemaphoreTimedOut;
		}
		if ( errno != EINTR ) {
			return SIRSemaphoreResult::SemaphoreOsError;
		}
	}
}

SIRSemaphoreResult SIRSemaphore::close( void ) noexcept
{
	if ( !m_bOpen ) {
		return SIRSemaphoreResult::SemaphoreOk;
	}
	if ( sem_destroy( &m_Semaphore ) != 0 ) {
		return SIRSemaphoreResult::SemaphoreOsError;
	}
	m_bOpen = false;
	return SIRSemaphoreResult::SemaphoreOk;
}

bool SIRSemaphore::isOpen( void ) const noexcept
{
	return m_bOpen;
}
