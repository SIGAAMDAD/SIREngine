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

#include <Streaming/SIRStreamingProviderBridge.h>
#include <Streaming/SIRStreamingDemandReconciler.h>
#include <World/Partition/SIRWorldPartition.h>

#include <stdio.h>

struct SIRTestProviderState
{
	uint32_t nPrepare;
	uint32_t nCancel;
	uint32_t nActivate;
	uint32_t nRetire;
	uint64_t nLastUnit;
	bool bAcceptPrepare;
	bool bAcceptCancel;
	bool bAcceptActivate;
	bool bAcceptRetire;
};
static bool beginPrepare( void *pContext, SIRStreamingTicket ticket, const SIRStreamingDemand *pDemand ) noexcept
{
	( void )ticket;
	SIRTestProviderState *pState = ( SIRTestProviderState * )pContext;
	++pState->nPrepare;
	pState->nLastUnit = pDemand->keyUnit.nUnitId;
	return pState->bAcceptPrepare;
}

static bool beginCancel( void *pContext, SIRStreamingTicket ticket ) noexcept
{
	( void )ticket;
	SIRTestProviderState *pState = ( SIRTestProviderState * )pContext;
	++pState->nCancel;
	return pState->bAcceptCancel;
}

static bool beginActivate( void *pContext, SIRStreamingTicket ticket ) noexcept
{
	( void )ticket;
	SIRTestProviderState *pState = ( SIRTestProviderState * )pContext;
	++pState->nActivate;
	return pState->bAcceptActivate;
}

static bool beginRetire( void *pContext, SIRStreamingTicket ticket ) noexcept
{
	( void )ticket;
	SIRTestProviderState *pState = ( SIRTestProviderState * )pContext;
	++pState->nRetire;
	return pState->bAcceptRetire;
}

static SIRStreamingDemand makeDemand( uint64_t nUnitId, sirStreamingTarget_t eTarget ) noexcept
{
	SIRStreamingDemand demand = {};
	demand.keyUnit.nContainerId = 7;
	demand.keyUnit.nUnitId = nUnitId;
	demand.keyUnit.nManifestGeneration = 1;
	demand.keyUnit.eKind = StreamingUnitWorldCell;
	demand.nConsumerId = 33;
	demand.nConsumerGeneration = 1;
	demand.nRequestEpoch = 1;
	demand.eTarget = eTarget;
	return demand;
}

static SIRStreamingProviderCallbacks makeCallbacks( SIRTestProviderState& state ) noexcept
{
	SIRStreamingProviderCallbacks callbacks = {};
	callbacks.pContext = &state;
	callbacks.pBeginPrepare = beginPrepare;
	callbacks.pCancelPrepare = beginCancel;
	callbacks.pBeginActivate = beginActivate;
	callbacks.pBeginRetire = beginRetire;
	return callbacks;
}

static bool pump( SIRStreamingProviderBridge& bridge, uint32_t nSlots = 1 ) noexcept
{
	SIRStreamingBridgeStats stats = {};
	return bridge.pump( nSlots, &stats ) == StreamingOk;
}

