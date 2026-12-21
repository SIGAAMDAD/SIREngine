#include <Core/Scheduling/SIRTimelineCoordinator.h>

static bool sirTestFixedStepLifecycle( void ) noexcept
{
	SIRTimelineCoordinator timeline;
	const SIRTimelineConfig config = { UINT64_C( 10000000 ), 4, 1 };
	if ( !timeline.init( config ) || !timeline.beginSimulation( UINT64_C( 10000000 ) ) ) {
		return false;
	}
	if ( !timeline.canAdvanceFixed() || !timeline.completeFixedStep() || !timeline.publishFrame() ) {
		return false;
	}
	SIRTimelineSnapshot snapshot{};
	return timeline.getSnapshot( &snapshot ) && snapshot.nFrame == 1 && snapshot.nSimulationTick == 1 && snapshot.nPublicationRevision == 1;
}

static bool sirTestCancelledStepDoesNotPublish( void ) noexcept
{
	SIRTimelineCoordinator timeline;
	const SIRTimelineConfig config = { UINT64_C( 10000000 ), 1, 0 };
	if ( !timeline.init( config ) || !timeline.beginSimulation( UINT64_C( 10000000 ) ) || !timeline.canAdvanceFixed() ) {
		return false;
	}
	timeline.cancelFrame();
	SIRTimelineSnapshot snapshot{};
	return timeline.getSnapshot( &snapshot ) && snapshot.nFrame == 0 && snapshot.nSimulationTick == 0 && snapshot.nPublicationRevision == 0;
}

int main( void )
{
	return sirTestFixedStepLifecycle() && sirTestCancelledStepDoesNotPublish() ? 0 : 1;
}
