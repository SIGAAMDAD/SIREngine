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

#include <Core/Platform/Shared/Threading/SIRSync.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <Core/Platform/Shared/Memory/SIRVirtualMemory.h>
#include <Core/Platform/Shared/System/SIRPlatformTime.h>
#include <Core/Hardware/CPU/SIRCPUInfo.h>
#include <Core/Platform/Shared/Threading/SIRThread.h>

#include <assert.h>
#include <stdlib.h>
#include <pthread.h>
#include <errno.h>

SIRMutex::SIRMutex( void ) noexcept
{
	const int nResult = pthread_mutex_init( &m_hMutex, nullptr );
	if ( nResult != 0 ) {
		SIR_CHECK( false );
	}
	static_cast<void>( nResult );
}

SIRMutex::~SIRMutex()
{
	const int nResult = pthread_mutex_destroy( &m_hMutex );
	if ( nResult != 0 ) {
		SIR_CHECK( false );
	}
	static_cast<void>( nResult );
}

void SIRMutex::lock( void ) noexcept
{
	const int nResult = pthread_mutex_lock( &m_hMutex );
	if ( nResult != 0 ) {
		SIR_CHECK( false );
	}
	static_cast<void>( nResult );
}

bool SIRMutex::tryLock( void ) noexcept
{
	const int nResult = pthread_mutex_trylock( &m_hMutex );
	SIR_ASSERT( nResult == 0 || nResult == EBUSY );
	return nResult == 0;
}

void SIRMutex::unlock( void ) noexcept
{
	const int nResult = pthread_mutex_unlock( &m_hMutex );
	if ( nResult != 0 ) {
		SIR_CHECK( false );
	}
	static_cast<void>( nResult );
}

SIRRecursiveMutex::SIRRecursiveMutex( void ) noexcept
{
	pthread_mutexattr_t attributes;
	int nResult = pthread_mutexattr_init( &attributes );
	if ( nResult != 0 ) {
		SIR_CHECK( false );
	}
	nResult = pthread_mutexattr_settype( &attributes, PTHREAD_MUTEX_RECURSIVE );
	if ( nResult != 0 ) {
		SIR_CHECK( false );
	}
	nResult = pthread_mutex_init( &m_hMutex, &attributes );
	if ( nResult != 0 ) {
		SIR_CHECK( false );
	}
	nResult = pthread_mutexattr_destroy( &attributes );
	if ( nResult != 0 ) {
		SIR_CHECK( false );
	}
	static_cast<void>( nResult );
}

SIRRecursiveMutex::~SIRRecursiveMutex()
{
	const int nResult = pthread_mutex_destroy( &m_hMutex );
	if ( nResult != 0 ) {
		SIR_CHECK( false );
	}
	static_cast<void>( nResult );
}

void SIRRecursiveMutex::lock( void ) noexcept
{
	const int nResult = pthread_mutex_lock( &m_hMutex );
	if ( nResult != 0 ) {
		SIR_CHECK( false );
	}
	static_cast<void>( nResult );
}

bool SIRRecursiveMutex::tryLock( void ) noexcept
{
	const int nResult = pthread_mutex_trylock( &m_hMutex );
	SIR_ASSERT( nResult == 0 || nResult == EBUSY );
	return nResult == 0;
}

void SIRRecursiveMutex::unlock( void ) noexcept
{
	const int nResult = pthread_mutex_unlock( &m_hMutex );
	if ( nResult != 0 ) {
		SIR_CHECK( false );
	}
	static_cast<void>( nResult );
}

SIRConditionVariable::SIRConditionVariable( void ) noexcept
{
	const int nResult = pthread_cond_init( &m_hCondVar, nullptr );
	if ( nResult != 0 ) {
		SIR_CHECK( false );
	}
	static_cast<void>( nResult );
}

SIRConditionVariable::~SIRConditionVariable()
{
	const int nResult = pthread_cond_destroy( &m_hCondVar );
	if ( nResult != 0 ) {
		SIR_CHECK( false );
	}
	static_cast<void>( nResult );
}

void SIRConditionVariable::wait( SIRMutex& mutex ) noexcept
{
	const int nResult = pthread_cond_wait( &m_hCondVar, &mutex.m_hMutex );
	if ( nResult != 0 ) {
		SIR_CHECK( false );
	}
	static_cast<void>( nResult );
}

void SIRConditionVariable::notifyOne( void ) noexcept
{
	const int nResult = pthread_cond_signal( &m_hCondVar );
	if ( nResult != 0 ) {
		SIR_CHECK( false );
	}
	static_cast<void>( nResult );
}

void SIRConditionVariable::notifyAll( void ) noexcept
{
	const int nResult = pthread_cond_broadcast( &m_hCondVar );
	if ( nResult != 0 ) {
		SIR_CHECK( false );
	}
	static_cast<void>( nResult );
}
