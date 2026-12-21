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

#include <Core/Scheduling/SIRTimelineCoordinator.h>
#include <limits.h>

SIRTimelineCoordinator::SIRTimelineCoordinator( void ) noexcept
	: m_nPublishedFrame( 0 ), m_nPresentedFrame( 0 ), m_Config{}, m_nTick( 0 ), m_nRevision( 0 ), m_nAccumulatorNs( 0 ), m_nFrameTimeNs( 0 ), m_nDroppedTimeNs( 0 ),
	  m_nPendingFrameDeltaNs( 0 ), m_nPreviousAccumulatorNs( 0 ), m_nPreviousDroppedNs( 0 ), m_nPreviousFrameTimeNs( 0 ), m_nStepsThisFrame( 0 ), m_bInitialized( false ),
	  m_bFrameOpen( false )
{
}

bool SIRTimelineCoordinator::init( const SIRTimelineConfig& config ) noexcept
{
	if ( m_bInitialized || config.nFixedStepNs == 0 || config.nMaxFixedStepsPerFrame == 0 || config.nRenderFrequency > 1000000000u ) {
		return false;
	}
	if ( config.nFixedStepNs > UINT64_MAX / config.nMaxFixedStepsPerFrame ) {
		return false;
	}

	m_Config = config;
	m_bInitialized = true;
	return true;
}

bool SIRTimelineCoordinator::canQueueFrames( uint32_t nPending ) const noexcept
{
	if ( !m_bInitialized || !nPending ) {
		return false;
	}
	const uint64_t nPresented = m_nPresentedFrame.load( std::memory_order_acquire );
	const uint64_t nOutstanding = m_nAdmittedScene - nPresented;
	return nPending <= UINT64_MAX - m_nAdmittedScene &&
		( !m_Config.nMaxFramesAhead || ( nOutstanding < m_Config.nMaxFramesAhead && nPending <= m_Config.nMaxFramesAhead - nOutstanding ) );
}

uint32_t SIRTimelineCoordinator::availableFixedSteps( void ) const noexcept
{
	if ( !m_bFrameOpen ) {
		return 0;
	}
	uint64_t nAvailable = m_nAccumulatorNs / m_Config.nFixedStepNs;
	const uint32_t nLimit = m_Config.nMaxFixedStepsPerFrame - m_nStepsThisFrame;
	if ( nAvailable > nLimit ) {
		nAvailable = nLimit;
	}
	if ( nAvailable > UINT64_MAX - m_nTick ) {
		nAvailable = UINT64_MAX - m_nTick;
	}
	return static_cast<uint32_t>( nAvailable );
}

// Bound accumulated simulation debt by the maximum fixed-step work admitted per
// frame. Record excess wall time as dropped rather than allowing an unbounded
// catch-up loop. Preserve the old accumulator and timestamps for cancellation
// before the first simulation step is committed.
bool SIRTimelineCoordinator::beginFrame( uint64_t nFrameTimeNs, uint64_t nDeltaNs ) noexcept
{
	if ( !m_bInitialized || m_bFrameOpen || nFrameTimeNs < m_nFrameTimeNs ) {
		return false;
	}
	if ( m_bSynchronizationPending || m_nPublishedFrame.load( std::memory_order_relaxed ) == UINT64_MAX || m_nRevision == UINT64_MAX ) {
		return false;
	}

	const uint64_t nLimitNs = m_Config.nFixedStepNs * m_Config.nMaxFixedStepsPerFrame;
	const uint64_t nAvailableNs = nLimitNs - m_nAccumulatorNs;
	const uint64_t nAcceptedNs = nDeltaNs < nAvailableNs ? nDeltaNs : nAvailableNs;
	const uint64_t nDroppedNs = nDeltaNs - nAcceptedNs;
	if ( m_nDroppedTimeNs > UINT64_MAX - nDroppedNs ) {
		return false;
	}

	m_bPreviousSimulationClockStarted = m_bSimulationClockStarted;
	m_bSimulationClockStarted = true;
	if ( !m_bSynchronizationClockStarted ) {
		m_bSynchronizationClockStarted = true;
		m_nLastSynchronization = nFrameTimeNs;
	}
	m_nPreviousAccumulatorNs = m_nAccumulatorNs;
	m_nPreviousDroppedNs = m_nDroppedTimeNs;
	m_nPreviousFrameTimeNs = m_nFrameTimeNs;
	m_nAccumulatorNs += nAcceptedNs;
	m_nPendingFrameDeltaNs = nAcceptedNs;
	m_nDroppedTimeNs += nDroppedNs;
	m_nFrameTimeNs = nFrameTimeNs;
	m_nStepsThisFrame = 0;
	m_bFrameOpen = true;
	return true;
}

