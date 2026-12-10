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
#include <World/Partition/SIRWorldPartition.h>

static SIRStreamingDemand makeReconcileDemand( uint64_t nUnitId, uint32_t nEpoch, sirStreamingTarget_t eTarget ) noexcept
{
	SIRStreamingDemand demand = {};
	demand.keyUnit.nContainerId = 12;
	demand.keyUnit.nUnitId = nUnitId;
	demand.keyUnit.nManifestGeneration = 1;
	demand.keyUnit.eKind = StreamingUnitWorldCell;
	demand.nConsumerId = 90;
	demand.nConsumerGeneration = 1;
	demand.nRequestEpoch = nEpoch;
	demand.nDeadlineTick = 100;
	demand.nPriority = 3;
	demand.eTarget = eTarget;
	return demand;
}

static bool testStableTicketAndQueuedReconciliation( void ) noexcept
{
	alignas( 64 ) uint8_t szCoordinator[8192] = {};
	alignas( 64 ) uint8_t szLedger[8192] = {};
	SIRStreamingCoordinator coordinator;
	SIRStreamingDemandReconciler reconciler;
	if ( coordinator.initialize( szCoordinator, sizeof( szCoordinator ), 3 ) != StreamingOk ) {
		return false;
	}
	if ( reconciler.initialize( &coordinator, szLedger, sizeof( szLedger ), 3, 90, 1 ) != StreamingOk ) {
		return false;
	}

	SIRStreamingDemand demands[2] = { makeReconcileDemand( 2, 1, StreamingTargetActive ),
	                                    makeReconcileDemand( 3, 1, StreamingTargetActive ) };
	SIRStreamingReconcileStats stats = {};
	if ( reconciler.reconcile( demands, 2, 1, &stats ) != StreamingOk || stats.nSubmitted != 2 || stats.nTracked != 2 ) {
		return false;
	}
	SIRStreamingTicket a = {};
	if ( reconciler.findTicket( demands[0].keyUnit, &a ) != StreamingOk ) {
		return false;
	}

	demands[0].nRequestEpoch = 2;
	demands[0].nPriority = 70;
	demands[0].nDeadlineTick = 6;
	if ( reconciler.reconcile( demands, 1, 2, &stats ) != StreamingOk || stats.nUpdated != 1 || stats.nCancelled != 1 ||
	     stats.nTracked != 1 ) {
		return false;
	}
	SIRStreamingTicket preserved = {};
	SIRStreamingSnapshot snapshot = {};
	if ( reconciler.findTicket( demands[0].keyUnit, &preserved ) != StreamingOk ) {
		return false;
	}
	if ( a.nSlot != preserved.nSlot || a.nGeneration != preserved.nGeneration ) {
		return false;
	}
	if ( coordinator.query( a, &snapshot ) != StreamingOk || snapshot.demand.nPriority != 70 || snapshot.demand.nDeadlineTick != 6 ||
	     snapshot.demand.nRequestEpoch != 2 ) {
		return false;
	}

	demands[0].nRequestEpoch = 3;
	demands[1].nRequestEpoch = 3;
	if ( reconciler.reconcile( demands, 2, 3, &stats ) != StreamingOk || stats.nSubmitted != 1 || stats.nTracked != 2 ) {
		return false;
	}
	if ( reconciler.reconcile( demands, 2, 3, &stats ) != StreamingInvalidArgument ) {
		return false;
	}
	if ( reconciler.reconcile( nullptr, 0, 4, &stats ) != StreamingOk || stats.nTracked != 0 || stats.nCancelled != 2 ) {
		return false;
	}
	return reconciler.shutdown() == StreamingOk && coordinator.shutdown() == StreamingOk;
}