static bool testPrepareActivateRetire( void ) noexcept
{
	alignas( 64 ) uint8_t szTickets[4096] = {};
	alignas( 64 ) uint8_t szBridge[4096] = {};
	SIRStreamingCoordinator coordinator;
	SIRStreamingProviderBridge bridge;
	SIRTestProviderState provider = { 0, 0, 0, 0, 0, true, true, true, true };
	if ( coordinator.initialize( szTickets, sizeof( szTickets ), 1 ) != StreamingOk ) {
		return false;
	}
	if ( bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), makeCallbacks( provider ) ) != StreamingOk ) {
		return false;
	}

	SIRStreamingTicket ticket = {};
	const SIRStreamingDemand demand = makeDemand( 501, StreamingTargetActive );
	if ( coordinator.submit( demand, &ticket ) != StreamingOk || !pump( bridge ) ) {
		return false;
	}
	if ( provider.nPrepare != 1 || provider.nLastUnit != 501 ) {
		return false;
	}
	if ( !pump( bridge ) || provider.nPrepare != 1 ) {
		return false;
	}
	if ( bridge.acknowledgeRetired( ticket ) != StreamingInvalidTransition ||
	     bridge.acknowledgeActivated( ticket, true ) != StreamingInvalidTransition ) {
		return false;
	}
	if ( bridge.acknowledgePrepared( ticket, true ) != StreamingOk || !pump( bridge ) || provider.nActivate != 1 ) {
		return false;
	}
	if ( !pump( bridge ) || provider.nActivate != 1 ) {
		return false;
	}
	if ( bridge.acknowledgeActivated( ticket, true ) != StreamingOk ||
	     bridge.acknowledgeActivated( ticket, true ) != StreamingInvalidTransition ) {
		return false;
	}

	SIRStreamingSnapshot snapshot = {};
	if ( coordinator.query( ticket, &snapshot ) != StreamingOk || snapshot.eStage != StreamingStageActive ) {
		return false;
	}
	if ( coordinator.cancel( ticket ) != StreamingOk || !pump( bridge ) || provider.nRetire != 1 ) {
		return false;
	}
	if ( bridge.shutdown() != StreamingBusy || coordinator.query( ticket, &snapshot ) != StreamingOk ||
	     snapshot.eStage != StreamingStageRetiring ) {
		return false;
	}
	if ( bridge.acknowledgeRetired( ticket ) != StreamingOk || bridge.acknowledgeRetired( ticket ) != StreamingStaleTicket ) {
		return false;
	}
	if ( bridge.shutdown() != StreamingOk || coordinator.shutdown() != StreamingOk ) {
		return false;
	}
	return true;
}

static bool testCancellationDuringPrepare( void ) noexcept
{
	alignas( 64 ) uint8_t szTickets[4096] = {};
	alignas( 64 ) uint8_t szBridge[4096] = {};
	SIRStreamingCoordinator coordinator;
	SIRStreamingProviderBridge bridge;
	SIRTestProviderState provider = { 0, 0, 0, 0, 0, true, false, true, false };
	if ( coordinator.initialize( szTickets, sizeof( szTickets ), 1 ) != StreamingOk ||
	     bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), makeCallbacks( provider ) ) != StreamingOk ) {
		return false;
	}

	SIRStreamingTicket ticket = {};
	if ( coordinator.submit( makeDemand( 1, StreamingTargetPrepared ), &ticket ) != StreamingOk || !pump( bridge ) ) {
		return false;
	}
	if ( coordinator.cancel( ticket ) != StreamingOk || !pump( bridge ) ) {
		return false;
	}
	if ( provider.nCancel != 1 || bridge.shutdown() != StreamingBusy ) {
		return false;
	}
	provider.bAcceptCancel = true;
	if ( !pump( bridge ) || provider.nCancel != 2 ) {
		return false;
	}
	if ( !pump( bridge ) || provider.nCancel != 2 ) {
		return false;
	}
	// The worker completes despite cancellation. The bridge must retire this
	// exact prepared revision without issuing activation.
	if ( bridge.acknowledgePrepared( ticket, true ) != StreamingOk || !pump( bridge ) || provider.nRetire != 1 ) {
		return false;
	}
	if ( coordinator.getStats().nRetiring != 0 ) {
		return false;
	}
	provider.bAcceptRetire = true;
	if ( !pump( bridge ) || provider.nRetire != 2 || bridge.acknowledgeRetired( ticket ) != StreamingOk ) {
		return false;
	}
	return bridge.shutdown() == StreamingOk && coordinator.shutdown() == StreamingOk;
}