bool SIRTimelineCoordinator::canAdvanceFixed( void ) const noexcept
{
	return availableFixedSteps() != 0;
}

bool SIRTimelineCoordinator::completeFixedStep( void ) noexcept
{
	if ( !canAdvanceFixed() ) {
		return false;
	}

	m_nAccumulatorNs -= m_Config.nFixedStepNs;
	++m_nTick;
	++m_nStepsThisFrame;
	return true;
}

bool SIRTimelineCoordinator::publishFrame( void ) noexcept
{
	if ( !m_bFrameOpen ) {
		return false;
	}

	++m_nRevision;
	m_nPublishedFrame.fetch_add( 1, std::memory_order_release );
	m_nPendingFrameDeltaNs = 0;
	m_bFrameOpen = false;
	return true;
}

void SIRTimelineCoordinator::cancelFrame( void ) noexcept
{
	if ( !m_bFrameOpen ) {
		return;
	}
	// Only restore the increment when no completed fixed step consumed it.
	if ( m_nStepsThisFrame == 0 ) {
		m_bSimulationClockStarted = m_bPreviousSimulationClockStarted;
		m_nAccumulatorNs = m_nPreviousAccumulatorNs;
		m_nDroppedTimeNs = m_nPreviousDroppedNs;
		m_nFrameTimeNs = m_nPreviousFrameTimeNs;
	}
	m_nPendingFrameDeltaNs = 0;
	m_bFrameOpen = false;
}

// Presentation may acknowledge an already published frame from another thread.
// The CAS advances the acknowledgement monotonically and rejects backwards or
// future values; the owner uses this counter to enforce frames-ahead capacity.
bool SIRTimelineCoordinator::acknowledgePresentedFrame( uint64_t nFrame ) noexcept
{
	if ( nFrame > m_nSubmittedScene.load( std::memory_order_acquire ) ) {
		return false;
	}
	uint64_t nPrior = m_nPresentedFrame.load( std::memory_order_relaxed );
	while ( nPrior < nFrame ) {
		if ( m_nPresentedFrame.compare_exchange_weak( nPrior, nFrame, std::memory_order_release, std::memory_order_relaxed ) ) {
			return true;
		}
	}
	return nFrame == nPrior;
}

// Owner-thread snapshot: only the publication and presentation counters are
// atomic. A frame counter's acquire load alone does not make concurrent reads of
// the mutable simulation fields safe.
bool SIRTimelineCoordinator::getSnapshot( SIRTimelineSnapshot *pSnapshot ) const noexcept
{
	if ( pSnapshot == nullptr || !m_bInitialized ) {
		return false;
	}
	pSnapshot->nFrame = m_nPublishedFrame.load( std::memory_order_acquire );
	pSnapshot->nSimulationTick = m_nTick;
	pSnapshot->nPublicationRevision = m_nRevision;
	pSnapshot->nFrameTimeNs = m_nFrameTimeNs;
	pSnapshot->nDroppedTimeNs = m_nDroppedTimeNs;
	pSnapshot->fInterpolationAlpha = static_cast<double>( m_nAccumulatorNs ) / static_cast<double>( m_Config.nFixedStepNs );
	return true;
}

uint64_t SIRTimelineCoordinator::getFrame( void ) const noexcept
{
	return m_nPublishedFrame.load( std::memory_order_acquire );
}

uint64_t SIRTimelineCoordinator::getSimulationTick( void ) const noexcept
{
	return m_nTick;
}

