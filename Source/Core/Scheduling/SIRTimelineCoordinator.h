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

#ifndef __SIR_TIMELINECOORDINATOR_H__
#define __SIR_TIMELINECOORDINATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <atomic>

struct SIRTimelineConfig
{
	uint64_t nFixedStepNs;
	uint32_t nMaxFixedStepsPerFrame;
	// Zero disables presentation backpressure; frame slots still bound admission.
	uint32_t nMaxFramesAhead;
	// Zero is uncapped. Simulation continues at nFixedStepNs.
	uint32_t nRenderFrequency = 0;
	uint64_t nSynchronizationIntervalNs = UINT64_C( 3000000000 );
};

struct SIRTimelineSnapshot
{
	uint64_t nFrame;
	uint64_t nSimulationTick;
	uint64_t nPublicationRevision;
	uint64_t nFrameTimeNs;
	uint64_t nDroppedTimeNs;
	double fInterpolationAlpha;
};

struct SIRRenderTimelineSnapshot
{
	uint64_t m_nAdmitted = 0;
	uint64_t m_nSubmitted = 0;
	uint64_t m_nCompleted = 0;
	uint64_t m_nPresented = 0;
	uint64_t m_nNextDeadlineNs = 0;
};

// One simulation owner; the presentation thread may only acknowledge frames.
// Clock domains are explicit. No platform waits or global frame barriers.
class SIRTimelineCoordinator
{
public:
	SIRTimelineCoordinator( void ) noexcept;
	SIRTimelineCoordinator( const SIRTimelineCoordinator& ) = delete;
	SIRTimelineCoordinator& operator=( const SIRTimelineCoordinator& ) = delete;

	bool init( const SIRTimelineConfig& config ) noexcept;
	// Capacity for render tickets admitted but not yet acknowledged as presented.
	bool canQueueFrames( uint32_t nPending ) const noexcept;
	// Main owner: simulation updates and render admission have independent clocks.
	bool isSimulationDue( uint64_t nNow ) const noexcept;
	uint64_t nextSimulationDeadline( void ) const noexcept;
	uint64_t nextSynchronizationDeadline( void ) const noexcept;
	// Absolute monotonic deadline for the next owner service opportunity.
	// The caller supplies current frame-ring slot availability. UINT64_MAX
	// means no time-driven work; native completion polling still needs a bound.
	uint64_t nextOwnerDeadline( bool bRenderSlotAvailable ) const noexcept;
	bool beginSimulation( uint64_t nNow ) noexcept;
	bool isRenderDue( uint64_t nNow ) const noexcept;
	bool reserveRenderFrame( uint64_t nTicket, uint64_t nNow ) noexcept;
	bool acknowledgeSceneSubmitted( uint64_t nTicket ) noexcept;
	bool acknowledgeSceneCompleted( uint64_t nTicket ) noexcept;
	SIRRenderTimelineSnapshot renderSnapshot( void ) const noexcept;
	bool isSynchronizationDue( uint64_t nNow ) const noexcept;
	bool beginSynchronization( void ) noexcept;
	bool finishSynchronization( uint64_t nNow ) noexcept;
	bool isSynchronizationPending( void ) const noexcept;
	uint32_t availableFixedSteps( void ) const noexcept;
	bool beginFrame( uint64_t nFrameTimeNs, uint64_t nDeltaNs ) noexcept;
	bool canAdvanceFixed( void ) const noexcept;
	bool completeFixedStep( void ) noexcept;
	bool publishFrame( void ) noexcept;
	void cancelFrame( void ) noexcept;
	bool acknowledgePresentedFrame( uint64_t nFrame ) noexcept;
	bool getSnapshot( SIRTimelineSnapshot *pSnapshot ) const noexcept;
	uint64_t getFrame( void ) const noexcept;
	uint64_t getSimulationTick( void ) const noexcept;
	bool isFrameOpen( void ) const noexcept;

private:
	std::atomic<uint64_t> m_nPublishedFrame;
	std::atomic<uint64_t> m_nPresentedFrame;
	std::atomic<uint64_t> m_nSubmittedScene{ 0 };
	uint64_t m_nAdmittedScene = 0;
	uint64_t m_nCompletedScene = 0;
	uint64_t m_nRenderEpoch = 0;
	uint64_t m_nRenderDeadline = 0;
	uint64_t m_nLastRenderTime = 0;
	uint64_t m_nLastSynchronization = 0;
	bool m_bRenderClockStarted = false;
	bool m_bSimulationClockStarted = false;
	bool m_bPreviousSimulationClockStarted = false;
	bool m_bSynchronizationClockStarted = false;
	bool m_bSynchronizationPending = false;
	SIRTimelineConfig m_Config;
	uint64_t m_nTick;
	uint64_t m_nRevision;
	uint64_t m_nAccumulatorNs;
	uint64_t m_nFrameTimeNs;
	uint64_t m_nDroppedTimeNs;
	uint64_t m_nPendingFrameDeltaNs;
	uint64_t m_nPreviousAccumulatorNs;
	uint64_t m_nPreviousDroppedNs;
	uint64_t m_nPreviousFrameTimeNs;
	uint32_t m_nStepsThisFrame;
	bool m_bInitialized;
	bool m_bFrameOpen;
};

#endif // __SIR_TIMELINECOORDINATOR_H__