static bool testActivationCancelledAndFailure( void ) noexcept
{
	alignas( 64 ) uint8_t szTickets[4096] = {};
	alignas( 64 ) uint8_t szBridge[4096] = {};
	SIRStreamingCoordinator coordinator;
	SIRStreamingProviderBridge bridge;
	SIRTestProviderState provider = { 0, 0, 0, 0, 0, true, true, true, true };
	if ( coordinator.initialize( szTickets, sizeof( szTickets ), 1 ) != StreamingOk ||
	     bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), makeCallbacks( provider ) ) != StreamingOk ) {
		return false;
	}

	SIRStreamingTicket ticket = {};
	if ( coordinator.submit( makeDemand( 8, StreamingTargetActive ), &ticket ) != StreamingOk || !pump( bridge ) ) {
		return false;
	}
	if ( bridge.acknowledgePrepared( ticket, true ) != StreamingOk || !pump( bridge ) ) {
		return false;
	}
	if ( coordinator.cancel( ticket ) != StreamingOk || !pump( bridge ) || provider.nRetire != 0 ) {
		return false;
	}
	if ( bridge.acknowledgeActivated( ticket, true ) != StreamingOk || !pump( bridge ) || provider.nRetire != 1 ) {
		return false;
	}
	if ( coordinator.getStats().nActive != 0 || bridge.acknowledgeRetired( ticket ) != StreamingOk ) {
		return false;
	}

	SIRStreamingTicket next = {};
	if ( coordinator.submit( makeDemand( 9, StreamingTargetActive ), &next ) != StreamingOk || next.nSlot != ticket.nSlot ||
	     next.nGeneration == ticket.nGeneration ) {
		return false;
	}
	if ( bridge.acknowledgePrepared( ticket, true ) != StreamingStaleTicket || !pump( bridge ) ) {
		return false;
	}
	if ( bridge.acknowledgePrepared( next, true ) != StreamingOk || !pump( bridge ) ||
	     bridge.acknowledgeActivated( next, false ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.getStats().nFailed != 1 || !pump( bridge ) || bridge.acknowledgeRetired( next ) != StreamingOk ) {
		return false;
	}
	return bridge.shutdown() == StreamingOk && coordinator.shutdown() == StreamingOk;
}

static bool testBusyAndSlotEnumeration( void ) noexcept
{
	alignas( 64 ) uint8_t szTickets[4096] = {};
	alignas( 64 ) uint8_t szBridge[4096] = {};
	SIRStreamingCoordinator coordinator;
	SIRStreamingProviderBridge bridge;
	SIRTestProviderState provider = { 0, 0, 0, 0, 0, false, true, true, true };
	if ( coordinator.initialize( szTickets, sizeof( szTickets ), 2 ) != StreamingOk ) {
		return false;
	}
	const SIRStreamingProviderCallbacks callbacks = makeCallbacks( provider );
	if ( bridge.initialize( &coordinator, szBridge + 1, sizeof( szBridge ) - 1, callbacks ) != StreamingInvalidArgument ||
	     bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), callbacks ) != StreamingOk ) {
		return false;
	}

	SIRStreamingTicket ticketA = {};
	SIRStreamingTicket ticketB = {};
	if ( coordinator.submit( makeDemand( 10, StreamingTargetPrepared ), &ticketA ) != StreamingOk ||
	     coordinator.submit( makeDemand( 11, StreamingTargetPrepared ), &ticketB ) != StreamingOk ) {
		return false;
	}
	if ( bridge.pump( 0, nullptr ) != StreamingInvalidArgument ) {
		return false;
	}
	SIRStreamingTicket enumerated = {};
	SIRStreamingSnapshot snapshot = {};
	if ( coordinator.querySlot( 2, &enumerated, &snapshot ) != StreamingInvalidArgument ||
	     coordinator.querySlot( 0, &enumerated, &snapshot ) != StreamingOk ) {
		return false;
	}
	if ( !pump( bridge ) || !pump( bridge ) || provider.nPrepare != 2 ) {
		return false;
	}
	provider.bAcceptPrepare = true;
	if ( !pump( bridge ) || !pump( bridge ) || provider.nPrepare != 4 ) {
		return false;
	}
	if ( bridge.acknowledgePrepared( ticketA, false ) != StreamingOk ||
	     bridge.acknowledgePrepared( ticketB, true ) != StreamingOk || !pump( bridge, 2 ) ) {
		return false;
	}
	if ( provider.nRetire != 1 || coordinator.getStats().nPrepared != 1 ) {
		return false;
	}
	if ( coordinator.cancel( ticketB ) != StreamingOk || !pump( bridge, 2 ) || provider.nRetire != 2 ) {
		return false;
	}
	if ( bridge.acknowledgeRetired( ticketA ) != StreamingOk || bridge.acknowledgeRetired( ticketB ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.querySlot( 0, &enumerated, &snapshot ) != StreamingNotReady ) {
		return false;
	}
	return bridge.shutdown() == StreamingOk && coordinator.shutdown() == StreamingOk;
}