bool SIRTimelineCoordinator::isFrameOpen( void ) const noexcept
{
	return m_bFrameOpen;
}

// Simulation uses the existing bounded fixed-step accumulator. A failed begin
// does not consume elapsed time; cancellation before a committed step restores it.
bool SIRTimelineCoordinator::isSimulationDue( uint64_t nNow ) const noexcept
{
	if ( !m_bInitialized || m_bSynchronizationPending || m_bFrameOpen ) {
		return false;
	}
	if ( !m_bSimulationClockStarted ) {
		return true;
	}
	return nNow >= m_nFrameTimeNs && ( m_nAccumulatorNs >= m_Config.nFixedStepNs ||
		nNow - m_nFrameTimeNs >= m_Config.nFixedStepNs - m_nAccumulatorNs );
}

bool SIRTimelineCoordinator::beginSimulation( uint64_t nNow ) noexcept
{
	if ( !isSimulationDue( nNow ) ) {
		return false;
	}
	const uint64_t nDelta = m_bSimulationClockStarted ? nNow - m_nFrameTimeNs : 0;
	if ( !beginFrame( nNow, nDelta ) ) {
		return false;
	}
	m_bSimulationClockStarted = true;
	return true;
}

bool SIRTimelineCoordinator::isRenderDue( uint64_t nNow ) const noexcept
{
	return m_bInitialized && !m_bSynchronizationPending && ( !m_bRenderClockStarted ||
		( nNow >= m_nLastRenderTime && ( !m_Config.nRenderFrequency || nNow >= m_nRenderDeadline ) ) );
}

bool SIRTimelineCoordinator::reserveRenderFrame( uint64_t nTicket, uint64_t nNow ) noexcept
{
	if ( !canQueueFrames( 1 ) || !isRenderDue( nNow ) || nTicket != m_nAdmittedScene + 1 ) {
		return false;
	}
	const uint64_t nEpoch = m_bRenderClockStarted ? m_nRenderEpoch : nNow;
	uint64_t nDeadline = nNow;
	const uint64_t nFrequency = m_Config.nRenderFrequency;
	if ( nFrequency ) {
		// Compute the first rational deadline strictly after now, dropping missed
		// render opportunities rather than submitting a burst of obsolete frames.
		constexpr uint64_t NS = UINT64_C( 1000000000 );
		const uint64_t nElapsed = nNow - nEpoch;
		const uint64_t nSeconds = nElapsed / NS;
		const uint64_t nFraction = ( nElapsed % NS ) * nFrequency / NS;
		if ( nSeconds > ( UINT64_MAX - nFraction - 1 ) / nFrequency ) {
			return false;
		}
		const uint64_t nPeriod = nSeconds * nFrequency + nFraction + 1;
		const uint64_t nWhole = nPeriod / nFrequency;
		const uint64_t nTail = ( ( nPeriod % nFrequency ) * NS + nFrequency - 1 ) / nFrequency;
		if ( nEpoch > UINT64_MAX - nTail || nWhole > ( UINT64_MAX - nEpoch - nTail ) / NS ) {
			return false;
		}
		nDeadline = nEpoch + nWhole * NS + nTail;
	}
	if ( !m_bSynchronizationClockStarted ) {
		m_bSynchronizationClockStarted = true;
		m_nLastSynchronization = nNow;
	}
	m_bRenderClockStarted = true;
	m_nRenderEpoch = nEpoch;
	m_nLastRenderTime = nNow;
	m_nRenderDeadline = nDeadline;
	m_nAdmittedScene = nTicket;
	return true;
}

bool SIRTimelineCoordinator::acknowledgeSceneSubmitted( uint64_t nTicket ) noexcept
{
	const uint64_t nPrior = m_nSubmittedScene.load( std::memory_order_relaxed );
	if ( nTicket == nPrior ) {
		return nTicket != 0;
	}
	if ( nPrior == UINT64_MAX || nTicket != nPrior + 1 || nTicket > m_nAdmittedScene ) {
		return false;
	}
	m_nSubmittedScene.store( nTicket, std::memory_order_release );
	return true;
}

