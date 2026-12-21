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

#include <Core/Diagnostics/Crash/SIRCrashHandler.h>
#include <Core/Diagnostics/SIREmergencyDiagnostics.h>
#include <Core/Diagnostics/Debugging/SIRDiagnosticBreadcrumbs.h>
#include <Core/Diagnostics/Backtrace/SIRBacktrace.h>
#include <Core/Platform/Shared/Diagnostics/SIRPlatformCrash.h>
#include <Core/Platform/Shared/SIRPlatformContext.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <Core/Platform/Shared/Threading/SIRThread.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>

static SIRMutex g_CrashMutex;
static std::atomic<bool> g_bCrashInstalled{};
// Registration count is protected by g_CrashMutex; it is not a capacity limit.
static uint64_t g_nRegisteredThreads{};
static thread_local bool g_bCrashThreadRegistered{};
static std::atomic<uint64_t> g_nCommitted{}, g_nBudget{};
static char g_szBuild[96]{};
static thread_local SIRCrashLogRecord g_RecentLogs[8]{};
static thread_local uint32_t g_iRecentLog{};
static thread_local uint32_t g_nRecentLogs{};

static void sirCopyCrashText( char *pOutput, size_t nCapacity, SIRStringView text ) noexcept
{
	const size_t nBytes = std::min( nCapacity - 1, size_t( text.getSize() ) );
	if ( nBytes != 0 ) {
		memcpy( pOutput, text.getData(), nBytes );
	}
	pOutput[nBytes] = '\0';
}

void SIRCrashHandler::recordLogFields( uint64_t nTimestampNs, uint32_t nCategory, uint8_t nSeverity, SIRStringView message ) noexcept
{
	if ( !g_bCrashInstalled.load( std::memory_order_relaxed ) ) {
		return;
	}
	SIRCrashLogRecord& r = g_RecentLogs[g_iRecentLog];
	r = {};
	r.nTimestampNs = nTimestampNs;
	r.nCategory = nCategory;
	r.nSeverity = nSeverity;
	sirCopyCrashText( r.szMessage, sizeof( r.szMessage ), message );
	g_iRecentLog = ( g_iRecentLog + 1 ) & 7u;
	if ( g_nRecentLogs < 8 ) {
		++g_nRecentLogs;
	}
}

static bool sirRegisterCrashThreadLocked( void ) noexcept
{
	if ( g_bCrashThreadRegistered ) {
		return true;
	}
	if ( !SIRPlatformCrash::registerThread() ) {
		return false;
	}
	g_bCrashThreadRegistered = true;
	++g_nRegisteredThreads;
	return true;
}

static bool sirUnregisterCrashThreadLocked( void ) noexcept
{
	if ( !g_bCrashThreadRegistered ) {
		return true;
	}
	if ( !SIRPlatformCrash::unregisterThread() ) {
		return false;
	}
	g_bCrashThreadRegistered = false;
	--g_nRegisteredThreads;
	return true;
}

bool SIRCrashHandler::initialize( const SIRCrashConfig& config ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( g_CrashMutex );
	if ( g_bCrashInstalled.load( std::memory_order_relaxed ) || config.BuildIdentity.isEmpty() ) {
		return false;
	}
	sirCopyCrashText( g_szBuild, sizeof( g_szBuild ), config.BuildIdentity );
	if ( !SIRPlatformCrash::install( config ) ) {
		return false;
	}
	if ( !sirRegisterCrashThreadLocked() ) {
		SIRPlatformCrash::uninstall();
		return false;
	}
	g_bCrashInstalled.store( true, std::memory_order_release );
	static constexpr SIRThread::LifecycleHooks HOOKS{ &SIRCrashHandler::registerCurrentThread, &SIRCrashHandler::unregisterCurrentThread };
	SIRThread::s_pLifecycleHooks.store( &HOOKS, std::memory_order_release );
	return true;
}

bool SIRCrashHandler::registerCurrentThread() noexcept
{
	if ( !g_bCrashInstalled.load( std::memory_order_acquire ) ) {
		return false;
	}
	const SIRScopedLock<SIRMutex> guard( g_CrashMutex );
	return g_bCrashInstalled.load( std::memory_order_relaxed ) && sirRegisterCrashThreadLocked();
}

void SIRCrashHandler::unregisterCurrentThread() noexcept
{
	if ( !g_bCrashThreadRegistered ) {
		return;
	}
	const SIRScopedLock<SIRMutex> guard( g_CrashMutex );
	static_cast<void>( sirUnregisterCrashThreadLocked() );
}

