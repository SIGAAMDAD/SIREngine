#include <Streaming/SIRStreamingCoordinator.h>

#include <stdint.h>

static SIRStreamingDemand makeDemand( uint64_t nUnitId, uint64_t nConsumerId ) noexcept
{
	SIRStreamingDemand demand = {};
	demand.keyUnit.nContainerId = 12;
	demand.keyUnit.nUnitId = nUnitId;
	demand.keyUnit.nManifestGeneration = 3;
	demand.keyUnit.eKind = StreamingUnitWorldCell;
	demand.nConsumerId = nConsumerId;
	demand.nConsumerGeneration = 1;
	demand.nRequestEpoch = 1;
	demand.nDeadlineTick = 60;
	demand.nPriority = 100;
	demand.eTarget = StreamingTargetActive;
	return demand;
}

static bool testLifecycle( void ) noexcept
{
	alignas( 64 ) uint8_t szStorage[4096] = {};
	SIRStreamingCoordinator coordinator;
	if ( coordinator.requiredBytes( 2 ) > sizeof( szStorage ) ) {
		return false;
	}
	if ( coordinator.initialize( szStorage + 1, sizeof( szStorage ) - 1, 2 ) != StreamingInvalidArgument ) {
		return false;
	}
	if ( coordinator.initialize( szStorage, sizeof( szStorage ), 2 ) != StreamingOk ) {
		return false;
	}

	SIRStreamingTicket first = {};
	SIRStreamingDemand demand = makeDemand( 200, 7 );
	if ( coordinator.submit( demand, &first ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.submit( demand, &first ) != StreamingDuplicate ) {
		return false;
	}

	SIRStreamingSnapshot snapshot = {};
	if ( coordinator.advance( first, StreamingStageActive ) != StreamingInvalidTransition ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStagePreparing ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStagePrepared ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStageActive ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.query( first, &snapshot ) != StreamingOk || snapshot.eStage != StreamingStageActive ) {
		return false;
	}
	if ( coordinator.shutdown() != StreamingBusy ) {
		return false;
	}
	if ( coordinator.cancel( first ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStageRetiring ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStageEmpty ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.query( first, &snapshot ) != StreamingStaleTicket ) {
		return false;
	}
	return coordinator.shutdown() == StreamingOk;
}

static bool testCancellationAndCapacity( void ) noexcept
{
	alignas( 64 ) uint8_t szStorage[4096] = {};
	SIRStreamingCoordinator coordinator;
	if ( coordinator.initialize( szStorage, sizeof( szStorage ), 2 ) != StreamingOk ) {
		return false;
	}

	SIRStreamingDemand demand = makeDemand( 30, 1 );
	SIRStreamingTicket first = {};
	SIRStreamingTicket second = {};
	if ( coordinator.submit( demand, &first ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStagePreparing ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.cancel( first ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStageActive ) != StreamingInvalidTransition ) {
		return false;
	}
	if ( coordinator.getStats().nCancellationPending != 1 ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStagePrepared ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStageActive ) != StreamingInvalidTransition ) {
		return false;
	}

	demand.nConsumerId = 2;
	if ( coordinator.submit( demand, &second ) != StreamingOk ) {
		return false;
	}
	demand.nConsumerId = 3;
	SIRStreamingTicket rejected = {};
	if ( coordinator.submit( demand, &rejected ) != StreamingOutOfCapacity ) {
		return false;
	}
	if ( coordinator.cancel( second ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.cancel( second ) != StreamingStaleTicket ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStageRetiring ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStageEmpty ) != StreamingOk ) {
		return false;
	}
	return coordinator.shutdown() == StreamingOk;
}

static bool testGenerationAndTarget( void ) noexcept
{
	alignas( 64 ) uint8_t szStorage[4096] = {};
	SIRStreamingCoordinator coordinator;
	if ( coordinator.initialize( szStorage, sizeof( szStorage ), 1 ) != StreamingOk ) {
		return false;
	}

	SIRStreamingTicket first = {};
	SIRStreamingTicket second = {};
	SIRStreamingDemand demand = makeDemand( 1, 1 );
	demand.eTarget = StreamingTargetPrepared;
	if ( coordinator.submit( demand, &first ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStagePreparing ) != StreamingOk ||
	     coordinator.advance( first, StreamingStagePrepared ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStageActive ) != StreamingInvalidTransition ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStageRetiring ) != StreamingOk ||
	     coordinator.advance( first, StreamingStageEmpty ) != StreamingOk ) {
		return false;
	}
	demand.nConsumerId = 2;
	if ( coordinator.submit( demand, &second ) != StreamingOk ) {
		return false;
	}
	if ( first.nSlot != second.nSlot || first.nGeneration == second.nGeneration ) {
		return false;
	}
	if ( coordinator.cancel( first ) != StreamingStaleTicket ) {
		return false;
	}
	if ( coordinator.cancel( second ) != StreamingOk ) {
		return false;
	}
	return coordinator.shutdown() == StreamingOk;
}

static bool testIndependentConsumersAndFailure( void ) noexcept
{
	alignas( 64 ) uint8_t szStorage[4096] = {};
	SIRStreamingCoordinator coordinator;
	if ( coordinator.initialize( szStorage, sizeof( szStorage ), 2 ) != StreamingOk ) {
		return false;
	}

	SIRStreamingDemand demand = makeDemand( 800, 21 );
	SIRStreamingTicket first = {};
	SIRStreamingTicket second = {};
	if ( coordinator.submit( demand, &first ) != StreamingOk ) {
		return false;
	}

	demand.nConsumerId = 22;
	if ( coordinator.submit( demand, &second ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.getStats().nOccupied != 2 ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStagePreparing ) != StreamingOk ||
	     coordinator.advance( first, StreamingStageFailed ) != StreamingOk ) {
		return false;
	}
	if ( coordinator.advance( first, StreamingStageRetiring ) != StreamingOk ||
	     coordinator.advance( first, StreamingStageEmpty ) != StreamingOk ) {
		return false;
	}

	SIRStreamingSnapshot snapshot = {};
	if ( coordinator.query( second, &snapshot ) != StreamingOk || snapshot.eStage != StreamingStageQueued ) {
		return false;
	}
	if ( coordinator.cancel( second ) != StreamingOk ) {
		return false;
	}

	demand.nRequestEpoch = 0;
	if ( coordinator.submit( demand, &second ) != StreamingInvalidArgument ) {
		return false;
	}
	return coordinator.shutdown() == StreamingOk;
}

int main( void )
{
	if ( !testLifecycle() ) {
		return 1;
	}
	if ( !testCancellationAndCapacity() ) {
		return 2;
	}
	if ( !testGenerationAndTarget() ) {
		return 3;
	}
	if ( !testIndependentConsumersAndFailure() ) {
		return 4;
	}
	return 0;
}
