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
#include <dlfcn.h>
#include <unwind.h>

struct SIRUnwindCursor
{
	SIRSpan<uintptr_t, uint32_t> frames;
	uint32_t nSkip;
	uint32_t nCount;
};

static _Unwind_Reason_Code sirUnwindFrame( _Unwind_Context *pContext, void *pData ) noexcept
{
	SIRUnwindCursor& r = *static_cast<SIRUnwindCursor *>( pData );
	const uintptr_t nPC = _Unwind_GetIP( pContext );
	if ( nPC == 0 ) {
		return _URC_END_OF_STACK;
	}
	if ( r.nSkip != 0 ) {
		--r.nSkip;
		return _URC_NO_REASON;
	}
	if ( r.nCount == r.frames.size() ) {
		return _URC_END_OF_STACK;
	}
	r.frames.data()[r.nCount++] = nPC;
	return r.nCount == r.frames.size() ? _URC_END_OF_STACK : _URC_NO_REASON;
}

uint32_t SIRPlatformStackWalk::capture( SIRSpan<uintptr_t, uint32_t> frames, uint32_t nSkip ) noexcept
{
	if ( frames.empty() || frames.data() == nullptr || nSkip == UINT32_MAX ) {
		return 0;
	}
	SIRUnwindCursor cursor{ frames, nSkip + 1, 0 };
	_Unwind_Backtrace( &sirUnwindFrame, &cursor );
	return cursor.nCount;
}

static void sirCopySymbol( char *pOutput, size_t nCapacity, const char *pText ) noexcept
{
	if ( pText == nullptr ) {
		return;
	}
	size_t i = 0;
	while ( i + 1 < nCapacity && pText[i] != '\0' ) {
		pOutput[i] = pText[i];
		++i;
	}
	pOutput[i] = '\0';
}

bool SIRPlatformStackWalk::resolve( uintptr_t nAddress, SIRResolvedStackFrame& frame ) noexcept
{
	frame = {};
	frame.nProgramCounter = nAddress;
	Dl_info info{};
	if ( dladdr( reinterpret_cast<const void *>( nAddress ), &info ) == 0 ) {
		return false;
	}
	frame.nModuleBase = reinterpret_cast<uintptr_t>( info.dli_fbase );
	frame.nModuleOffset = nAddress - frame.nModuleBase;
	sirCopySymbol( frame.szModule, sizeof( frame.szModule ), info.dli_fname );
	sirCopySymbol( frame.szSymbol, sizeof( frame.szSymbol ), info.dli_sname );
	return true;
}
