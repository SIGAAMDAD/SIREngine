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

#include <Core/Platform/Shared/Threading/SIRThread.h>
#include <Core/Diagnostics/Crash/SIRCrashHandler.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <pthread.h>
#include <stdlib.h>
#include <sys/syscall.h>
#include <unistd.h>

SIRThread::SIRThread( void ) noexcept
	: m_hThread{},
	  m_pFunction( nullptr ),
	  m_pUserData( nullptr ),
	  m_bAlive( false ),
	  m_bJoinable( false )
{
}

SIRThread::~SIRThread()
{
	if ( m_bJoinable && !join() ) {
		// Destroying the thread object from its own callback is invalid.
		SIR_CHECK( false );
	}
}

bool SIRThread::start( threadFunction_t pFunction, void *pUserData, size_t nStackBytes ) noexcept
{
	if ( m_bJoinable || pFunction == nullptr ) {
		return false;
	}
	m_pFunction = pFunction;
	m_pUserData = pUserData;
	m_bAlive.store( true, std::memory_order_release );
	pthread_attr_t attributes;
	if ( pthread_attr_init( &attributes ) != 0 ) {
		m_bAlive.store( false, std::memory_order_release );
		return false;
	}
	if ( nStackBytes && pthread_attr_setstacksize( &attributes, nStackBytes ) != 0 ) {
		pthread_attr_destroy( &attributes );
		m_bAlive.store( false, std::memory_order_release );
		return false;
	}
	const int nResult = pthread_create( &m_hThread, &attributes, &SIRThread::threadEntry, this );
	pthread_attr_destroy( &attributes );
	if ( nResult != 0 ) {
		m_bAlive.store( false, std::memory_order_release );
		return false;
	}
	m_bJoinable = true;
	return true;
}

bool SIRThread::join( void ) noexcept
{
	if ( !m_bJoinable ) {
		return true;
	}
	if ( pthread_equal( pthread_self(), m_hThread ) || pthread_join( m_hThread, nullptr ) != 0 ) {
		return false;
	}
	m_hThread = pthread_t{};
	m_bJoinable = false;
	m_pFunction = nullptr;
	m_pUserData = nullptr;
	return true;
}

bool SIRThread::isJoinable( void ) const noexcept
{
	return m_bJoinable;
}

bool SIRThread::isAlive( void ) const noexcept
{
	return m_bAlive.load( std::memory_order_acquire );
}

bool SIRThread::cancelSynchronousIo( void ) noexcept
{
	return false;
}

SIRThreadId SIRThread::currentThreadId( void ) noexcept
{
	return { static_cast<uint64_t>( syscall( SYS_gettid ) ) };
}

bool SIRThread::isCurrentThread( SIRThreadId hThread ) noexcept
{
	return hThread.nValue != 0 && currentThreadId().nValue == hThread.nValue;
}

void *SIRThread::threadEntry( void *pUserData )
{
	SIRThread *pThread = static_cast<SIRThread *>( pUserData );
	const bool bCrashRegistered = SIRCrashHandler::registerCurrentThread();
	pThread->m_pFunction( pThread->m_pUserData );
	if ( bCrashRegistered ) {
		SIRCrashHandler::unregisterCurrentThread();
	}
	pThread->m_bAlive.store( false, std::memory_order_release );
	return nullptr;
}
