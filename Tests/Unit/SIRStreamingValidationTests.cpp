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
#include <Streaming/SIRStreamingProviderBridge.h>

#include <stdio.h>

static SIRStreamingDemand makeValidationDemand( uint64_t nUnitId, uint32_t nEpoch ) noexcept
{
	SIRStreamingDemand demand = {};
	demand.keyUnit.nContainerId = 1;
	demand.keyUnit.nUnitId = nUnitId;
	demand.keyUnit.nManifestGeneration = 1;
	demand.keyUnit.eKind = StreamingUnitWorldCell;
	demand.nConsumerId = 12;
	demand.nConsumerGeneration = 1;
	demand.nRequestEpoch = nEpoch;
	demand.eTarget = StreamingTargetActive;
	return demand;
}

static bool providerPrepare( void *pContext, SIRStreamingTicket ticket, const SIRStreamingDemand *pDemand ) noexcept
{
	( void )pContext;
	( void )ticket;
	( void )pDemand;
	return true;
}

static bool providerOperation( void *pContext, SIRStreamingTicket ticket ) noexcept
{
	( void )pContext;
	( void )ticket;
	return true;
}

static SIRStreamingProviderCallbacks validCallbacks( void ) noexcept
{
	SIRStreamingProviderCallbacks callbacks = {};
	callbacks.pBeginPrepare = providerPrepare;
	callbacks.pCancelPrepare = providerOperation;
	callbacks.pBeginActivate = providerOperation;
	callbacks.pBeginRetire = providerOperation;
	return callbacks;
}

static bool testReconcilerValidation( void ) noexcept
{
	alignas( 64 ) uint8_t szCoordinator[4096] = {};
	alignas( 64 ) uint8_t szLedger[4096] = {};
	SIRStreamingCoordinator coordinator;
	SIRStreamingDemandReconciler reconciler;
	SIRStreamingReconcileStats stats = {};
	SIRStreamingTicket ticket = {};
	const SIRStreamingUnitKey missing = makeValidationDemand( 900, 1 ).keyUnit;

	if ( reconciler.shutdown() != StreamingNotReady || reconciler.reconcile( nullptr, 0, 1, &stats ) != StreamingNotReady ||
	     reconciler.findTicket( missing, &ticket ) != StreamingNotReady || reconciler.getTrackedCount() != 0 ||
	     coordinator.initialize( szCoordinator, sizeof( szCoordinator ), 2 ) != StreamingOk ) {
		return false;
	}

	if ( reconciler.initialize( nullptr, szLedger, sizeof( szLedger ), 2, 12, 1 ) != StreamingInvalidArgument ||
	     reconciler.initialize( &coordinator, nullptr, sizeof( szLedger ), 2, 12, 1 ) != StreamingInvalidArgument ||
	     reconciler.initialize( &coordinator, szLedger, sizeof( szLedger ), 0, 12, 1 ) != StreamingInvalidArgument ||
	     reconciler.initialize( &coordinator, szLedger, sizeof( szLedger ), 2, 0, 1 ) != StreamingInvalidArgument ||
	     reconciler.initialize( &coordinator, szLedger, sizeof( szLedger ), 2, 12, 0 ) != StreamingInvalidArgument ||
	     reconciler.initialize( &coordinator, szLedger, sizeof( szLedger ), 3, 12, 1 ) != StreamingInvalidArgument ||
	     reconciler.initialize( &coordinator, szLedger, 1, 2, 12, 1 ) != StreamingInvalidArgument ||
	     reconciler.initialize( &coordinator, szLedger + 1, sizeof( szLedger ) - 1, 2, 12, 1 ) != StreamingInvalidArgument ||
	     reconciler.initialize( &coordinator, szLedger, sizeof( szLedger ), 2, 12, 1 ) != StreamingOk ||
	     reconciler.initialize( &coordinator, szLedger, sizeof( szLedger ), 2, 12, 1 ) != StreamingInvalidArgument ) {
		return false;
	}

	SIRStreamingDemand demand = makeValidationDemand( 100, 1 );
	if ( reconciler.reconcile( &demand, 1, 1, nullptr ) != StreamingInvalidArgument ||
	     reconciler.reconcile( &demand, 1, 0, &stats ) != StreamingInvalidArgument ||
	     reconciler.reconcile( &demand, 3, 1, &stats ) != StreamingOutOfCapacity ||
	     reconciler.reconcile( nullptr, 1, 1, &stats ) != StreamingInvalidArgument ||
	     reconciler.findTicket( missing, nullptr ) != StreamingInvalidArgument ||
	     reconciler.findTicket( missing, &ticket ) != StreamingNotReady ) {
		return false;
	}

	SIRStreamingDemand bad = demand;
	bad.nConsumerId = 0;
	if ( reconciler.reconcile( &bad, 1, 1, &stats ) != StreamingInvalidArgument ) {
		return false;
	}
	bad = demand;
	bad.nConsumerGeneration = 2;
	if ( reconciler.reconcile( &bad, 1, 1, &stats ) != StreamingInvalidArgument ) {
		return false;
	}
	bad = demand;
	bad.nRequestEpoch = 2;
	if ( reconciler.reconcile( &bad, 1, 1, &stats ) != StreamingInvalidArgument ) {
		return false;
	}
	bad = demand;
	bad.keyUnit.nUnitId = 0;
	if ( reconciler.reconcile( &bad, 1, 1, &stats ) != StreamingInvalidArgument ) {
		return false;
	}
	bad = demand;
	bad.keyUnit.nManifestGeneration = 0;
	if ( reconciler.reconcile( &bad, 1, 1, &stats ) != StreamingInvalidArgument ) {
		return false;
	}
	bad = demand;
	bad.keyUnit.eKind = StreamingUnitCount;
	if ( reconciler.reconcile( &bad, 1, 1, &stats ) != StreamingInvalidArgument ) {
		return false;
	}
	bad = demand;
	bad.eTarget = ( sirStreamingTarget_t )0;
	if ( reconciler.reconcile( &bad, 1, 1, &stats ) != StreamingInvalidArgument ) {
		return false;
	}
	bad = demand;
	bad.eTarget = ( sirStreamingTarget_t )3;
	if ( reconciler.reconcile( &bad, 1, 1, &stats ) != StreamingInvalidArgument ) {
		return false;
	}
	SIRStreamingDemand repeated[2] = { demand, demand };
	if ( reconciler.reconcile( repeated, 2, 1, &stats ) != StreamingDuplicate ||
	     reconciler.reconcile( &demand, 1, 1, &stats ) != StreamingOk ||
	     reconciler.reconcile( &demand, 1, 1, &stats ) != StreamingInvalidArgument ||
	     reconciler.findTicket( demand.keyUnit, &ticket ) != StreamingOk || reconciler.shutdown() != StreamingBusy ) {
		return false;
	}

	if ( coordinator.cancel( ticket ) != StreamingOk ||
	     reconciler.findTicket( demand.keyUnit, &ticket ) != StreamingStaleTicket ||
	     reconciler.reconcile( nullptr, 0, 2, &stats ) != StreamingOk || reconciler.shutdown() != StreamingOk ||
	     coordinator.shutdown() != StreamingOk ) {
		return false;
	}
	return true;
}

