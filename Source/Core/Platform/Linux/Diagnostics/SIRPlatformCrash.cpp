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
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>
#include <ucontext.h>
#include <sys/syscall.h>
#include <link.h>

static constexpr int SIR_CRASH_SIGNALS[] = { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT };
static struct sigaction g_szPrevious[sizeof( SIR_CRASH_SIGNALS ) / sizeof( int )]{};
static int g_nReportFd = -1;
static bool g_bCoreDump{};
static std::atomic_flag g_FaultClaim = ATOMIC_FLAG_INIT;
// Independent of the ordinary thread stack and the engine memory manager.
static constexpr size_t SIR_CRASH_SIGNAL_STACK_BYTES = 64u * 1024u;
alignas( 64 ) static thread_local uint8_t g_szCrashStack[SIR_CRASH_SIGNAL_STACK_BYTES]{};
static thread_local stack_t g_PreviousStack{};
static thread_local bool g_bStackInstalled{};
static SIRCrashContext g_FaultContext{}; // Dedicated pre-touched storage, owned only by fault winner.

static bool sirWriteCrashBytes( const void *pBytes, size_t nBytes ) noexcept
{
	if ( g_nReportFd < 0 ) {
		return false;
	}
	ssize_t nWritten;
	do {
		nWritten = write( g_nReportFd, pBytes, nBytes );
	} while ( nWritten < 0 && errno == EINTR );
	return nWritten == static_cast<ssize_t>( nBytes );
}

static void sirCrashSignal( int nSignal, siginfo_t *pInfo, void *pNative ) noexcept
{
	if ( g_FaultClaim.test_and_set( std::memory_order_relaxed ) ) {
		_exit( 128 + nSignal );
	}
	SIRCrashContext& r = g_FaultContext;
	r.eReason = SIRCrashReason::NativeCrash;
	r.nProcessId = static_cast<uint32_t>( getpid() );
	r.nThreadId = static_cast<uint64_t>( syscall( SYS_gettid ) );
	r.nNativeCode = static_cast<uint64_t>( nSignal );
	if ( pInfo != nullptr ) {
		r.nFaultAddress = reinterpret_cast<uintptr_t>( pInfo->si_addr );
	}
	const ucontext_t *pContext = static_cast<const ucontext_t *>( pNative );
	if ( pContext != nullptr ) {
#if defined( __x86_64__ )
		r.nProgramCounter = pContext->uc_mcontext.gregs[REG_RIP];
		r.nStackPointer = pContext->uc_mcontext.gregs[REG_RSP];
		for ( uint32_t i = 0; i < NGREG && i < 32; ++i ) {
			r.szRegisters[r.nRegisterCount++] = pContext->uc_mcontext.gregs[i];
		}
#elif defined( __i386__ )
		r.nProgramCounter = pContext->uc_mcontext.gregs[REG_EIP];
		r.nStackPointer = pContext->uc_mcontext.gregs[REG_ESP];
		for ( uint32_t i = 0; i < NGREG && i < 32; ++i ) {
			r.szRegisters[r.nRegisterCount++] = pContext->uc_mcontext.gregs[i];
		}
#elif defined( __aarch64__ )
		r.nProgramCounter = pContext->uc_mcontext.pc;
		r.nStackPointer = pContext->uc_mcontext.sp;
		for ( uint32_t i = 0; i < 31; ++i ) {
			r.szRegisters[r.nRegisterCount++] = pContext->uc_mcontext.regs[i];
		}
#elif defined( __arm__ )
		r.nProgramCounter = pContext->uc_mcontext.arm_pc;
		r.nStackPointer = pContext->uc_mcontext.arm_sp;
#endif
	}
	if ( r.nProgramCounter != 0 ) {
		r.szFrames[0] = r.nProgramCounter;
		r.nFrameCount = 1;
	}
	static_cast<void>( sirWriteCrashBytes( &r, sizeof( r ) ) );
	static constexpr char szNotice[] = "SIR: native fatal signal; raw crash context captured.\n";
	static_cast<void>( write( STDERR_FILENO, szNotice, sizeof( szNotice ) - 1 ) );
	if ( g_bCoreDump ) {
		struct sigaction action{};
		action.sa_handler = SIG_DFL;
		sigemptyset( &action.sa_mask );
		sigaction( nSignal, &action, nullptr );
		sigset_t signal;
		sigemptyset( &signal );
		sigaddset( &signal, nSignal );
		sigprocmask( SIG_UNBLOCK, &signal, nullptr );
		static_cast<void>( syscall( SYS_tgkill, getpid(), static_cast<pid_t>( r.nThreadId ), nSignal ) );
	}
	_exit( 128 + nSignal );
}