static bool testDowngradeDuringActivation( void ) noexcept
{
	alignas( 64 ) uint8_t szTickets[4096] = {};
	alignas( 64 ) uint8_t szBridge[4096] = {};
	SIRStreamingCoordinator coordinator;
	SIRStreamingProviderBridge bridge;
	SIRTestProviderState provider = { 0, 0, 0, 0, 0, true, true, true, true };
	if ( coordinator.initialize( szTickets, sizeof( szTickets ), 1 ) != StreamingOk ||
	     bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), makeCallbacks( provider ) ) != StreamingOk ) {
		return false;
	}

	SIRStreamingTicket ticket = {};
	SIRStreamingDemand demand = makeDemand( 90, StreamingTargetActive );
	if ( coordinator.submit( demand, &ticket ) != StreamingOk || !pump( bridge ) ) {
		return false;
	}
	if ( bridge.acknowledgePrepared( ticket, true ) != StreamingOk || !pump( bridge ) ) {
		return false;
	}

	demand.nRequestEpoch = 2;
	demand.eTarget = StreamingTargetPrepared;
	if ( coordinator.updateDemand( ticket, demand ) != StreamingOk ||
	     bridge.acknowledgeActivated( ticket, true ) != StreamingOk ) {
		return false;
	}
	SIRStreamingSnapshot snapshot = {};
	if ( coordinator.query( ticket, &snapshot ) != StreamingOk || !snapshot.bCancellationRequested ||
	     snapshot.eStage != StreamingStagePrepared ) {
		return false;
	}
	if ( !pump( bridge ) || provider.nRetire != 1 || bridge.acknowledgeRetired( ticket ) != StreamingOk ) {
		return false;
	}
	return bridge.shutdown() == StreamingOk && coordinator.shutdown() == StreamingOk;
}

static bool reconcileWorldSource( SIRWorldPartition& partition, SIRStreamingDemandReconciler& reconciler,
                                  const SIRWorldStreamingSource& source, uint32_t nEpoch, uint32_t nExpected, uint32_t nSubmitted,
                                  uint32_t nCancelled, SIRStreamingDemand *pDemands ) noexcept
{
	uint32_t nRequired = 0;
	SIRStreamingReconcileStats stats = {};
	if ( partition.gather( &source, 1, 0, nEpoch, pDemands, 2, &nRequired ) != SIR_WORLD_PARTITION_OK || nRequired != nExpected ) {
		return false;
	}
	if ( reconciler.reconcile( pDemands, nRequired, nEpoch, &stats ) != StreamingOk ) {
		return false;
	}
	return stats.nSubmitted == nSubmitted && stats.nCancelled == nCancelled;
}

static bool testPartitionReconcileBridge( void ) noexcept
{
	alignas( 64 ) uint8_t szTickets[4096] = {};
	alignas( 64 ) uint8_t szBridge[4096] = {};
	alignas( 64 ) uint8_t szReconcile[4096] = {};
	alignas( 64 ) uint8_t szWorld[4096] = {};
	SIRStreamingCoordinator coordinator;
	SIRStreamingProviderBridge bridge;
	SIRStreamingDemandReconciler reconciler;
	SIRWorldPartition partition;
	SIRTestProviderState provider = { 0, 0, 0, 0, 0, true, true, true, true };
	const SIRWorldPartitionConfig config = { 7, 33, 1, 2, false };
	const SIRWorldCellDescriptor szCells[2] = { { 11, 0, 0, 0, 0, 0 }, { 12, 0, 1, 0, 0, 0 } };
	if ( coordinator.initialize( szTickets, sizeof( szTickets ), 2 ) != StreamingOk ||
	     reconciler.initialize( &coordinator, szReconcile, sizeof( szReconcile ), 2, 33, 1 ) != StreamingOk ) {
		return false;
	}
	if ( bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), makeCallbacks( provider ) ) != StreamingOk ||
	     partition.initialize( szWorld, sizeof( szWorld ), config, szCells ) != SIR_WORLD_PARTITION_OK ) {
		return false;
	}

	SIRWorldStreamingSource source = {};
	source.nSourceId = 1;
	source.nGeneration = 1;
	source.eTarget = StreamingTargetActive;
	source.nPriority = 100;
	SIRStreamingDemand szDemands[2] = {};
	if ( !reconcileWorldSource( partition, reconciler, source, 1, 1, 1, 0, szDemands ) ) {
		return false;
	}

	SIRStreamingTicket first = {};
	if ( reconciler.findTicket( szDemands[0].keyUnit, &first ) != StreamingOk || !pump( bridge, 2 ) ) {
		return false;
	}
	if ( bridge.acknowledgePrepared( first, true ) != StreamingOk || !pump( bridge, 2 ) ||
	     bridge.acknowledgeActivated( first, true ) != StreamingOk ) {
		return false;
	}

	source.iGridX = 1;
	if ( !reconcileWorldSource( partition, reconciler, source, 2, 1, 1, 1, szDemands ) ) {
		return false;
	}
	SIRStreamingTicket second = {};
	if ( reconciler.findTicket( szDemands[0].keyUnit, &second ) != StreamingOk || !pump( bridge, 2 ) ) {
		return false;
	}
	if ( provider.nRetire != 1 || provider.nPrepare != 2 || bridge.acknowledgeRetired( first ) != StreamingOk ) {
		return false;
	}
	if ( bridge.acknowledgePrepared( second, true ) != StreamingOk || !pump( bridge, 2 ) ||
	     bridge.acknowledgeActivated( second, true ) != StreamingOk ) {
		return false;
	}

	source.iGridX = 100;
	if ( !reconcileWorldSource( partition, reconciler, source, 3, 0, 0, 1, szDemands ) || !pump( bridge, 2 ) ||
	     bridge.acknowledgeRetired( second ) != StreamingOk ) {
		return false;
	}
	if ( reconciler.shutdown() != StreamingOk || bridge.shutdown() != StreamingOk ||
	     coordinator.shutdown() != StreamingOk ) {
		return false;
	}
	partition.shutdown();
	return true;
}

