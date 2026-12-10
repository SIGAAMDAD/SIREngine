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

#include <Streaming/SIRStreamingCoordinator.h>
#include <stdio.h>

#define CHECK( expression )                                                                                                                \
	do {                                                                                                                                   \
		if ( !( expression ) ) {                                                                                                           \
			fprintf( stderr, "Coverage probe failed at line %d: %s\n", __LINE__, #expression );                                            \
			return 1;                                                                                                                      \
		}                                                                                                                                  \
	} while ( 0 )

static SIRStreamingDemand makeDemand( uint64_t nUnit, uint64_t nConsumer = 1 ) noexcept
{
	SIRStreamingDemand demand = {};
	demand.keyUnit.nContainerId = 1;
	demand.keyUnit.nUnitId = nUnit;
	demand.keyUnit.nManifestGeneration = 1;
	demand.keyUnit.eKind = StreamingUnitWorldCell;
	demand.nConsumerId = nConsumer;
	demand.nConsumerGeneration = 1;
	demand.nRequestEpoch = 1;
	demand.eTarget = StreamingTargetActive;
	return demand;
}

static int runLifecycleCoverage( void ) noexcept
{
	SIRStreamingCoordinator co;
	alignas( 64 ) uint8_t mem[8192] = {};
	SIRStreamingTicket a = {}, b = {};
	SIRStreamingSnapshot s = {};
	auto changed = makeDemand( 1 );
	CHECK( co.submit( makeDemand( 1 ), &a ) == StreamingNotReady );
	CHECK( co.querySlot( 0, &a, &s ) == StreamingNotReady );
	CHECK( co.initialize( nullptr, sizeof( mem ), 1 ) == StreamingInvalidArgument );
	CHECK( co.initialize( mem, 0, 2 ) == StreamingInvalidArgument );
	CHECK( co.initialize( mem, sizeof( mem ), 2 ) == StreamingOk );
	CHECK( co.initialize( mem, sizeof( mem ), 2 ) == StreamingInvalidArgument );
	CHECK( co.submit( makeDemand( 1 ), &a ) == StreamingOk );
	CHECK( co.submit( makeDemand( 1 ), &b ) == StreamingDuplicate );
	CHECK( co.submit( makeDemand( 2 ), &b ) == StreamingOk );
	CHECK( co.submit( makeDemand( 3 ), &b ) == StreamingOutOfCapacity );
	CHECK( co.query( a, &s ) == StreamingOk );
	CHECK( co.querySlot( 0, &a, &s ) == StreamingOk );
	CHECK( co.querySlot( 2, &b, &s ) == StreamingInvalidArgument );
	CHECK( co.query( a, nullptr ) == StreamingInvalidArgument );
	CHECK( co.updateDemand( a, makeDemand( 1 ) ) == StreamingOk );
	changed.nRequestEpoch = 0;
	CHECK( co.updateDemand( a, changed ) == StreamingInvalidArgument );
	changed = makeDemand( 1 );
	changed.nRequestEpoch = 2;
	CHECK( co.updateDemand( a, changed ) == StreamingOk );
	CHECK( co.advance( a, StreamingStagePreparing ) == StreamingOk );
	CHECK( co.advance( a, StreamingStagePrepared ) == StreamingOk );
	CHECK( co.advance( a, StreamingStageActive ) == StreamingOk );
	CHECK( co.getStats().nActive == 1 );
	changed.eTarget = StreamingTargetPrepared;
	CHECK( co.updateDemand( a, changed ) == StreamingBusy );
	CHECK( co.cancel( a ) == StreamingOk );
	CHECK( co.updateDemand( a, changed ) == StreamingBusy );
	CHECK( co.advance( a, StreamingStageRetiring ) == StreamingOk );
	CHECK( co.advance( a, StreamingStageEmpty ) == StreamingOk );
	CHECK( co.cancel( b ) == StreamingOk );
	CHECK( co.shutdown() == StreamingOk );
	CHECK( co.submit( makeDemand( 1 ), &a ) == StreamingNotReady );
	CHECK( co.shutdown() == StreamingNotReady );
	return 0;
}

static int runNegativeCoverage( void ) noexcept
{
	alignas( 64 ) uint8_t storage[4096] = {};
	SIRStreamingCoordinator co;
	SIRStreamingTicket ticket = {}, otherTicket = {};
	SIRStreamingSnapshot snap = {};
	auto invalid = makeDemand( 1 );
	auto otherGen = makeDemand( 1 );
	auto different = makeDemand( 1 );
	SIRStreamingTicket stale = { 0, 0 };
	CHECK( co.getStats().nCapacity == 0 );
	CHECK( co.query( { 0, 1 }, &snap ) == StreamingStaleTicket );
	CHECK( co.querySlot( 0, &ticket, &snap ) == StreamingNotReady );
	CHECK( co.initialize( storage, sizeof( storage ), 0 ) == StreamingInvalidArgument );
	CHECK( co.initialize( storage + 1, sizeof( storage ) - 1, 1 ) == StreamingInvalidArgument );
	CHECK( co.initialize( storage, sizeof( storage ), 4 ) == StreamingOk );
	CHECK( co.querySlot( 0, &ticket, &snap ) == StreamingNotReady );
	CHECK( co.querySlot( 0, nullptr, &snap ) == StreamingInvalidArgument );
	CHECK( co.querySlot( 0, &ticket, nullptr ) == StreamingInvalidArgument );
	CHECK( co.querySlot( 4, &ticket, &snap ) == StreamingInvalidArgument );
	CHECK( co.submit( makeDemand( 1 ), nullptr ) == StreamingInvalidArgument );
	CHECK( co.submit( makeDemand( 0 ), &ticket ) == StreamingInvalidArgument );
	invalid.keyUnit.nManifestGeneration = 0;
	CHECK( co.submit( invalid, &ticket ) == StreamingInvalidArgument );
	invalid = makeDemand( 1 );
	invalid.keyUnit.eKind = StreamingUnitCount;
	CHECK( co.submit( invalid, &ticket ) == StreamingInvalidArgument );
	invalid = makeDemand( 1 );
	invalid.nConsumerId = 0;
	CHECK( co.submit( invalid, &ticket ) == StreamingInvalidArgument );
	invalid = makeDemand( 1 );
	invalid.nConsumerGeneration = 0;
	CHECK( co.submit( invalid, &ticket ) == StreamingInvalidArgument );
	invalid = makeDemand( 1 );
	invalid.nRequestEpoch = 0;
	CHECK( co.submit( invalid, &ticket ) == StreamingInvalidArgument );
	invalid = makeDemand( 1 );
	invalid.eTarget = ( sirStreamingTarget_t )99;
	CHECK( co.submit( invalid, &ticket ) == StreamingInvalidArgument );
	CHECK( co.submit( makeDemand( 1 ), &ticket ) == StreamingOk );
	otherGen.nConsumerGeneration = 2;
	CHECK( co.submit( otherGen, &otherTicket ) == StreamingOk );
	CHECK( co.cancel( otherTicket ) == StreamingOk );
	CHECK( co.query( stale, &snap ) == StreamingStaleTicket );
	stale = { 100, 1 };
	CHECK( co.cancel( stale ) == StreamingStaleTicket );
	CHECK( co.advance( stale, StreamingStagePreparing ) == StreamingStaleTicket );
	CHECK( co.updateDemand( stale, makeDemand( 1 ) ) == StreamingStaleTicket );
	different.nConsumerId = 2;
	CHECK( co.updateDemand( ticket, different ) == StreamingInvalidArgument );
	different = makeDemand( 1 );
	different.nConsumerGeneration = 2;
	CHECK( co.updateDemand( ticket, different ) == StreamingInvalidArgument );
	different = makeDemand( 3 );
	CHECK( co.updateDemand( ticket, different ) == StreamingInvalidArgument );
	different = makeDemand( 1 );
	different.nRequestEpoch = 2;
	CHECK( co.updateDemand( ticket, different ) == StreamingOk );
	different.nRequestEpoch = 1;
	CHECK( co.updateDemand( ticket, different ) == StreamingInvalidArgument );
	CHECK( co.getStats().nQueued == 1 );
	CHECK( co.advance( ticket, StreamingStageRetiring ) == StreamingInvalidTransition );
	CHECK( co.advance( ticket, StreamingStagePreparing ) == StreamingOk );
	CHECK( co.getStats().nPreparing == 1 );
	CHECK( co.advance( ticket, StreamingStageFailed ) == StreamingOk );
	CHECK( co.getStats().nFailed == 1 );
	CHECK( co.advance( ticket, StreamingStageRetiring ) == StreamingOk );
	CHECK( co.getStats().nRetiring == 1 );
	CHECK( co.updateDemand( ticket, makeDemand( 1 ) ) == StreamingInvalidArgument );
	different.nRequestEpoch = 2;
	CHECK( co.updateDemand( ticket, different ) == StreamingBusy );
	CHECK( co.advance( ticket, StreamingStageEmpty ) == StreamingOk );
	CHECK( co.query( ticket, &snap ) == StreamingStaleTicket );
	CHECK( co.querySlot( 0, &stale, &snap ) == StreamingNotReady );
	CHECK( co.submit( makeDemand( 2 ), &ticket ) == StreamingOk );
	CHECK( co.advance( ticket, StreamingStagePreparing ) == StreamingOk );
	CHECK( co.advance( ticket, StreamingStagePrepared ) == StreamingOk );
	CHECK( co.getStats().nPrepared == 1 );
	CHECK( co.advance( ticket, StreamingStageFailed ) == StreamingOk );
	CHECK( co.advance( ticket, StreamingStageRetiring ) == StreamingOk );
	CHECK( co.advance( ticket, StreamingStageEmpty ) == StreamingOk );
	CHECK( co.submit( makeDemand( 3 ), &ticket ) == StreamingOk );
	CHECK( co.advance( ticket, StreamingStagePreparing ) == StreamingOk );
	CHECK( co.cancel( ticket ) == StreamingOk );
	CHECK( co.querySlot( ticket.nSlot, &stale, &snap ) == StreamingOk );
	CHECK( snap.bCancellationRequested );
	CHECK( co.advance( ticket, StreamingStagePrepared ) == StreamingOk );
	CHECK( co.advance( ticket, StreamingStageActive ) == StreamingInvalidTransition );
	CHECK( co.advance( ticket, StreamingStageRetiring ) == StreamingOk );
	CHECK( co.advance( ticket, StreamingStageEmpty ) == StreamingOk );
	CHECK( co.shutdown() == StreamingOk );
	CHECK( co.getStats().nCapacity == 0 );
	CHECK( co.query( { 0, 1 }, &snap ) == StreamingStaleTicket );
	CHECK( co.querySlot( 0, &stale, &snap ) == StreamingNotReady );
	return 0;
}

int main( void )
{
	if ( runLifecycleCoverage() != 0 ) {
		return 1;
	}
	return runNegativeCoverage();
}
