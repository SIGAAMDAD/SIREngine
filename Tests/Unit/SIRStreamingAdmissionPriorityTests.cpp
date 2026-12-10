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

#include <Streaming/SIRStreamingDemandReconciler.h>

#include <stdio.h>

static SIRStreamingDemand makeAdmissionDemand( uint64_t nUnitId, uint64_t nConsumerId, uint32_t nEpoch, uint8_t nPriority ) noexcept
{
	SIRStreamingDemand demand = {};
	demand.keyUnit.nContainerId = 12;
	demand.keyUnit.nUnitId = nUnitId;
	demand.keyUnit.nManifestGeneration = 1;
	demand.keyUnit.eKind = StreamingUnitWorldCell;
	demand.nConsumerId = nConsumerId;
	demand.nConsumerGeneration = 1;
	demand.nRequestEpoch = nEpoch;
	demand.eTarget = StreamingTargetActive;
	demand.nPriority = nPriority;
	return demand;
}

static bool testHighPriorityAdmittedBeforeEarlierLowPriority( void ) noexcept
{
	alignas( 64 ) uint8_t szCoordinator[8192] = {};
	alignas( 64 ) uint8_t szLedger[8192] = {};
	SIRStreamingCoordinator coordinator;
	SIRStreamingDemandReconciler reconciler;
	if ( coordinator.initialize( szCoordinator, sizeof( szCoordinator ), 2 ) != StreamingOk ||
	     reconciler.initialize( &coordinator, szLedger, sizeof( szLedger ), 2, 90, 1 ) != StreamingOk ) {
		return false;
	}

	SIRStreamingTicket foreign = {};
	if ( coordinator.submit( makeAdmissionDemand( 900, 70, 1, 5 ), &foreign ) != StreamingOk ) {
		return false;
	}

	SIRStreamingDemand szDemands[2] = { makeAdmissionDemand( 10, 90, 1, 1 ), makeAdmissionDemand( 20, 90, 1, 220 ) };
	SIRStreamingReconcileStats stats = {};
	if ( reconciler.reconcile( szDemands, 2, 1, &stats ) != StreamingOk || stats.nSubmitted != 1 || stats.nDeferred != 1 ||
	     stats.nTracked != 1 ) {
		return false;
	}
	SIRStreamingTicket high = {};
	if ( reconciler.findTicket( szDemands[1].keyUnit, &high ) != StreamingOk ||
	     reconciler.findTicket( szDemands[0].keyUnit, &high ) != StreamingNotReady ) {
		return false;
	}

	if ( coordinator.cancel( foreign ) != StreamingOk ) {
		return false;
	}
	szDemands[0].nRequestEpoch = 2;
	szDemands[1].nRequestEpoch = 2;
	if ( reconciler.reconcile( szDemands, 2, 2, &stats ) != StreamingOk || stats.nSubmitted != 1 || stats.nUpdated != 1 ||
	     stats.nDeferred != 0 || stats.nTracked != 2 ) {
		return false;
	}
	if ( reconciler.reconcile( nullptr, 0, 3, &stats ) != StreamingOk || stats.nCancelled != 2 || stats.nTracked != 0 ) {
		return false;
	}
	return reconciler.shutdown() == StreamingOk && coordinator.shutdown() == StreamingOk;
}

static bool testEqualPriorityPreservesProducerOrder( void ) noexcept
{
	alignas( 64 ) uint8_t szCoordinator[8192] = {};
	alignas( 64 ) uint8_t szLedger[8192] = {};
	SIRStreamingCoordinator coordinator;
	SIRStreamingDemandReconciler reconciler;
	if ( coordinator.initialize( szCoordinator, sizeof( szCoordinator ), 2 ) != StreamingOk ||
	     reconciler.initialize( &coordinator, szLedger, sizeof( szLedger ), 2, 90, 1 ) != StreamingOk ) {
		return false;
	}

	SIRStreamingTicket foreign = {};
	if ( coordinator.submit( makeAdmissionDemand( 900, 70, 1, 5 ), &foreign ) != StreamingOk ) {
		return false;
	}
	SIRStreamingDemand szDemands[2] = { makeAdmissionDemand( 40, 90, 1, 20 ), makeAdmissionDemand( 41, 90, 1, 20 ) };
	SIRStreamingReconcileStats stats = {};
	SIRStreamingTicket first = {};
	if ( reconciler.reconcile( szDemands, 2, 1, &stats ) != StreamingOk || stats.nSubmitted != 1 || stats.nDeferred != 1 ||
	     reconciler.findTicket( szDemands[0].keyUnit, &first ) != StreamingOk ||
	     reconciler.findTicket( szDemands[1].keyUnit, &first ) != StreamingNotReady ) {
		return false;
	}
	if ( coordinator.cancel( foreign ) != StreamingOk || reconciler.reconcile( nullptr, 0, 2, &stats ) != StreamingOk ) {
		return false;
	}
	return reconciler.shutdown() == StreamingOk && coordinator.shutdown() == StreamingOk;
}

