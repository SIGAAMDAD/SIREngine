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

#include <Core/Diagnostics/Logging/SIRLogCategory.h>
#include <Core/Diagnostics/Logging/SIRLoggerSystem.h>
#include <Core/Platform/Shared/Diagnostics/SIRPlatformDebug.h>

static std::atomic<SIRLogCategoryBase *> g_pCategories{ nullptr };

SIRLogCategoryBase::SIRLogCategoryBase( SIRStringView name, SIRLogSeverity eDefault, SIRLogSeverity eMinimum ) noexcept
	: m_Name( name ),
	  m_Default( eDefault ),
	  m_Minimum( std::max( eMinimum, SIR_LOG_COMPILED_MINIMUM ) ),
	  m_Severity( m_Default ),
	  m_BootDefault( m_Default ),
	  m_LastEnabled( m_Default == SIRLogSeverity::LogOff ? SIRLogSeverity::LogTrace : m_Default )
{
	m_pNext = g_pCategories.load( std::memory_order_relaxed );
	while ( !g_pCategories.compare_exchange_weak( m_pNext, this, std::memory_order_release, std::memory_order_relaxed ) ) {
	}
}

SIRLogCategoryBase *SIRLogCategoryBase::first() noexcept
{
	return g_pCategories.load( std::memory_order_acquire );
}

bool SIRLogCategoryBase::setSeverity( SIRLogSeverity eSeverity ) noexcept
{
	if ( eSeverity > SIRLogSeverity::LogOff ) {
		return false;
	}
	getState()->m_Severity.store( eSeverity, std::memory_order_relaxed );
	if ( eSeverity != SIRLogSeverity::LogOff ) {
		getState()->m_LastEnabled.store( eSeverity, std::memory_order_relaxed );
	}
	return true;
}

bool SIRLogCategoryBase::setBootSeverity( SIRLogSeverity eSeverity ) noexcept
{
	if ( !setSeverity( eSeverity ) ) {
		return false;
	}
	getState()->m_BootDefault.store( eSeverity, std::memory_order_relaxed );
	return true;
}

void SIRLogCategoryBase::reset( void ) noexcept
{
	static_cast<void>( setSeverity( getState()->m_BootDefault.load( std::memory_order_relaxed ) ) );
	setBreakOnLog( false );
}

void SIRLogCategoryBase::enable( void ) noexcept
{
	static_cast<void>( setSeverity( getState()->m_LastEnabled.load( std::memory_order_relaxed ) ) );
}

void SIRLogCategoryBase::toggle( void ) noexcept
{
	if ( getState()->m_Severity.load( std::memory_order_relaxed ) == SIRLogSeverity::LogOff ) {
		enable();
	} else {
		static_cast<void>( setSeverity( SIRLogSeverity::LogOff ) );
	}
}

void SIRLogCategoryBase::postTrigger( void ) const noexcept
{
	if ( getState()->m_bBreakOnLog.exchange( false, std::memory_order_relaxed ) && SIRPlatformDebug::isDebuggerAttached() ) {
		SIRLoggerSystem::flushRegisteredThread();
		SIRPlatformDebug::breakIfAttached();
	}
}

SIR_DEFINE_LOG_CATEGORY( LogCore );
SIR_DEFINE_LOG_CATEGORY( LogMemory );
SIR_DEFINE_LOG_CATEGORY( LogAllocator );
SIR_DEFINE_LOG_CATEGORY( LogVFS );
SIR_DEFINE_LOG_CATEGORY( LogIO );
SIR_DEFINE_LOG_CATEGORY( LogPack );
SIR_DEFINE_LOG_CATEGORY( LogPlatform );
SIR_DEFINE_LOG_CATEGORY( LogHardware );
SIR_DEFINE_LOG_CATEGORY( LogWindow );
SIR_DEFINE_LOG_CATEGORY( LogInput );
SIR_DEFINE_LOG_CATEGORY( LogJobs );
SIR_DEFINE_LOG_CATEGORY( LogEvents );
SIR_DEFINE_LOG_CATEGORY( LogThread );
SIR_DEFINE_LOG_CATEGORY( LogConfig );
SIR_DEFINE_LOG_CATEGORY( LogSerialization );
SIR_DEFINE_LOG_CATEGORY( LogObjects );
SIR_DEFINE_LOG_CATEGORY( LogSystems );
SIR_DEFINE_LOG_CATEGORY( LogDiagnostics );
SIR_DEFINE_LOG_CATEGORY( LogCrash );
SIR_DEFINE_LOG_CATEGORY( LogProfiling );
