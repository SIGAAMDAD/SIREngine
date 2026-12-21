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

#include <Core/Platform/Shared/Diagnostics/SIRPlatformCrash.h>
#include <Core/Platform/Shared/Files/SIRPlatformFileSystem.h>
#include <Windows.h>
#include <DbgHelp.h>
#include <Psapi.h>

static HANDLE g_hReport = INVALID_HANDLE_VALUE;
static HANDLE g_hDump = INVALID_HANDLE_VALUE;
static LPTOP_LEVEL_EXCEPTION_FILTER g_pPrevious{};
static std::atomic_flag g_FaultClaim = ATOMIC_FLAG_INIT;
static SIRCrashContext g_FaultContext{};

static bool sirWriteCrashBytes( const void *pData, DWORD nBytes ) noexcept
{
	DWORD nWritten = 0;
	return g_hReport != INVALID_HANDLE_VALUE && WriteFile( g_hReport, pData, nBytes, &nWritten, nullptr ) && nWritten == nBytes;
}

static void sirWriteMiniDump( EXCEPTION_POINTERS *pException ) noexcept
{
	if ( g_hDump == INVALID_HANDLE_VALUE ) {
		return;
	}
	MINIDUMP_EXCEPTION_INFORMATION info{};
	info.ThreadId = GetCurrentThreadId();
	info.ExceptionPointers = pException;
	static_cast<void>(
		MiniDumpWriteDump( GetCurrentProcess(), GetCurrentProcessId(), g_hDump, MiniDumpNormal, pException != nullptr ? &info : nullptr, nullptr, nullptr )
	);
}

static LONG WINAPI sirCrashFilter( EXCEPTION_POINTERS *pException ) noexcept
{
	if ( g_FaultClaim.test_and_set( std::memory_order_relaxed ) ) {
		TerminateProcess( GetCurrentProcess(), 134 );
		return EXCEPTION_EXECUTE_HANDLER;
	}
	SIRCrashContext& r = g_FaultContext;
	r.eReason = SIRCrashReason::NativeCrash;
	r.nProcessId = GetCurrentProcessId();
	r.nThreadId = GetCurrentThreadId();
	if ( pException != nullptr && pException->ExceptionRecord != nullptr ) {
		const EXCEPTION_RECORD& e = *pException->ExceptionRecord;
		r.nNativeCode = e.ExceptionCode;
		r.nFaultAddress = reinterpret_cast<uintptr_t>( e.ExceptionAddress );
		if ( e.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && e.NumberParameters >= 2 ) {
			r.nFaultAddress = e.ExceptionInformation[1];
		}
	}
	if ( pException != nullptr && pException->ContextRecord != nullptr ) {
		const CONTEXT& context = *pException->ContextRecord;
#if defined( _M_X64 ) || defined( __x86_64__ )
		r.nProgramCounter = context.Rip;
		r.nStackPointer = context.Rsp;
		const uint64_t registers[] = {
			context.Rax,
			context.Rbx,
			context.Rcx,
			context.Rdx,
			context.Rsi,
			context.Rdi,
			context.Rbp,
			context.Rsp,
			context.R8,
			context.R9,
			context.R10,
			context.R11,
			context.R12,
			context.R13,
			context.R14,
			context.R15,
			context.Rip,
			context.EFlags
		};
#elif defined( _M_IX86 ) || defined( __i386__ )
		r.nProgramCounter = context.Eip;
		r.nStackPointer = context.Esp;
		const uint64_t registers[] =
			{ context.Eax, context.Ebx, context.Ecx, context.Edx, context.Esi, context.Edi, context.Ebp, context.Esp, context.Eip, context.EFlags };
#elif defined( _M_ARM64 )
		r.nProgramCounter = context.Pc;
		r.nStackPointer = context.Sp;
		const uint64_t registers[] =
			{ context.X0, context.X1, context.X2, context.X3, context.X4, context.X5, context.X6, context.X7, context.Fp, context.Lr, context.Sp, context.Pc };
#else
		const uint64_t registers[] = { 0 };
#endif
		r.nRegisterCount = static_cast<uint32_t>( sizeof( registers ) / sizeof( registers[0] ) );
		memcpy( r.szRegisters, registers, sizeof( registers ) );
	}
	if ( r.nProgramCounter != 0 ) {
		r.szFrames[0] = r.nProgramCounter;
		r.nFrameCount = 1;
	}
	static_cast<void>( sirWriteCrashBytes( &r, sizeof( r ) ) );
	sirWriteMiniDump( pException );
	return EXCEPTION_EXECUTE_HANDLER;
}