static bool testBridgeValidation( void ) noexcept
{
	alignas( 64 ) uint8_t szCoordinator[4096] = {};
	alignas( 64 ) uint8_t szBridge[4096] = {};
	SIRStreamingCoordinator coordinator;
	SIRStreamingProviderBridge bridge;
	SIRStreamingBridgeStats stats = {};
	SIRStreamingTicket ticket = {};
	SIRStreamingProviderCallbacks callbacks = validCallbacks();

	if ( bridge.shutdown() != StreamingNotReady || bridge.pump( 1, &stats ) != StreamingNotReady ||
	     bridge.acknowledgePrepared( ticket, true ) != StreamingStaleTicket ||
	     bridge.acknowledgeActivated( ticket, true ) != StreamingStaleTicket ||
	     bridge.acknowledgeRetired( ticket ) != StreamingStaleTicket ||
	     bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), callbacks ) != StreamingInvalidArgument ||
	     coordinator.initialize( szCoordinator, sizeof( szCoordinator ), 2 ) != StreamingOk ) {
		return false;
	}

	if ( bridge.initialize( nullptr, szBridge, sizeof( szBridge ), callbacks ) != StreamingInvalidArgument ||
	     bridge.initialize( &coordinator, nullptr, sizeof( szBridge ), callbacks ) != StreamingInvalidArgument ) {
		return false;
	}
	callbacks.pBeginPrepare = nullptr;
	if ( bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), callbacks ) != StreamingInvalidArgument ) {
		return false;
	}
	callbacks = validCallbacks();
	callbacks.pCancelPrepare = nullptr;
	if ( bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), callbacks ) != StreamingInvalidArgument ) {
		return false;
	}
	callbacks = validCallbacks();
	callbacks.pBeginActivate = nullptr;
	if ( bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), callbacks ) != StreamingInvalidArgument ) {
		return false;
	}
	callbacks = validCallbacks();
	callbacks.pBeginRetire = nullptr;
	if ( bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), callbacks ) != StreamingInvalidArgument ) {
		return false;
	}
	callbacks = validCallbacks();

	if ( bridge.initialize( &coordinator, szBridge, 1, callbacks ) != StreamingInvalidArgument ||
	     bridge.initialize( &coordinator, szBridge + 1, sizeof( szBridge ) - 1, callbacks ) != StreamingInvalidArgument ) {
		return false;
	}

	SIRStreamingDemand demand = makeValidationDemand( 200, 1 );
	if ( coordinator.submit( demand, &ticket ) != StreamingOk ||
	     coordinator.advance( ticket, StreamingStagePreparing ) != StreamingOk ||
	     bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), callbacks ) != StreamingInvalidArgument ||
	     coordinator.advance( ticket, StreamingStagePrepared ) != StreamingOk ||
	     bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), callbacks ) != StreamingInvalidArgument ||
	     coordinator.advance( ticket, StreamingStageActive ) != StreamingOk ||
	     bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), callbacks ) != StreamingInvalidArgument ||
	     coordinator.advance( ticket, StreamingStageRetiring ) != StreamingOk ||
	     bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), callbacks ) != StreamingInvalidArgument ||
	     coordinator.advance( ticket, StreamingStageEmpty ) != StreamingOk ||
	     bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), callbacks ) != StreamingOk ||
	     bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), callbacks ) != StreamingInvalidArgument ||
	     bridge.pump( 0, &stats ) != StreamingInvalidArgument || bridge.pump( 1, nullptr ) != StreamingInvalidArgument ||
	     bridge.pump( 2, &stats ) != StreamingOk || bridge.shutdown() != StreamingOk ||
	     coordinator.shutdown() != StreamingOk ) {
		return false;
	}
	return true;
}

int main( void )
{
	if ( !testReconcilerValidation() ) {
		fprintf( stderr, "testReconcilerValidation failed\n" );
		return 1;
	}
	if ( !testBridgeValidation() ) {
		fprintf( stderr, "testBridgeValidation failed\n" );
		return 2;
	}
	return 0;
}