bool SIRCrashHandler::shutdown() noexcept
{
	const SIRScopedLock<SIRMutex> guard( g_CrashMutex );
	if ( !g_bCrashInstalled.load( std::memory_order_relaxed ) ) {
		return true;
	}
	if ( g_nRegisteredThreads > ( g_bCrashThreadRegistered ? 1u : 0u ) ) {
		return false;
	}
	if ( !sirUnregisterCrashThreadLocked() ) {
		return false;
	}
	SIRThread::s_pLifecycleHooks.store( nullptr, std::memory_order_release );
	g_bCrashInstalled.store( false, std::memory_order_release );
	SIRPlatformCrash::uninstall();
	return true;
}

void SIRCrashHandler::setMemorySnapshot( uint64_t nCommitted, uint64_t nBudget ) noexcept
{
	g_nCommitted.store( nCommitted, std::memory_order_relaxed );
	g_nBudget.store( nBudget, std::memory_order_relaxed );
}

static void sirInitCrashContext( SIRCrashContext& context ) noexcept
{
	context.header.nKind = 1;
	context.header.nBytes = sizeof( context );
#if defined( __x86_64__ ) || defined( _M_X64 )
	context.nArchitecture = 2;
#elif defined( __i386__ ) || defined( _M_IX86 )
	context.nArchitecture = 1;
#elif defined( __aarch64__ ) || defined( _M_ARM64 )
	context.nArchitecture = 3;
#elif defined( __arm__ ) || defined( _M_ARM )
	context.nArchitecture = 4;
#endif
	context.nCommittedBytes = g_nCommitted.load( std::memory_order_relaxed );
	context.nBudgetBytes = g_nBudget.load( std::memory_order_relaxed );
	memcpy( context.szBuild, g_szBuild, sizeof( context.szBuild ) );
	context.nBreadcrumbCount = SIRDiagnosticBreadcrumbs::capture( SIRSpan<SIRCrashBreadcrumb, uint32_t>( context.szBreadcrumbs, 32 ) );
	context.nRecentLogCount = g_nRecentLogs;
	for ( uint32_t i = 0; i < g_nRecentLogs; ++i ) {
		context.szRecentLogs[i] = g_RecentLogs[( g_iRecentLog + 8 - g_nRecentLogs + i ) & 7u];
	}
}

void SIRCrashHandler::report( const SIREmergencyRecord& record ) noexcept
{
	if ( !g_bCrashInstalled.load( std::memory_order_acquire ) ) {
		return;
	}
	SIRCrashContext context{};
	sirInitCrashContext( context );
	context.bContinuable = record.eSeverity == SIREmergencySeverity::EmergencyEnsure;
	context.eReason = context.bContinuable
						  ? SIRCrashReason::Ensure
						  : ( record.eSeverity == SIREmergencySeverity::EmergencyFatalLog ? SIRCrashReason::FatalError : SIRCrashReason::Assertion );
	context.nProcessId = record.nProcessId;
	context.nThreadId = record.nThreadId;
	context.nLine = record.nLine;
	context.nProgramCounter = record.nReturnAddress;
	context.nFrameCount = std::min( record.nFrameCount, 48u );
	for ( uint32_t i = 0; i < context.nFrameCount; ++i ) {
		context.szFrames[i] = record.szFrames[i];
	}
	memcpy( context.szFile, record.szFile, sizeof( context.szFile ) );
	memcpy( context.szFunction, record.szFunction, sizeof( context.szFunction ) );
	memcpy( context.szExpression, record.szExpression, sizeof( context.szExpression ) );
	memcpy( context.szMessage, record.szMessage, sizeof( context.szMessage ) );
	static_cast<void>( SIRPlatformCrash::writeContext( context ) );
	if ( !context.bContinuable ) {
		SIRPlatformCrash::writeDump();
	}
}

bool SIRCrashHandler::reportIncident( SIRCrashReason eReason, SIRStringView message, uint64_t nThreadId ) noexcept
{
	if ( !g_bCrashInstalled.load( std::memory_order_acquire ) ) {
		return false;
	}
	SIRCrashContext context{};
	sirInitCrashContext( context );
	context.bContinuable = true;
	context.eReason = eReason;
	SIRPlatformContextData native{};
	if ( SIRPlatformContext::capture( &native ) ) {
		context.nProcessId = native.nProcessId;
		context.nThreadId = nThreadId != 0 ? nThreadId : native.nThreadId;
	}
	// A watchdog cannot claim its own call stack belongs to the stalled thread.
	if ( nThreadId == 0 || nThreadId == native.nThreadId ) {
		uintptr_t frames[48]{};
		context.nFrameCount = SIRBacktrace::capture( SIRSpan<uintptr_t, uint32_t>( frames, 48 ), 1 );
		for ( uint32_t i = 0; i < context.nFrameCount; ++i ) {
			context.szFrames[i] = frames[i];
		}
	} else {
		context.nBreadcrumbCount = 0;
		context.nRecentLogCount = 0;
	}
	sirCopyCrashText( context.szMessage, sizeof( context.szMessage ), message );
	return SIRPlatformCrash::writeContext( context );
}