static bool testOutOfBandReleaseFailsClosed( void ) noexcept
{
	alignas( 64 ) uint8_t szTickets[4096] = {};
	alignas( 64 ) uint8_t szBridge[4096] = {};
	SIRStreamingCoordinator coordinator;
	SIRStreamingProviderBridge bridge;
	SIRTestProviderState provider = { 0, 0, 0, 0, 0, true, true, true, true };
	if ( coordinator.initialize( szTickets, sizeof( szTickets ), 1 ) != StreamingOk ||
	     bridge.initialize( &coordinator, szBridge, sizeof( szBridge ), makeCallbacks( provider ) ) != StreamingOk ) {
		return false;
	}

	SIRStreamingTicket ticket = {};
	if ( coordinator.submit( makeDemand( 50, StreamingTargetActive ), &ticket ) != StreamingOk || !pump( bridge ) ) {
		return false;
	}
	// Deliberate invalid external mutation: a provider still holds its job.
	// Shutdown must not free the bridge storage after this bypass.
	if ( coordinator.advance( ticket, StreamingStagePrepared ) != StreamingOk ||
	     coordinator.advance( ticket, StreamingStageRetiring ) != StreamingOk ||
	     coordinator.advance( ticket, StreamingStageEmpty ) != StreamingOk ) {
		return false;
	}
	SIRStreamingTicket reused = {};
	if ( coordinator.submit( makeDemand( 51, StreamingTargetActive ), &reused ) != StreamingOk || !pump( bridge ) ||
	     provider.nPrepare != 1 ) {
		return false;
	}
	if ( coordinator.cancel( reused ) != StreamingOk ) {
		return false;
	}
	return bridge.shutdown() == StreamingBusy;
}

int main( void )
{
	if ( !testPrepareActivateRetire() ) {
		fprintf( stderr, "testPrepareActivateRetire failed\n" );
		return 1;
	}
	if ( !testCancellationDuringPrepare() ) {
		fprintf( stderr, "testCancellationDuringPrepare failed\n" );
		return 2;
	}
	if ( !testActivationCancelledAndFailure() ) {
		fprintf( stderr, "testActivationCancelledAndFailure failed\n" );
		return 3;
	}
	if ( !testBusyAndSlotEnumeration() ) {
		fprintf( stderr, "testBusyAndSlotEnumeration failed\n" );
		return 4;
	}
	if ( !testDowngradeDuringActivation() ) {
		fprintf( stderr, "testDowngradeDuringActivation failed\n" );
		return 5;
	}
	if ( !testPartitionReconcileBridge() ) {
		fprintf( stderr, "testPartitionReconcileBridge failed\n" );
		return 6;
	}
	if ( !testOutOfBandReleaseFailsClosed() ) {
		fprintf( stderr, "testOutOfBandReleaseFailsClosed failed\n" );
		return 7;
	}
	return 0;
}
