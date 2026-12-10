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

#include <Core/Platform/Shared/Diagnostics/SIRPlatformStackWalk.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Windows.h>
#include <DbgHelp.h>

uint32_t SIRPlatformStackWalk::capture( SIRSpan<uintptr_t, uint32_t> frames, uint32_t nSkip ) noexcept
{
	if ( frames.empty() || frames.data() == nullptr || nSkip == UINT32_MAX ) {
		return 0;
	}
	// The native API has a 62-frame limit on pre-Vista systems.
	if ( nSkip >= 61 ) {
		return 0;
	}
	const uint32_t nCount = std::min( frames.size(), 61u - nSkip );
	return CaptureStackBackTrace( nSkip + 1, nCount, reinterpret_cast<void **>( frames.data() ), nullptr );
}

bool SIRPlatformStackWalk::resolve( uintptr_t nAddress, SIRResolvedStackFrame& frame ) noexcept
{
	static SIRMutex mutex;
	const SIRScopedLock<SIRMutex> guard( mutex );
	frame = {};
	frame.nProgramCounter = nAddress;
	const HANDLE hProcess = GetCurrentProcess();
	static const bool bInitialized = SymInitialize( GetCurrentProcess(), nullptr, TRUE ) != FALSE;
	if ( !bInitialized ) {
		return false;
	}
	frame.nModuleBase = static_cast<uintptr_t>( SymGetModuleBase64( hProcess, nAddress ) );
	if ( frame.nModuleBase == 0 ) {
		return false;
	}
	frame.nModuleOffset = nAddress - frame.nModuleBase;
	GetModuleFileNameA( reinterpret_cast<HMODULE>( frame.nModuleBase ), frame.szModule, sizeof( frame.szModule ) );
	alignas( SYMBOL_INFO ) unsigned char storage[sizeof( SYMBOL_INFO ) + 256]{};
	SYMBOL_INFO *pSymbol = reinterpret_cast<SYMBOL_INFO *>( storage );
	pSymbol->SizeOfStruct = sizeof( SYMBOL_INFO );
	pSymbol->MaxNameLen = 256;
	DWORD64 nDisplacement = 0;
	if ( SymFromAddr( hProcess, nAddress, &nDisplacement, pSymbol ) ) {
		const size_t nBytes = std::min( size_t( pSymbol->NameLen ), sizeof( frame.szSymbol ) - 1 );
		memcpy( frame.szSymbol, pSymbol->Name, nBytes );
	}
	IMAGEHLP_LINE64 line{};
	line.SizeOfStruct = sizeof( line );
	DWORD nLineDisplacement = 0;
	if ( SymGetLineFromAddr64( hProcess, nAddress, &nLineDisplacement, &line ) && line.FileName != nullptr ) {
		frame.nLine = line.LineNumber;
		const size_t nBytes = std::min( strlen( line.FileName ), sizeof( frame.szFile ) - 1 );
		memcpy( frame.szFile, line.FileName, nBytes );
	}
	return true;
}