static int sirCrashModule( dl_phdr_info *pInfo, size_t, void * ) noexcept
{
	SIRCrashModuleRecord record{};
	record.header.nKind = 2;
	record.header.nBytes = sizeof( record );
	record.nBase = UINT64_MAX;
	for ( uint16_t i = 0; i < pInfo->dlpi_phnum; ++i ) {
		const ElfW( Phdr ) & phdr = pInfo->dlpi_phdr[i];
		if ( phdr.p_type == PT_LOAD ) {
			const uint64_t nStart = pInfo->dlpi_addr + phdr.p_vaddr;
			record.nBase = std::min( record.nBase, nStart );
			record.nEnd = std::max( record.nEnd, nStart + phdr.p_memsz );
		}
		if ( phdr.p_type != PT_NOTE || phdr.p_filesz < sizeof( ElfW( Nhdr ) ) ) {
			continue;
		}
		const uint8_t *pNote = reinterpret_cast<const uint8_t *>( pInfo->dlpi_addr + phdr.p_vaddr );
		size_t nRemaining = phdr.p_filesz;
		while ( nRemaining >= sizeof( ElfW( Nhdr ) ) ) {
			ElfW( Nhdr ) note{};
			memcpy( &note, pNote, sizeof( note ) );
			pNote += sizeof( note );
			nRemaining -= sizeof( note );
			const uint64_t nName = ( uint64_t( note.n_namesz ) + 3 ) & ~UINT64_C( 3 );
			const uint64_t nDesc = ( uint64_t( note.n_descsz ) + 3 ) & ~UINT64_C( 3 );
			if ( nName > nRemaining || nDesc > nRemaining - nName ) {
				break;
			}
			if ( note.n_type == NT_GNU_BUILD_ID && note.n_namesz == 4 && memcmp( pNote, "GNU", 4 ) == 0 ) {
				record.nBuildIdBytes = static_cast<uint8_t>( std::min( uint32_t( sizeof( record.szBuildId ) ), note.n_descsz ) );
				memcpy( record.szBuildId, pNote + nName, record.nBuildIdBytes );
				break;
			}
			pNote += nName + nDesc;
			nRemaining -= nName + nDesc;
		}
	}
	if ( record.nBase == UINT64_MAX ) {
		return 0;
	}
	if ( pInfo->dlpi_name != nullptr && pInfo->dlpi_name[0] != '\0' ) {
		strncpy( record.szPath, pInfo->dlpi_name, sizeof( record.szPath ) - 1 );
	} else {
		static_cast<void>( readlink( "/proc/self/exe", record.szPath, sizeof( record.szPath ) - 1 ) );
	}
	return sirWriteCrashBytes( &record, sizeof( record ) ) ? 0 : 1;
}

bool SIRPlatformCrash::install( const SIRCrashConfig& config ) noexcept
{
	if ( g_nReportFd >= 0 || SIR_CRASH_SIGNAL_STACK_BYTES < static_cast<size_t>( MINSIGSTKSZ ) ) {
		return false;
	}
	char szPath[SIR_FILESYSTEM_MAX_PATH_BYTES];
	if ( !SIRPlatformFileSystem::copyNativePath( config.ReportPath, szPath, sizeof( szPath ) ) ) {
		return false;
	}
	g_nReportFd = open( szPath, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND | O_CLOEXEC, 0600 );
	if ( g_nReportFd < 0 ) {
		return false;
	}
	g_bCoreDump = config.bGenerateCoreDump;
	g_FaultClaim.clear();
	g_FaultContext = {};
	g_FaultContext.header.nKind = 1;
	g_FaultContext.header.nBytes = sizeof( g_FaultContext );
#if defined( __x86_64__ )
	g_FaultContext.nArchitecture = 2;
#elif defined( __i386__ )
	g_FaultContext.nArchitecture = 1;
#elif defined( __aarch64__ )
	g_FaultContext.nArchitecture = 3;
#elif defined( __arm__ )
	g_FaultContext.nArchitecture = 4;
#endif
	memcpy(
		g_FaultContext.szBuild, config.BuildIdentity.getData(), std::min( size_t( config.BuildIdentity.getSize() ), sizeof( g_FaultContext.szBuild ) - 1 )
	);
	if ( dl_iterate_phdr( &sirCrashModule, nullptr ) != 0 ) {
		close( g_nReportFd );
		g_nReportFd = -1;
		return false;
	}
	struct sigaction action{};
	action.sa_sigaction = &sirCrashSignal;
	action.sa_flags = SA_SIGINFO | SA_ONSTACK;
	sigfillset( &action.sa_mask );
	uint32_t i = 0;
	for ( ; i < sizeof( SIR_CRASH_SIGNALS ) / sizeof( int ); ++i ) {
		if ( sigaction( SIR_CRASH_SIGNALS[i], &action, &g_szPrevious[i] ) != 0 ) {
			break;
		}
	}
	if ( i == sizeof( SIR_CRASH_SIGNALS ) / sizeof( int ) ) {
		return true;
	}
	while ( i != 0 ) {
		--i;
		sigaction( SIR_CRASH_SIGNALS[i], &g_szPrevious[i], nullptr );
	}
	close( g_nReportFd );
	g_nReportFd = -1;
	return false;
}

void SIRPlatformCrash::uninstall() noexcept
{
	if ( g_nReportFd < 0 ) {
		return;
	}
	for ( uint32_t i = 0; i < sizeof( SIR_CRASH_SIGNALS ) / sizeof( int ); ++i ) {
		sigaction( SIR_CRASH_SIGNALS[i], &g_szPrevious[i], nullptr );
	}
	close( g_nReportFd );
	g_nReportFd = -1;
}

bool SIRPlatformCrash::registerThread( void ) noexcept
{
	if ( g_bStackInstalled ) {
		return true;
	}
	if ( sizeof( g_szCrashStack ) < static_cast<size_t>( MINSIGSTKSZ ) ) {
		return false;
	}
	stack_t native{};
	native.ss_sp = g_szCrashStack;
	native.ss_size = sizeof( g_szCrashStack );
	g_bStackInstalled = sigaltstack( &native, &g_PreviousStack ) == 0;
	return g_bStackInstalled;
}

bool SIRPlatformCrash::unregisterThread( void ) noexcept
{
	if ( !g_bStackInstalled ) {
		return true;
	}
	if ( sigaltstack( &g_PreviousStack, nullptr ) != 0 ) {
		return false;
	}
	g_bStackInstalled = false;
	return true;
}

bool SIRPlatformCrash::writeContext( const SIRCrashContext& context ) noexcept
{
	return sirWriteCrashBytes( &context, sizeof( context ) );
}

void SIRPlatformCrash::writeDump() noexcept
{
} // OS core dumps are requested only from native fault path.
