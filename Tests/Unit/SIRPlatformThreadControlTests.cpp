/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include <Core/Platform/Shared/Threading/SIRPlatformThreadControl.h>

#include <Core/Platform/Shared/Threading/SIRThread.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static void sirCheckThreadControl( bool bCondition, const char *pszMessage )
{
	if ( !bCondition ) {
		std::fprintf( stderr, "Thread-control test failed: %s\n", pszMessage );
		std::abort();
	}
}

struct SIRPlatformThreadWorkerContext
{
	uint64_t nThreadId;
	SIRThreadControlResult ePriority;
};
static void sirPlatformThreadWorker( void *pUserData )
{
	SIRPlatformThreadWorkerContext *pContext = ( SIRPlatformThreadWorkerContext * )pUserData;
	pContext->nThreadId = SIRPlatformThreadControl::getCurrentThreadId();
	pContext->ePriority = SIRPlatformThreadControl::setCurrentPriority( SIRThreadPriority::ThreadPriorityBackground );
}

int main( void )
{
	sirCheckThreadControl( SIRPlatformThreadControl::setCurrentName( nullptr ) == SIRThreadControlResult::ThreadControlInvalidArgument, "null name" );
	sirCheckThreadControl( SIRPlatformThreadControl::setCurrentName( "sir-thread-test" ) == SIRThreadControlResult::ThreadControlOk, "set name" );
	char szName[256] = {};
	sirCheckThreadControl( SIRPlatformThreadControl::getCurrentName( szName, sizeof( szName ) ) == SIRThreadControlResult::ThreadControlOk &&
	                           std::strcmp( szName, "sir-thread-test" ) == 0,
	                       "read name" );
	SIRThreadAffinity affinity{};
	const SIRThreadControlResult eAffinity = SIRPlatformThreadControl::getCurrentAffinity( &affinity );
	if ( eAffinity == SIRThreadControlResult::ThreadControlOk ) {
		sirCheckThreadControl( affinity.nMask != 0, "affinity nonzero" );
		sirCheckThreadControl( SIRPlatformThreadControl::setCurrentAffinity( affinity ) == SIRThreadControlResult::ThreadControlOk, "restore affinity" );
	} else {
		sirCheckThreadControl( eAffinity == SIRThreadControlResult::ThreadControlUnsupported, "affinity unsupported contract" );
	}
	SIRThreadAffinity empty{};
	sirCheckThreadControl( SIRPlatformThreadControl::setCurrentAffinity( empty ) == SIRThreadControlResult::ThreadControlInvalidArgument,
	                       "reject zero affinity" );
	sirCheckThreadControl( SIRPlatformThreadControl::setCurrentPriority( static_cast<SIRThreadPriority>( 255 ) ) ==
	                           SIRThreadControlResult::ThreadControlInvalidArgument,
	                       "reject invalid priority" );
	const uint64_t nMainThreadId = SIRPlatformThreadControl::getCurrentThreadId();
	sirCheckThreadControl( nMainThreadId != 0 && nMainThreadId == SIRPlatformThreadControl::getCurrentThreadId(),
	                       "stable nonzero thread identity" );
	SIRPlatformThreadWorkerContext workerContext = {};
	SIRThread worker;
	sirCheckThreadControl( worker.start( sirPlatformThreadWorker, &workerContext ) && worker.join(), "start/join engine thread" );
	sirCheckThreadControl( workerContext.ePriority == SIRThreadControlResult::ThreadControlOk, "set background worker priority" );
	sirCheckThreadControl( workerContext.nThreadId != 0 && workerContext.nThreadId != nMainThreadId, "distinct worker thread identity" );
	return 0;
}