static bool testInFlightCancelReentry( void ) noexcept
{
	alignas( 64 ) uint8_t szCoordinator[8192] = {};
	alignas( 64 ) uint8_t szLedger[8192] = {};
	SIRStreamingCoordinator coordinator;
	SIRStreamingDemandReconciler reconciler;
	if ( coordinator.initialize( szCoordinator, sizeof( szCoordinator ), 2 ) != StreamingOk ||
	     reconciler.initialize( &coordinator, szLedger, sizeof( szLedger ), 2, 90, 1 ) != StreamingOk ) {
		return false;
	}

	SIRStreamingDemand demand = makeReconcileDemand( 1, 1, StreamingTargetActive );
	SIRStreamingReconcileStats stats = {};
	if ( reconciler.reconcile( &demand, 1, 1, &stats ) != StreamingOk ) {
		return false;
	}
	SIRStreamingTicket first = {};
	if ( reconciler.findTicket( demand.keyUnit, &first ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStagePreparing ) != StreamingOk ) {
		return false;
	}
	if ( reconciler.reconcile( nullptr, 0, 2, &stats ) != StreamingOk || stats.nRetirePending != 1 ) {
		return false;
	}
	if ( reconciler.shutdown() != StreamingBusy ) {
		return false;
	}

	demand.nRequestEpoch = 3;
	if ( reconciler.reconcile( &demand, 1, 3, &stats ) != StreamingOk || stats.nDeferred != 1 || stats.nSubmitted != 0 ) {
		return false;
	}
	SIRStreamingSnapshot snapshot = {};
	if ( coordinator.query( first, &snapshot ) != StreamingOk || !snapshot.bCancellationRequested ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStagePrepared ) != StreamingOk ||
	     coordinator.advance( first, StreamingStageActive ) != StreamingInvalidTransition ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStageRetiring ) != StreamingOk ||
	     coordinator.advance( first, StreamingStageEmpty ) != StreamingOk ) {
		return false;
	}

	demand.nRequestEpoch = 4;
	if ( reconciler.reconcile( &demand, 1, 4, &stats ) != StreamingOk || stats.nSubmitted != 1 || stats.nDeferred != 0 ) {
		return false;
	}
	SIRStreamingTicket second = {};
	if ( reconciler.findTicket( demand.keyUnit, &second ) != StreamingOk || first.nSlot != second.nSlot ||
	     first.nGeneration == second.nGeneration ) {
		return false;
	}
	if ( reconciler.reconcile( nullptr, 0, 5, &stats ) != StreamingOk || stats.nTracked != 0 ) {
		return false;
	}
	return reconciler.shutdown() == StreamingOk && coordinator.shutdown() == StreamingOk;
}

static bool testDemotionAndPromotion( void ) noexcept
{
	alignas( 64 ) uint8_t szCoordinator[8192] = {};
	alignas( 64 ) uint8_t szLedger[8192] = {};
	SIRStreamingCoordinator coordinator;
	SIRStreamingDemandReconciler reconciler;
	if ( coordinator.initialize( szCoordinator, sizeof( szCoordinator ), 2 ) != StreamingOk ||
	     reconciler.initialize( &coordinator, szLedger, sizeof( szLedger ), 2, 90, 1 ) != StreamingOk ) {
		return false;
	}

	SIRStreamingDemand demand = makeReconcileDemand( 77, 1, StreamingTargetPrepared );
	SIRStreamingReconcileStats stats = {};
	if ( reconciler.reconcile( &demand, 1, 1, &stats ) != StreamingOk ) {
		return false;
	}
	SIRStreamingTicket first = {};
	if ( reconciler.findTicket( demand.keyUnit, &first ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStagePreparing ) != StreamingOk ||
	     coordinator.advance( first, StreamingStagePrepared ) != StreamingOk ) {
		return false;
	}

	demand.nRequestEpoch = 2;
	demand.eTarget = StreamingTargetActive;
	if ( reconciler.reconcile( &demand, 1, 2, &stats ) != StreamingOk || stats.nUpdated != 1 ||
	     coordinator.advance( first, StreamingStageActive ) != StreamingOk ) {
		return false;
	}

	demand.nRequestEpoch = 3;
	demand.eTarget = StreamingTargetPrepared;
	if ( reconciler.reconcile( &demand, 1, 3, &stats ) != StreamingOk || stats.nCancelled != 1 || stats.nDeferred != 1 ||
	     stats.nRetirePending != 1 ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStageRetiring ) != StreamingOk ||
	     coordinator.advance( first, StreamingStageEmpty ) != StreamingOk ) {
		return false;
	}
	demand.nRequestEpoch = 4;
	if ( reconciler.reconcile( &demand, 1, 4, &stats ) != StreamingOk || stats.nSubmitted != 1 ) {
		return false;
	}
	SIRStreamingTicket second = {};
	if ( reconciler.findTicket( demand.keyUnit, &second ) != StreamingOk || second.nGeneration == first.nGeneration ) {
		return false;
	}
	if ( reconciler.reconcile( nullptr, 0, 5, &stats ) != StreamingOk ) {
		return false;
	}
	return reconciler.shutdown() == StreamingOk && coordinator.shutdown() == StreamingOk;
}