bool SIRPlatformCrash::install( const SIRCrashConfig& config ) noexcept
{
	char szPath[SIR_FILESYSTEM_MAX_PATH_BYTES];
	if ( g_hReport != INVALID_HANDLE_VALUE || !SIRPlatformFileSystem::copyNativePath( config.ReportPath, szPath, sizeof( szPath ) ) ) {
		return false;
	}
	g_hReport = CreateFileA( szPath, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr );
	if ( g_hReport == INVALID_HANDLE_VALUE ) {
		return false;
	}
	if ( !config.DumpPath.isEmpty() ) {
		if ( !SIRPlatformFileSystem::copyNativePath( config.DumpPath, szPath, sizeof( szPath ) ) ) {
			uninstall();
			return false;
		}
		g_hDump = CreateFileA( szPath, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr );
		if ( g_hDump == INVALID_HANDLE_VALUE ) {
			uninstall();
			return false;
		}
	}
	g_FaultClaim.clear();
	g_FaultContext = {};
	g_FaultContext.header.nKind = 1;
	g_FaultContext.header.nBytes = sizeof( g_FaultContext );
#if defined( _M_X64 ) || defined( __x86_64__ )
	g_FaultContext.nArchitecture = 2;
#elif defined( _M_IX86 ) || defined( __i386__ )
	g_FaultContext.nArchitecture = 1;
#elif defined( _M_ARM64 )
	g_FaultContext.nArchitecture = 3;
#endif
	memcpy(
		g_FaultContext.szBuild,
		config.BuildIdentity.getData(),
		std::min( size_t( config.BuildIdentity.getSize() ), sizeof( g_FaultContext.szBuild ) - 1 )
	);
	// Enumerate modules at startup, never while the process is crashing.
	HMODULE modules[256];
	DWORD nNeeded = 0;
	if ( EnumProcessModules( GetCurrentProcess(), modules, sizeof( modules ), &nNeeded ) ) {
		const uint32_t nCount = std::min( nNeeded / static_cast<DWORD>( sizeof( HMODULE ) ), static_cast<DWORD>( 256 ) );
		for ( uint32_t i = 0; i < nCount; ++i ) {
			MODULEINFO info{};
			if ( !GetModuleInformation( GetCurrentProcess(), modules[i], &info, sizeof( info ) ) ) {
				continue;
			}
			SIRCrashModuleRecord record{};
			record.header.nKind = 2;
			record.header.nBytes = sizeof( record );
			record.nBase = reinterpret_cast<uintptr_t>( info.lpBaseOfDll );
			record.nEnd = record.nBase + info.SizeOfImage;
			GetModuleFileNameA( modules[i], record.szPath, sizeof( record.szPath ) );
			static_cast<void>( sirWriteCrashBytes( &record, sizeof( record ) ) );
		}
	}
	g_pPrevious = SetUnhandledExceptionFilter( &sirCrashFilter );
	return true;
}

void SIRPlatformCrash::uninstall() noexcept
{
	if ( g_hReport != INVALID_HANDLE_VALUE ) {
		SetUnhandledExceptionFilter( g_pPrevious );
		CloseHandle( g_hReport );
		g_hReport = INVALID_HANDLE_VALUE;
	}
	if ( g_hDump != INVALID_HANDLE_VALUE ) {
		CloseHandle( g_hDump );
		g_hDump = INVALID_HANDLE_VALUE;
	}
}

bool SIRPlatformCrash::registerThread( void ) noexcept
{
	// Resolve the API dynamically to avoid a new mandatory import on legacy Windows.
	using SIRSetThreadStackGuaranteeFn = BOOL( WINAPI * )( PULONG );
	const HMODULE hKernel = GetModuleHandleA( "kernel32.dll" );
	if ( hKernel == nullptr ) {
		return false;
	}
	const SIRSetThreadStackGuaranteeFn pSetGuarantee = reinterpret_cast<SIRSetThreadStackGuaranteeFn>( GetProcAddress( hKernel, "SetThreadStackGuarantee" ) );
	if ( pSetGuarantee == nullptr ) {
		// Legacy Windows retains ordinary exception capture without an extended stack guarantee.
		return true;
	}
	static constexpr ULONG SIR_CRASH_STACK_GUARANTEE_BYTES = 64u * 1024u;
	ULONG nGuarantee = 0;
	if ( !pSetGuarantee( &nGuarantee ) ) {
		return false;
	}
	if ( nGuarantee >= SIR_CRASH_STACK_GUARANTEE_BYTES ) {
		return true;
	}
	nGuarantee = SIR_CRASH_STACK_GUARANTEE_BYTES;
	return pSetGuarantee( &nGuarantee ) != FALSE;
}

bool SIRPlatformCrash::unregisterThread( void ) noexcept
{
	// Windows does not allow reducing a stack guarantee. It expires with the thread.
	return true;
}

bool SIRPlatformCrash::writeContext( const SIRCrashContext& context ) noexcept
{
	return sirWriteCrashBytes( &context, sizeof( context ) );
}

void SIRPlatformCrash::writeDump() noexcept
{
	sirWriteMiniDump( nullptr );
}
