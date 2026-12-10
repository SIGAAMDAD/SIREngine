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

#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif

#include <Core/Platform/Shared/Threading/SIRPlatformThreadControl.h>

#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

static SIRThreadControlResult sirThreadResultFromErrno( int nError ) noexcept
{
	if ( nError == 0 ) {
		return SIRThreadControlResult::ThreadControlOk;
	}
	if ( nError == EPERM || nError == EACCES ) {
		return SIRThreadControlResult::ThreadControlAccessDenied;
	}
	return nError == EINVAL ? SIRThreadControlResult::ThreadControlInvalidArgument : SIRThreadControlResult::ThreadControlOsError;
}

uint64_t SIRPlatformThreadControl::getCurrentThreadId( void ) noexcept
{
	return static_cast<uint64_t>( syscall( SYS_gettid ) );
}

SIRThreadControlResult SIRPlatformThreadControl::setCurrentName( const char *pszName ) noexcept
{
	if ( pszName == nullptr || pszName[0] == '\0' ) {
		return SIRThreadControlResult::ThreadControlInvalidArgument;
	}
	if ( strlen( pszName ) > 15 ) {
		return SIRThreadControlResult::ThreadControlUnsupported;
	}
	return sirThreadResultFromErrno( pthread_setname_np( pthread_self(), pszName ) );
}

SIRThreadControlResult SIRPlatformThreadControl::getCurrentName( char *pszName, uint32_t nCapacity ) noexcept
{
	if ( pszName == nullptr || nCapacity < 16 ) {
		return SIRThreadControlResult::ThreadControlInvalidArgument;
	}
	return sirThreadResultFromErrno( pthread_getname_np( pthread_self(), pszName, nCapacity ) );
}

SIRThreadControlResult SIRPlatformThreadControl::setCurrentAffinity( const SIRThreadAffinity& rAffinity ) noexcept
{
	if ( rAffinity.nMask == 0 ) {
		return SIRThreadControlResult::ThreadControlInvalidArgument;
	}
	if ( rAffinity.nGroup != 0 ) {
		return SIRThreadControlResult::ThreadControlUnsupported;
	}
	cpu_set_t cpus;
	CPU_ZERO( &cpus );
	for ( uint32_t i = 0; i < 64; ++i ) {
		if ( ( rAffinity.nMask & ( 1ULL << i ) ) != 0 ) {
			CPU_SET( i, &cpus );
		}
	}
	return sirThreadResultFromErrno( pthread_setaffinity_np( pthread_self(), sizeof( cpus ), &cpus ) );
}

SIRThreadControlResult SIRPlatformThreadControl::getCurrentAffinity( SIRThreadAffinity *pAffinity ) noexcept
{
	if ( pAffinity == nullptr ) {
		return SIRThreadControlResult::ThreadControlInvalidArgument;
	}
	cpu_set_t cpus;
	CPU_ZERO( &cpus );
	const int nResult = pthread_getaffinity_np( pthread_self(), sizeof( cpus ), &cpus );
	if ( nResult != 0 ) {
		return sirThreadResultFromErrno( nResult );
	}
	for ( uint32_t i = 64; i < static_cast<uint32_t>( CPU_SETSIZE ); ++i ) {
		if ( CPU_ISSET( i, &cpus ) ) {
			return SIRThreadControlResult::ThreadControlUnsupported;
		}
	}
	SIRThreadAffinity affinity{};
	for ( uint32_t i = 0; i < 64; ++i ) {
		if ( CPU_ISSET( i, &cpus ) ) {
			affinity.nMask |= 1ULL << i;
		}
	}
	affinity.nGroup = 0;
	*pAffinity = affinity;
	return SIRThreadControlResult::ThreadControlOk;
}

SIRThreadControlResult SIRPlatformThreadControl::setCurrentPriority( SIRThreadPriority ePriority ) noexcept
{
	int nNice = 0;
	switch ( ePriority ) {
	case SIRThreadPriority::ThreadPriorityBackground:
		nNice = 10;
		break;
	case SIRThreadPriority::ThreadPriorityNormal:
		nNice = 0;
		break;
	case SIRThreadPriority::ThreadPriorityHigh:
		nNice = -5;
		break;
	default:
		return SIRThreadControlResult::ThreadControlInvalidArgument;
	}
	const id_t nThreadId = static_cast<id_t>( syscall( SYS_gettid ) );
	return setpriority( PRIO_PROCESS, nThreadId, nNice ) == 0 ? SIRThreadControlResult::ThreadControlOk : sirThreadResultFromErrno( errno );
}