static bool testAtomicInputAndCapacity( void ) noexcept
{
	alignas( 64 ) uint8_t szCoordinator[8192] = {};
	alignas( 64 ) uint8_t szLedger[8192] = {};
	SIRStreamingCoordinator coordinator;
	SIRStreamingDemandReconciler reconciler;
	if ( coordinator.initialize( szCoordinator, sizeof( szCoordinator ), 1 ) != StreamingOk ||
	     reconciler.initialize( &coordinator, szLedger, sizeof( szLedger ), 1, 90, 1 ) != StreamingOk ) {
		return false;
	}

	SIRStreamingDemand demands[2] = { makeReconcileDemand( 3, 1, StreamingTargetActive ),
	                                    makeReconcileDemand( 4, 1, StreamingTargetActive ) };
	SIRStreamingReconcileStats stats = {};
	if ( reconciler.reconcile( demands, 2, 1, &stats ) != StreamingOutOfCapacity || coordinator.getStats().nOccupied != 0 ) {
		return false;
	}
	demands[0].nConsumerId = 17;
	if ( reconciler.reconcile( demands, 1, 1, &stats ) != StreamingInvalidArgument || coordinator.getStats().nOccupied != 0 ) {
		return false;
	}
	demands[0].nConsumerId = 90;
	if ( reconciler.reconcile( demands, 1, 1, &stats ) != StreamingOk || coordinator.getStats().nOccupied != 1 ) {
		return false;
	}

	demands[0].nRequestEpoch = 2;
	if ( reconciler.reconcile( demands, 1, 2, &stats ) != StreamingOk ) {
		return false;
	}
	SIRStreamingTicket ticket = {};
	if ( reconciler.findTicket( demands[0].keyUnit, &ticket ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.updateDemand( ticket, makeReconcileDemand( 88, 4, StreamingTargetActive ) ) != StreamingInvalidArgument ) {
		return false;
	}
	if ( coordinator.updateDemand( ticket, makeReconcileDemand( 3, 1, StreamingTargetActive ) ) != StreamingInvalidArgument ) {
		return false;
	}
	if ( reconciler.reconcile( nullptr, 0, 3, &stats ) != StreamingOk || stats.nTracked != 0 ) {
		return false;
	}
	return reconciler.shutdown() == StreamingOk && coordinator.shutdown() == StreamingOk;
}

static bool testWorldPartitionEndToEndDemand( void ) noexcept
{
	alignas( 64 ) uint8_t szCoordinator[8192] = {};
	alignas( 64 ) uint8_t szLedger[8192] = {};
	alignas( 64 ) uint8_t szWorld[8192] = {};
	const SIRWorldPartitionConfig config = { 12, 90, 1, 3, false };
	const SIRWorldCellDescriptor cells[3] = { { 12, 0, 0, 0, 0, 0 }, { 13, 0, 1, 0, 0, 0 }, { 14, 0, 2, 0, 0, 0 } };
	SIRWorldPartition partition;
	SIRStreamingCoordinator coordinator;
	SIRStreamingDemandReconciler reconciler;
	if ( partition.initialize( szWorld, sizeof( szWorld ), config, cells ) != SIR_WORLD_PARTITION_OK ) {
		return false;
	}
	if ( coordinator.initialize( szCoordinator, sizeof( szCoordinator ), 3 ) != StreamingOk ||
	     reconciler.initialize( &coordinator, szLedger, sizeof( szLedger ), 3, 90, 1 ) != StreamingOk ) {
		return false;
	}

	SIRWorldStreamingSource source = {};
	source.nSourceId = 1;
	source.nGeneration = 1;
	source.iGridX = 0;
	source.nRadiusCells = 0;
	source.eTarget = StreamingTargetActive;
	SIRStreamingDemand demands[3] = {};
	uint32_t nCount = 0;
	SIRStreamingReconcileStats stats = {};
	if ( partition.gather( &source, 1, 0, 1, demands, 3, &nCount ) != SIR_WORLD_PARTITION_OK || nCount != 1 ) {
		return false;
	}
	if ( reconciler.reconcile( demands, nCount, 1, &stats ) != StreamingOk || stats.nSubmitted != 1 ) {
		return false;
	}

	source.iGridX = 1;
	if ( partition.gather( &source, 1, 0, 2, demands, 3, &nCount ) != SIR_WORLD_PARTITION_OK || nCount != 1 ) {
		return false;
	}
	if ( reconciler.reconcile( demands, nCount, 2, &stats ) != StreamingOk || stats.nSubmitted != 1 || stats.nCancelled != 1 ||
	     coordinator.getStats().nOccupied != 1 ) {
		return false;
	}
	if ( reconciler.reconcile( nullptr, 0, 3, &stats ) != StreamingOk || stats.nTracked != 0 ) {
		return false;
	}
	partition.shutdown();
	return reconciler.shutdown() == StreamingOk && coordinator.shutdown() == StreamingOk;
}

static bool testPendingCapacityAndDuplicateSet( void ) noexcept
{
	alignas( 64 ) uint8_t szCoordinator[8192] = {};
	alignas( 64 ) uint8_t szLedger[8192] = {};
	SIRStreamingCoordinator coordinator;
	SIRStreamingDemandReconciler reconciler;
	if ( coordinator.initialize( szCoordinator, sizeof( szCoordinator ), 2 ) != StreamingOk ||
	     reconciler.initialize( &coordinator, szLedger, sizeof( szLedger ), 2, 90, 1 ) != StreamingOk ) {
		return false;
	}

	SIRStreamingDemand demands[2] = { makeReconcileDemand( 1, 1, StreamingTargetActive ),
	                                    makeReconcileDemand( 2, 1, StreamingTargetActive ) };
	SIRStreamingReconcileStats stats = {};
	if ( reconciler.reconcile( demands, 2, 1, &stats ) != StreamingOk || stats.nSubmitted != 2 ) {
		return false;
	}
	SIRStreamingTicket pinned = {};
	if ( reconciler.findTicket( demands[1].keyUnit, &pinned ) != StreamingOk ||
	     coordinator.advance( pinned, StreamingStagePreparing ) != StreamingOk ) {
		return false;
	}

	demands[0].nRequestEpoch = 2;
	demands[1] = makeReconcileDemand( 3, 2, StreamingTargetActive );
	if ( reconciler.reconcile( demands, 2, 2, &stats ) != StreamingOk || stats.nCancelled != 1 || stats.nDeferred != 1 ||
	     stats.nTracked != 2 || stats.nRetirePending != 1 ) {
		return false;
	}
	if ( coordinator.getStats().nCancellationPending != 1 ) {
		return false;
	}

	demands[0].nRequestEpoch = 3;
	demands[1].nRequestEpoch = 3;
	if ( reconciler.reconcile( demands, 2, 3, &stats ) != StreamingOk || stats.nDeferred != 1 || stats.nSubmitted != 0 ) {
		return false;
	}
	if ( coordinator.advance( pinned, StreamingStagePrepared ) != StreamingOk ||
	     coordinator.advance( pinned, StreamingStageRetiring ) != StreamingOk ||
	     coordinator.advance( pinned, StreamingStageEmpty ) != StreamingOk ) {
		return false;
	}

	demands[0].nRequestEpoch = 4;
	demands[1].nRequestEpoch = 4;
	if ( reconciler.reconcile( demands, 2, 4, &stats ) != StreamingOk || stats.nSubmitted != 1 || stats.nDeferred != 0 ) {
		return false;
	}
	SIRStreamingDemand duplicate[2] = { demands[0], demands[0] };
	duplicate[0].nRequestEpoch = 5;
	duplicate[1].nRequestEpoch = 5;
	if ( reconciler.reconcile( duplicate, 2, 5, &stats ) != StreamingDuplicate || coordinator.getStats().nOccupied != 2 ) {
		return false;
	}
	if ( reconciler.reconcile( nullptr, 0, 5, &stats ) != StreamingOk || stats.nTracked != 0 || stats.nCancelled != 2 ) {
		return false;
	}
	return reconciler.shutdown() == StreamingOk && coordinator.shutdown() == StreamingOk;
}

int main( void )
{
	if ( !testStableTicketAndQueuedReconciliation() ) {
		return 1;
	}
	if ( !testInFlightCancelReentry() ) {
		return 2;
	}
	if ( !testDemotionAndPromotion() ) {
		return 3;
	}
	if ( !testAtomicInputAndCapacity() ) {
		return 4;
	}
	if ( !testWorldPartitionEndToEndDemand() ) {
		return 5;
	}
	if ( !testPendingCapacityAndDuplicateSet() ) {
		return 6;
	}
	return 0;
}
