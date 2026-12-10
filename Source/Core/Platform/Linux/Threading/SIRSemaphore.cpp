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
	if ( !m_bOpen ) {
		return SIRSemaphoreResult::SemaphoreClosed;
	}
	if ( nMilliseconds == 0 ) {
		return tryWait();
	}
	struct timespec deadline{};
	if ( clock_gettime( CLOCK_REALTIME, &deadline ) != 0 ) {
		return SIRSemaphoreResult::SemaphoreOsError;
	}
	const uint64_t nNanoseconds = static_cast<uint64_t>( deadline.tv_nsec ) + ( static_cast<uint64_t>( nMilliseconds ) % 1000 ) * 1000000ULL;
	deadline.tv_sec += static_cast<time_t>( nMilliseconds / 1000 ) + static_cast<time_t>( nNanoseconds / 1000000000ULL );
	deadline.tv_nsec = static_cast<long>( nNanoseconds % 1000000000ULL );
	for ( ;; ) {
		if ( sem_timedwait( &m_Semaphore, &deadline ) == 0 ) {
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