bool SIRTimelineCoordinator::acknowledgeSceneCompleted( uint64_t nTicket ) noexcept
{
	if ( nTicket == m_nCompletedScene ) {
		return nTicket != 0;
	}
	if ( m_nCompletedScene == UINT64_MAX || nTicket != m_nCompletedScene + 1 || nTicket > m_nSubmittedScene.load( std::memory_order_acquire ) ) {
		return false;
	}
	m_nCompletedScene = nTicket;
	return true;
}

SIRRenderTimelineSnapshot SIRTimelineCoordinator::renderSnapshot( void ) const noexcept
{
	return { m_nAdmittedScene, m_nSubmittedScene.load( std::memory_order_acquire ), m_nCompletedScene,
		m_nPresentedFrame.load( std::memory_order_acquire ), m_nRenderDeadline };
}

bool SIRTimelineCoordinator::isSynchronizationDue( uint64_t nNow ) const noexcept
{
	return m_bSynchronizationClockStarted && m_Config.nSynchronizationIntervalNs && nNow >= m_nLastSynchronization &&
		nNow - m_nLastSynchronization >= m_Config.nSynchronizationIntervalNs;
}

bool SIRTimelineCoordinator::beginSynchronization( void ) noexcept
{
	if ( !m_bInitialized || m_bSynchronizationPending ) {
		return false;
	}
	m_bSynchronizationPending = true;
	return true;
}

bool SIRTimelineCoordinator::finishSynchronization( uint64_t nNow ) noexcept
{
	if ( !m_bSynchronizationPending || m_bFrameOpen || nNow < m_nLastSynchronization ) {
		return false;
	}
	m_nLastSynchronization = nNow;
	// Exclude a maintenance pause from the next simulation delta. The caller
	// may explicitly supply its own elapsed time through beginFrame instead.
	if ( m_bSimulationClockStarted && nNow > m_nFrameTimeNs ) {
		m_nFrameTimeNs = nNow;
	}
	m_bSynchronizationPending = false;
	return true;
}

bool SIRTimelineCoordinator::isSynchronizationPending( void ) const noexcept
{
	return m_bSynchronizationPending;
}

uint64_t SIRTimelineCoordinator::nextSimulationDeadline( void ) const noexcept
{
	if ( !m_bInitialized || m_bSynchronizationPending || m_bFrameOpen ) {
		return UINT64_MAX;
	}
	if ( !m_bSimulationClockStarted ) {
		return 0;
	}
	const uint64_t nRemaining = m_nAccumulatorNs >= m_Config.nFixedStepNs ? 0 : m_Config.nFixedStepNs - m_nAccumulatorNs;
	return nRemaining > UINT64_MAX - m_nFrameTimeNs ? UINT64_MAX : m_nFrameTimeNs + nRemaining;
}

uint64_t SIRTimelineCoordinator::nextSynchronizationDeadline( void ) const noexcept
{
	if ( !m_bSynchronizationClockStarted || !m_Config.nSynchronizationIntervalNs || m_bSynchronizationPending ) {
		return UINT64_MAX;
	}
	return m_Config.nSynchronizationIntervalNs > UINT64_MAX - m_nLastSynchronization ? UINT64_MAX : m_nLastSynchronization + m_Config.nSynchronizationIntervalNs;
}

uint64_t SIRTimelineCoordinator::nextOwnerDeadline( bool bRenderSlotAvailable ) const noexcept
{
	uint64_t nDeadline = nextSimulationDeadline();
	const uint64_t nSynchronization = nextSynchronizationDeadline();
	if ( nSynchronization < nDeadline ) {
		nDeadline = nSynchronization;
	}
	if ( !bRenderSlotAvailable || m_bSynchronizationPending || !canQueueFrames( 1 ) ) {
		return nDeadline;
	}
	const uint64_t nRender = !m_bRenderClockStarted ? 0 : ( m_Config.nRenderFrequency ? m_nRenderDeadline : m_nLastRenderTime );
	return nRender < nDeadline ? nRender : nDeadline;
}