static bool testPinnedCapacityDefersBeforeRetry( void ) noexcept
{
	alignas( 64 ) uint8_t szCoordinator[8192] = {};
	alignas( 64 ) uint8_t szLedger[8192] = {};
	SIRStreamingCoordinator coordinator;
	SIRStreamingDemandReconciler reconciler;
	if ( coordinator.initialize( szCoordinator, sizeof( szCoordinator ), 2 ) != StreamingOk ||
	     reconciler.initialize( &coordinator, szLedger, sizeof( szLedger ), 2, 90, 1 ) != StreamingOk ) {
		return false;
	}

	SIRStreamingTicket foreignA = {};
	SIRStreamingTicket foreignB = {};
	if ( coordinator.submit( makeAdmissionDemand( 901, 70, 1, 5 ), &foreignA ) != StreamingOk ||
	     coordinator.submit( makeAdmissionDemand( 902, 70, 1, 5 ), &foreignB ) != StreamingOk ||
	     coordinator.advance( foreignA, StreamingStagePreparing ) != StreamingOk ||
	     coordinator.cancel( foreignA ) != StreamingOk || coordinator.cancel( foreignB ) != StreamingOk ) {
		return false;
	}
	SIRStreamingDemand szDemands[2] = { makeAdmissionDemand( 50, 90, 1, 1 ), makeAdmissionDemand( 51, 90, 1, 200 ) };
	SIRStreamingReconcileStats stats = {};
	if ( reconciler.reconcile( szDemands, 2, 1, &stats ) != StreamingOk || stats.nSubmitted != 1 || stats.nDeferred != 1 ) {
		return false;
	}
	SIRStreamingTicket high = {};
	if ( reconciler.findTicket( szDemands[1].keyUnit, &high ) != StreamingOk ||
	     reconciler.findTicket( szDemands[0].keyUnit, &high ) != StreamingNotReady ) {
		return false;
	}
	if ( coordinator.advance( foreignA, StreamingStagePrepared ) != StreamingOk ||
	     coordinator.advance( foreignA, StreamingStageRetiring ) != StreamingOk ||
	     coordinator.advance( foreignA, StreamingStageEmpty ) != StreamingOk ) {
		return false;
	}
	szDemands[0].nRequestEpoch = 2;
	szDemands[1].nRequestEpoch = 2;
	if ( reconciler.reconcile( szDemands, 2, 2, &stats ) != StreamingOk || stats.nSubmitted != 1 || stats.nDeferred != 0 ) {
		return false;
	}
	if ( reconciler.reconcile( nullptr, 0, 3, &stats ) != StreamingOk || stats.nCancelled != 2 ||
	     reconciler.shutdown() != StreamingOk || coordinator.shutdown() != StreamingOk ) {
		return false;
	}
	return true;
}

int main( void )
{
	if ( !testHighPriorityAdmittedBeforeEarlierLowPriority() ) {
		fprintf( stderr, "testHighPriorityAdmittedBeforeEarlierLowPriority failed\n" );
		return 1;
	}
	if ( !testEqualPriorityPreservesProducerOrder() ) {
		fprintf( stderr, "testEqualPriorityPreservesProducerOrder failed\n" );
		return 2;
	}
	if ( !testPinnedCapacityDefersBeforeRetry() ) {
		fprintf( stderr, "testPinnedCapacityDefersBeforeRetry failed\n" );
		return 3;
	}
	return 0;
}
