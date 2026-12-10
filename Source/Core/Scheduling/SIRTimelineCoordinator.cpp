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
	: m_nPublishedFrame( 0 ),
	  m_nPresentedFrame( 0 ),
	  m_Config{},
	  m_nTick( 0 ),
	  m_nRevision( 0 ),
	  m_nAccumulatorNs( 0 ),
	  m_nFrameTimeNs( 0 ),
	  m_nDroppedTimeNs( 0 ),
	  m_nPendingFrameDeltaNs( 0 ),
	  m_nPreviousAccumulatorNs( 0 ),
	  m_nPreviousDroppedNs( 0 ),
	  m_nPreviousFrameTimeNs( 0 ),
	  m_nStepsThisFrame( 0 ),
	  m_bInitialized( false ),
	  m_bFrameOpen( false )
{
}

bool SIRTimelineCoordinator::init( const SIRTimelineConfig& config ) noexcept
{
	if ( m_bInitialized || config.nFixedStepNs == 0 || config.nMaxFixedStepsPerFrame == 0 ) {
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
	if (!m_bInitialized || !nPending) {
		return false;
	}
	const uint64_t nPublished = m_nPublishedFrame.load(std::memory_order_acquire);
	const uint64_t nPresented = m_nPresentedFrame.load(std::memory_order_acquire);
	if (nPending > UINT64_MAX - nPublished || nPending > UINT64_MAX - m_nRevision) {
		return false;
	}
	if (!m_Config.nMaxFramesAhead) {
		return true;
	}
	return nPublished - nPresented + nPending <= m_Config.nMaxFramesAhead;
}

uint32_t SIRTimelineCoordinator::availableFixedSteps( void ) const noexcept
{
	if (!m_bFrameOpen) {
		return 0;
	}
	uint64_t nAvailable = m_nAccumulatorNs / m_Config.nFixedStepNs;
	const uint32_t nLimit = m_Config.nMaxFixedStepsPerFrame - m_nStepsThisFrame;
	if (nAvailable > nLimit) {
		nAvailable = nLimit;
	}
	if (nAvailable > UINT64_MAX - m_nTick) {
		nAvailable = UINT64_MAX - m_nTick;
	}
	return static_cast<uint32_t>(nAvailable);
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
	const uint64_t nPresented = m_nPresentedFrame.load( std::memory_order_acquire );
	const uint64_t nPublished = m_nPublishedFrame.load( std::memory_order_acquire );
	if ( m_Config.nMaxFramesAhead != 0 && nPublished - nPresented >= m_Config.nMaxFramesAhead ) {
		return false;
	}
	if ( nPublished == UINT64_MAX || m_nRevision == UINT64_MAX ) {
		return false;
	}

	const uint64_t nLimitNs = m_Config.nFixedStepNs * m_Config.nMaxFixedStepsPerFrame;
	const uint64_t nAvailableNs = nLimitNs - m_nAccumulatorNs;
	const uint64_t nAcceptedNs = nDeltaNs < nAvailableNs ? nDeltaNs : nAvailableNs;
	const uint64_t nDroppedNs = nDeltaNs - nAcceptedNs;
	if ( m_nDroppedTimeNs > UINT64_MAX - nDroppedNs ) {
		return false;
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
	if ( nFrame > m_nPublishedFrame.load( std::memory_order_acquire ) ) {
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
