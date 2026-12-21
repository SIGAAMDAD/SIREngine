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

#include <Core/Diagnostics/Debugging/SIRThreadWatchdog.h>
#include <Core/Diagnostics/Crash/SIRCrashHandler.h>
#include <Core/Diagnostics/Logging/SIRLogMacros.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>

SIRThreadWatchdog::SIRThreadWatchdog( const SIRThreadWatchdogConfig& config ) noexcept
	: m_Config( config ),
	  m_Slots( config.pAllocator )
{
}

SIRThreadWatchdog::~SIRThreadWatchdog() noexcept
{
	SIR_CHECK( shutdown() );
}

uint64_t SIRThreadWatchdog::now( void ) noexcept
{
	return static_cast<uint64_t>( std::chrono::duration_cast<std::chrono::milliseconds>( std::chrono::steady_clock::now().time_since_epoch() ).count() );
}

bool SIRThreadWatchdog::initialize( void ) noexcept
{
	if ( m_bRunning.load() || m_Config.nThreadCapacity == 0 || m_Config.nPollMilliseconds == 0 ) {
		return false;
	}
	if ( !m_Slots.initialize( m_Config.nThreadCapacity ) ) {
		return false;
	}

	m_bRunning.store( true );
	if ( m_Thread.start( &SIRThreadWatchdog::worker, this ) ) {
		return true;
	}

	m_bRunning.store( false );
	m_Slots.clear();
	return false;
}

bool SIRThreadWatchdog::shutdown( void ) noexcept
{
	m_bRunning.store( false );
	if ( !m_Thread.join() ) {
		return false;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	m_Slots.clear();
	return true;
}

SIRWatchdogHandle SIRThreadWatchdog::registerCurrentThread( uint32_t nTimeoutMilliseconds ) noexcept
{
	if ( nTimeoutMilliseconds == 0 ) {
		return {};
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bRunning.load() ) {
		return {};
	}
	const uint64_t nThreadId = SIRThread::currentThreadId().nValue;
	for ( uint32_t i = 0; i < m_Slots.size(); ++i ) {
		if ( m_Slots[i].nThreadId == nThreadId ) {
			return {};
		}
	}
	for ( uint32_t i = 0; i < m_Slots.size(); ++i ) {
		SIRSlot& r = m_Slots[i];
		if ( r.nThreadId != 0 ) {
			continue;
		}
		++r.nGeneration;
		if ( r.nGeneration == 0 ) {
			++r.nGeneration;
		}
		r.nThreadId = nThreadId;
		r.nTimeout = nTimeoutMilliseconds;
		r.nLastBeat = now();
		r.bReported = false;
		return { i, r.nGeneration };
	}
	return {};
}

bool SIRThreadWatchdog::heartbeat( SIRWatchdogHandle handle ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( handle.iSlot >= m_Slots.size() ) {
		return false;
	}
	SIRSlot& r = m_Slots[handle.iSlot];
	if ( r.nThreadId != SIRThread::currentThreadId().nValue || r.nGeneration != handle.nGeneration ) {
		return false;
	}
	r.nLastBeat = now();
	r.bReported = false;
	return true;
}

bool SIRThreadWatchdog::unregisterCurrentThread( SIRWatchdogHandle handle ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( handle.iSlot >= m_Slots.size() ) {
		return false;
	}
	SIRSlot& r = m_Slots[handle.iSlot];
	if ( r.nThreadId != SIRThread::currentThreadId().nValue || r.nGeneration != handle.nGeneration ) {
		return false;
	}
	r.nThreadId = 0;
	return true;
}

void SIRThreadWatchdog::worker( void *pContext ) noexcept
{
	static_cast<SIRThreadWatchdog *>( pContext )->run();
}

void SIRThreadWatchdog::run( void ) noexcept
{
	while ( m_bRunning.load() ) {
		for ( uint32_t i = 0; i < m_Slots.size(); ++i ) {
			uint64_t nThreadId = 0;
			uint64_t nElapsed = 0;
			{
				const SIRScopedLock<SIRMutex> guard( m_Mutex );
				SIRSlot& r = m_Slots[i];
				if ( r.nThreadId == 0 || r.bReported ) {
					continue;
				}
				nElapsed = now() - r.nLastBeat;
				if ( nElapsed < r.nTimeout ) {
					continue;
				}
				r.bReported = true;
				nThreadId = r.nThreadId;
			}
			static_cast<void>( SIRCrashHandler::reportIncident( SIRCrashReason::ThreadHang, "Thread heartbeat timed out", nThreadId ) );
			SIR_LOG_WARNING( LogDiagnostics, "Thread {} missed heartbeat for {} ms", nThreadId, nElapsed );
		}
		SIRThread::sleepThread( m_Config.nPollMilliseconds );
	}
}
