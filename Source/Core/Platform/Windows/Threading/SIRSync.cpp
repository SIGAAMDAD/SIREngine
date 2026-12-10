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
#include <new>
#include <errno.h>

SIRMutex::SIRMutex( void ) noexcept
{
	InitializeSRWLock( &m_hMutex );
}

SIRMutex::~SIRMutex()
{
}

void SIRMutex::lock( void ) noexcept
{
	AcquireSRWLockExclusive( &m_hMutex );
}

bool SIRMutex::tryLock( void ) noexcept
{
	return TryAcquireSRWLockExclusive( &m_hMutex ) != FALSE;
}

void SIRMutex::unlock( void ) noexcept
{
	ReleaseSRWLockExclusive( &m_hMutex );
}

SIRRecursiveMutex::SIRRecursiveMutex( void ) noexcept
{
	InitializeCriticalSection( &m_hMutex );
}

SIRRecursiveMutex::~SIRRecursiveMutex()
{
	DeleteCriticalSection( &m_hMutex );
}

void SIRRecursiveMutex::lock( void ) noexcept
{
	EnterCriticalSection( &m_hMutex );
}

bool SIRRecursiveMutex::tryLock( void ) noexcept
{
	return TryEnterCriticalSection( &m_hMutex ) != FALSE;
}

void SIRRecursiveMutex::unlock( void ) noexcept
{
	LeaveCriticalSection( &m_hMutex );
}

SIRConditionVariable::SIRConditionVariable( void ) noexcept
{
	InitializeConditionVariable( &m_hCondVar );
}

SIRConditionVariable::~SIRConditionVariable()
{
}

void SIRConditionVariable::wait( SIRMutex& mutex ) noexcept
{
	const BOOL bResult = SleepConditionVariableSRW( &m_hCondVar, &mutex.m_hMutex, INFINITE, 0 );
	SIR_ASSERT( bResult != FALSE );
	static_cast<void>( bResult );
}

void SIRConditionVariable::notifyOne( void ) noexcept
{
	WakeConditionVariable( &m_hCondVar );
}

void SIRConditionVariable::notifyAll( void ) noexcept
{
	WakeAllConditionVariable( &m_hCondVar );
}
