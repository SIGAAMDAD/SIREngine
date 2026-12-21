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

#include "SIRApplication.h"

#include <Core/Memory/Storage/SIRStorageTypes.h>
#include <Core/Platform/Shared/System/SIRPlatformTime.h>
#include <Resources/SIRResourceGraph.h>
#include <cstring>
#include <new>

namespace
{
constexpr uint64_t EXIT_REQUESTED = UINT64_C( 1 ) << 32U;
constexpr uint64_t EXIT_CODE_MASK = UINT32_MAX;
}

SIRApplication::SIRApplication( const SIRApplicationProfile& rProfile ) noexcept
	: m_Profile( rProfile ),
	  m_TimelineConfig( rProfile.Timeline )
{
}

SIRApplication::~SIRApplication() noexcept
{
	// Concrete applications call shutdown() while their platform hooks are still alive.
	shutdownSystems();
}

bool SIRApplication::initialize( void ) noexcept
{
	SIRApplicationState eExpected = SIRApplicationState::Uninitialized;
	if ( !m_eState.compare_exchange_strong( eExpected, SIRApplicationState::Initializing, std::memory_order_acq_rel ) ) {
		return false;
	}
	if ( !m_MemoryManager.init( m_Profile.Memory ) ) {
		m_eState.store( SIRApplicationState::Failed, std::memory_order_release );
		return false;
	}
	m_bMemoryInitialized = true;
	if ( !initializeConsole() ) {
		shutdown();
		m_eState.store( SIRApplicationState::Failed, std::memory_order_release );
		return false;
	}
	if ( !initializePlatform() ) {
		// A platform hook may have created only part of its native state.
		shutdownPlatform();
		shutdown();
		m_eState.store( SIRApplicationState::Failed, std::memory_order_release );
		return false;
	}
	m_bPlatformInitialized = true;
	if ( !initializeSystems() ) {
		shutdown();
		m_eState.store( SIRApplicationState::Failed, std::memory_order_release );
		return false;
	}
	m_eState.store( SIRApplicationState::Initialized, std::memory_order_release );
	return true;
}

bool SIRApplication::initializeConsole( void ) noexcept
{
	if ( !m_StringPool.initialize( getDefaultAllocator(), SIRStringPool::defaultConfig() ) ) {
		return false;
	}
	m_bStringPoolInitialized = true;
	SIRConsoleSystemConfig consoleConfig{};
	consoleConfig.pPool = &m_StringPool;
	void *const pStorage = m_MemoryManager.allocateMetadata( sizeof( SIRConsoleSystem ), alignof( SIRConsoleSystem ), SIRMemoryDomain::MemoryDomainCore );
	if ( pStorage == nullptr ) {
		return false;
	}
	m_pConsole = new ( pStorage ) SIRConsoleSystem( consoleConfig );
	if ( m_pConsole->initialize() != SIRSystemResult::SystemOk ) {
		m_pConsole->~SIRConsoleSystem();
		m_pConsole = nullptr;
		return false;
	}
	m_bConsoleInitialized = true;
	return initializeTimelineCVars();
}

bool SIRApplication::initializeTimelineCVars( void ) noexcept
{
	const uint64_t nFixedRateBase = m_TimelineConfig.nFixedStepNs == 0 ? 0 : UINT64_C( 1000000000 ) / m_TimelineConfig.nFixedStepNs;
	const uint64_t nFixedRateRemainder = m_TimelineConfig.nFixedStepNs == 0 ? 0 : UINT64_C( 1000000000 ) % m_TimelineConfig.nFixedStepNs;
	const uint64_t nFixedRateThreshold = m_TimelineConfig.nFixedStepNs / 2 + m_TimelineConfig.nFixedStepNs % 2;
	const uint64_t nFixedRate = nFixedRateBase + static_cast<uint64_t>( nFixedRateRemainder >= nFixedRateThreshold );
	const uint32_t nFixedRateValue = static_cast<uint32_t>( nFixedRate );
	const uint32_t nMaxFixedSteps = m_TimelineConfig.nMaxFixedStepsPerFrame;
	const uint64_t nSyncIntervalMs64 = m_TimelineConfig.nSynchronizationIntervalNs / UINT64_C( 1000000 );
	if ( m_Profile.nIdleWaitMilliseconds == 0 || m_Profile.nIdleWaitMilliseconds > 100 || nFixedRate == 0 || nFixedRate > 1000 || nMaxFixedSteps == 0 ||
		 nMaxFixedSteps > 64 || nSyncIntervalMs64 == 0 || nSyncIntervalMs64 > 600000 ) {
		return false;
	}
	const uint32_t nSyncIntervalMs = static_cast<uint32_t>( nSyncIntervalMs64 );
	const SIRStringAtom hIdleWait = m_StringPool.internLiteral( "app.MaxIdleWaitMs" );
	const SIRStringAtom hFixedRate = m_StringPool.internLiteral( "app.FixedTickRate" );
	const SIRStringAtom hMaxSteps = m_StringPool.internLiteral( "app.MaxFixedSteps" );
	const SIRStringAtom hSyncInterval = m_StringPool.internLiteral( "app.SyncIntervalMs" );
	const SIRStringAtom hRenderFrequency = m_StringPool.internLiteral( "r.MaxFPS" );
	if ( !hIdleWait.isValid() || !hFixedRate.isValid() || !hMaxSteps.isValid() || !hSyncInterval.isValid() || !hRenderFrequency.isValid() ||
		 m_pConsole->registerCVar<uint32_t>( hIdleWait, m_Profile.nIdleWaitMilliseconds, 0, m_hIdleWaitCVar ) != SIRConsoleResult::ConsoleOk ||
		 m_pConsole->registerCVar<uint32_t>( hFixedRate, nFixedRateValue, SIR_CVAR_FLAG_INIT_ONLY, m_hFixedRateCVar ) != SIRConsoleResult::ConsoleOk ||
		 m_pConsole->registerCVar<uint32_t>( hMaxSteps, nMaxFixedSteps, SIR_CVAR_FLAG_INIT_ONLY, m_hMaxFixedStepsCVar ) != SIRConsoleResult::ConsoleOk ||
		 m_pConsole->registerCVar<uint32_t>( hSyncInterval, nSyncIntervalMs, SIR_CVAR_FLAG_INIT_ONLY, m_hSyncIntervalCVar ) != SIRConsoleResult::ConsoleOk ||
		 m_pConsole->registerCVar<uint32_t>( hRenderFrequency, m_TimelineConfig.nRenderFrequency, SIR_CVAR_FLAG_INIT_ONLY, m_hRenderFrequencyCVar ) !=
			 SIRConsoleResult::ConsoleOk ) {
		return false;
	}
	return applyTimelineCVars();
}

bool SIRApplication::applyTimelineCVars( void ) noexcept
{
	uint32_t nConfiguredIdleWait = 0;
	uint32_t nConfiguredRate = 0;
	uint32_t nConfiguredSteps = 0;
	uint32_t nConfiguredSyncMs = 0;
	uint32_t nConfiguredRenderFrequency = 0;
	if ( m_pConsole->getCVar<uint32_t>( m_hIdleWaitCVar, nConfiguredIdleWait ) != SIRConsoleResult::ConsoleOk ||
		 m_pConsole->getCVar<uint32_t>( m_hFixedRateCVar, nConfiguredRate ) != SIRConsoleResult::ConsoleOk ||
		 m_pConsole->getCVar<uint32_t>( m_hMaxFixedStepsCVar, nConfiguredSteps ) != SIRConsoleResult::ConsoleOk ||
		 m_pConsole->getCVar<uint32_t>( m_hSyncIntervalCVar, nConfiguredSyncMs ) != SIRConsoleResult::ConsoleOk ||
		 m_pConsole->getCVar<uint32_t>( m_hRenderFrequencyCVar, nConfiguredRenderFrequency ) != SIRConsoleResult::ConsoleOk || nConfiguredIdleWait == 0 ||
		 nConfiguredIdleWait > 100 || nConfiguredRate == 0 || nConfiguredRate > 1000 || nConfiguredSteps == 0 || nConfiguredSteps > 64 ||
		 nConfiguredSyncMs == 0 || nConfiguredSyncMs > 600000 || nConfiguredRenderFrequency > 1000000000U ) {
		return false;
	}
	m_TimelineConfig.nFixedStepNs = UINT64_C( 1000000000 ) / nConfiguredRate;
	m_TimelineConfig.nMaxFixedStepsPerFrame = nConfiguredSteps;
	m_TimelineConfig.nSynchronizationIntervalNs = static_cast<uint64_t>( nConfiguredSyncMs ) * UINT64_C( 1000000 );
	m_TimelineConfig.nRenderFrequency = nConfiguredRenderFrequency;
	return true;
}

bool SIRApplication::initializeSystems( void ) noexcept
{
	if ( !m_TaskScheduler.init( &m_MemoryManager, m_Profile.Scheduler ) ) {
		return false;
	}
	m_bSchedulerInitialized.store( true, std::memory_order_release );
	if ( !m_Timeline.init( m_TimelineConfig ) ) {
		return false;
	}
	m_bTimelineInitialized = true;
	return initializeResources() && initializeSimulation();
}

bool SIRApplication::initializeResources( void ) noexcept
{
	void *const pStorage = m_MemoryManager.allocateMetadata( sizeof( SIRResourceGraph ), alignof( SIRResourceGraph ), SIRMemoryDomain::MemoryDomainCore );
	if ( pStorage == nullptr ) {
		return false;
	}
	m_pResourceGraph = new ( pStorage ) SIRResourceGraph( getDefaultAllocator() );
	if ( !m_pResourceGraph->initialize( 256, 512 ) ) {
		m_pResourceGraph->~SIRResourceGraph();
		m_pResourceGraph = nullptr;
		return false;
	}
	SIRResourceGraph::Failure eFailure = SIRResourceGraph::Failure::None;
	if ( !m_pResourceGraph->beginFrame( {}, &eFailure ) ) {
		m_pResourceGraph->~SIRResourceGraph();
		m_pResourceGraph = nullptr;
		return false;
	}
	m_bResourcesInitialized = true;
	m_bResourceEpochOpen = true;
	return true;
}

bool SIRApplication::initializeSimulation( void ) noexcept
{
	if ( !m_SimulationSchedule.init( &m_MemoryManager, &m_TaskScheduler, m_Profile.Simulation ) ) {
		return false;
	}
	m_bSimulationInitialized = true;
	return true;
}

void SIRApplication::requestExit( const int32_t nExitCode ) noexcept
{
	const uint64_t nRequest = EXIT_REQUESTED | static_cast<uint32_t>( nExitCode );
	uint64_t nExpected = 0;
	if ( m_nExitRequest.compare_exchange_strong( nExpected, nRequest, std::memory_order_acq_rel ) &&
		 m_bSchedulerInitialized.load( std::memory_order_acquire ) ) {
		m_TaskScheduler.notifyOwner();
	}
}

bool SIRApplication::isExitRequested( void ) const noexcept
{
	return ( m_nExitRequest.load( std::memory_order_acquire ) & EXIT_REQUESTED ) != 0;
}

const SIRApplicationProfile& SIRApplication::getProfile( void ) const noexcept
{
	return m_Profile;
}

SIRMemoryManager& SIRApplication::getMemoryManager( void ) noexcept
{
	return m_MemoryManager;
}

void SIRApplication::processCompletions( void ) noexcept
{
	if ( !m_SimulationSchedule.isActive() ) {
		return;
	}
	SIRTaskGraphExecutionSummary summary{};
	if ( !m_SimulationSchedule.poll( &summary ) || summary.eState == SIRTaskGraphExecutionState::TaskGraphExecInvalid ) {
		requestExit( 1 );
		return;
	}
	if ( summary.eState == SIRTaskGraphExecutionState::TaskGraphExecPending ) {
		return;
	}
	if ( !m_SimulationSchedule.finish() ) {
		requestExit( 1 );
		return;
	}
	if ( summary.eState != SIRTaskGraphExecutionState::TaskGraphExecSucceeded ) {
		m_Timeline.cancelFrame();
		requestExit( 1 );
		return;
	}
	if ( !m_Timeline.completeFixedStep() ) {
		requestExit( 1 );
	}
}

void SIRApplication::serviceSimulation( const uint64_t nNow ) noexcept
{
	if ( m_SimulationSchedule.isActive() || m_Timeline.isSynchronizationPending() ) {
		return;
	}
	if ( !m_Timeline.isFrameOpen() ) {
		if ( !m_Timeline.isSimulationDue( nNow ) ) {
			return;
		}
		if ( !m_Timeline.beginSimulation( nNow ) ) {
			requestExit( 1 );
			return;
		}
	}
	if ( m_Timeline.canAdvanceFixed() ) {
		// No concrete gameplay pass is present in this checkout. Retire only the
		// empty fixed step; never submit a placeholder callback to the scheduler.
		if ( !m_Timeline.completeFixedStep() ) {
			requestExit( 1 );
		}
		return;
	}
	if ( !publishSimulation() ) {
		requestExit( 1 );
	}
}

bool SIRApplication::publishSimulation( void ) noexcept
{
	return m_Timeline.publishFrame();
}

bool SIRApplication::hasAvailableRenderSlot( void ) const noexcept
{
	return false;
}

void SIRApplication::serviceRendering( const uint64_t nNow ) noexcept
{
	static_cast<void>( nNow );
	// Patch 06 remains gated on a real backend slot/submission/fence contract.
}

void SIRApplication::serviceSynchronization( const uint64_t nNow ) noexcept
{
	if ( !m_bResourcesInitialized || !m_Timeline.isSynchronizationDue( nNow ) || m_SimulationSchedule.isActive() || !m_TaskScheduler.isQuiescent() ) {
		return;
	}
	if ( !m_Timeline.beginSynchronization() ) {
		requestExit( 1 );
		return;
	}
	if ( m_bResourceEpochOpen ) {
		SIRResourceGraph::Failure eFailure = SIRResourceGraph::Failure::None;
		if ( !m_pResourceGraph->endFrame( &eFailure ) ) {
			requestExit( 1 );
			return;
		}
		m_bResourceEpochOpen = false;
	}
	static_cast<void>( m_pResourceGraph->collectRetiredResources() );
	SIRResourceGraph::Failure eFailure = SIRResourceGraph::Failure::None;
	if ( !m_pResourceGraph->beginFrame( {}, &eFailure ) ) {
		requestExit( 1 );
		return;
	}
	m_bResourceEpochOpen = true;
	if ( !m_Timeline.finishSynchronization( nNow ) ) {
		requestExit( 1 );
	}
}

void SIRApplication::drainExecution( void ) noexcept
{
	if ( m_SimulationSchedule.isActive() ) {
		static_cast<void>( m_SimulationSchedule.cancel() );
	}
	while ( m_SimulationSchedule.isActive() ) {
		const uint64_t nObserved = m_TaskScheduler.progressRevision();
		static_cast<void>( m_TaskScheduler.pumpOwner( m_Profile.nOwnerTaskBudget, true ) );
		SIRTaskGraphExecutionSummary summary{};
		if ( m_SimulationSchedule.poll( &summary ) && summary.eState != SIRTaskGraphExecutionState::TaskGraphExecPending &&
			 summary.eState != SIRTaskGraphExecutionState::TaskGraphExecInvalid ) {
			static_cast<void>( m_SimulationSchedule.finish() );
		} else {
			static_cast<void>( m_TaskScheduler.waitOwnerProgress( nObserved, UINT64_C( 1000000 ) ) );
		}
	}
}

void SIRApplication::waitForProgress( const uint64_t nObserved ) noexcept
{
	const uint64_t nNow = SIRPlatformTime::getMonotonicNanoseconds();
	const uint64_t nDeadline = m_Timeline.nextOwnerDeadline( hasAvailableRenderSlot() );
	uint32_t nIdleWaitMilliseconds = 0;
	if ( !m_pConsole || m_pConsole->getCVar<uint32_t>( m_hIdleWaitCVar, nIdleWaitMilliseconds ) != SIRConsoleResult::ConsoleOk || nIdleWaitMilliseconds == 0 ||
		 nIdleWaitMilliseconds > 100 ) {
		requestExit( 1 );
		return;
	}
	uint64_t nWaitNs = static_cast<uint64_t>( nIdleWaitMilliseconds ) * UINT64_C( 1000000 );
	if ( nDeadline != UINT64_MAX ) {
		nWaitNs = nDeadline <= nNow ? 0 : ( nDeadline - nNow < nWaitNs ? nDeadline - nNow : nWaitNs );
	}
	if ( nWaitNs == 0 ) {
		return;
	}
	if ( !m_TaskScheduler.waitOwnerProgress( nObserved, nWaitNs ) ) {
		wait( 0 );
	}
}

int32_t SIRApplication::run( void ) noexcept
{
	if ( m_eState.load( std::memory_order_acquire ) != SIRApplicationState::Initialized ) {
		return 1;
	}
	m_eState.store( SIRApplicationState::Running, std::memory_order_release );
	while ( !isExitRequested() ) {
		const uint64_t nObserved = m_TaskScheduler.progressRevision();
		pump();
		if ( isExitRequested() ) {
			break;
		}
		m_pConsole->update( 0.0F );
		static_cast<void>( m_TaskScheduler.pumpOwner( m_Profile.nOwnerTaskBudget, true ) );
		processCompletions();
		const uint64_t nNow = SIRPlatformTime::getMonotonicNanoseconds();
		serviceSynchronization( nNow );
		serviceSimulation( nNow );
		serviceRendering( nNow );
		waitForProgress( nObserved );
	}
	shutdown();
	const uint64_t nRequest = m_nExitRequest.load( std::memory_order_acquire );
	if ( ( nRequest & EXIT_REQUESTED ) == 0 ) {
		return 0;
	}
	const uint32_t nCode = static_cast<uint32_t>( nRequest & EXIT_CODE_MASK );
	int32_t nSignedCode = 0;
	static_assert( sizeof( nSignedCode ) == sizeof( nCode ), "exit code width mismatch" );
	memcpy( &nSignedCode, &nCode, sizeof( nCode ) );
	return nSignedCode;
}

void SIRApplication::shutdownSystems( void ) noexcept
{
	if ( m_bSimulationInitialized && m_SimulationSchedule.isActive() ) {
		drainExecution();
	}
	while ( m_bSchedulerInitialized.load( std::memory_order_acquire ) && !m_TaskScheduler.isQuiescent() ) {
		const uint64_t nObserved = m_TaskScheduler.progressRevision();
		static_cast<void>( m_TaskScheduler.pumpOwner( m_Profile.nOwnerTaskBudget, true ) );
		static_cast<void>( m_TaskScheduler.waitOwnerProgress( nObserved, UINT64_C( 1000000 ) ) );
	}
	if ( m_bResourcesInitialized && m_bResourceEpochOpen ) {
		SIRResourceGraph::Failure eFailure = SIRResourceGraph::Failure::None;
		if ( m_pResourceGraph->endFrame( &eFailure ) ) {
			m_bResourceEpochOpen = false;
		} else {
			return;
		}
	}
	if ( m_bResourcesInitialized && !m_bResourceEpochOpen ) {
		while ( m_pResourceGraph->collectRetiredResources() != 0 ) {
		}
		m_pResourceGraph->~SIRResourceGraph();
		m_pResourceGraph = nullptr;
		m_bResourcesInitialized = false;
	}
	if ( m_bSchedulerInitialized.load( std::memory_order_acquire ) ) {
		m_bSchedulerInitialized.store( false, std::memory_order_release );
		if ( !m_TaskScheduler.shutdown() ) {
			m_bSchedulerInitialized.store( true, std::memory_order_release );
			return;
		}
	}
	if ( !shutdownConsole() ) {
		return;
	}
	if ( m_bMemoryInitialized ) {
		m_MemoryManager.shutdown();
		m_bMemoryInitialized = false;
	}
	m_bSimulationInitialized = false;
	m_bTimelineInitialized = false;
}

bool SIRApplication::shutdownConsole( void ) noexcept
{
	if ( m_bConsoleInitialized ) {
		if ( m_pConsole->shutdown() != SIRSystemResult::SystemOk ) {
			return false;
		}
		m_pConsole->~SIRConsoleSystem();
		m_pConsole = nullptr;
		m_bConsoleInitialized = false;
	}
	if ( m_bStringPoolInitialized ) {
		if ( !m_StringPool.shutdown() ) {
			return false;
		}
		m_bStringPoolInitialized = false;
	}
	return true;
}

void SIRApplication::shutdown( void ) noexcept
{
	const SIRApplicationState eState = m_eState.load( std::memory_order_acquire );
	if ( eState == SIRApplicationState::Uninitialized || eState == SIRApplicationState::Stopped ) {
		return;
	}
	if ( eState == SIRApplicationState::Stopping ) {
		return;
	}
	m_eState.store( SIRApplicationState::Stopping, std::memory_order_release );
	if ( m_bSchedulerInitialized.load( std::memory_order_acquire ) ) {
		m_TaskScheduler.notifyOwner();
	}
	drainExecution();
	while ( m_bSchedulerInitialized.load( std::memory_order_acquire ) && !m_TaskScheduler.isQuiescent() ) {
		const uint64_t nObserved = m_TaskScheduler.progressRevision();
		static_cast<void>( m_TaskScheduler.pumpOwner( m_Profile.nOwnerTaskBudget, true ) );
		static_cast<void>( m_TaskScheduler.waitOwnerProgress( nObserved, UINT64_C( 1000000 ) ) );
	}
	if ( m_bPlatformInitialized ) {
		shutdownPlatform();
		m_bPlatformInitialized = false;
	}
	shutdownSystems();
	const bool bStopped = !m_bMemoryInitialized && !m_bPlatformInitialized && !m_bSchedulerInitialized.load( std::memory_order_acquire ) &&
		!m_bResourcesInitialized && !m_bConsoleInitialized && !m_bStringPoolInitialized;
	m_eState.store( bStopped ? SIRApplicationState::Stopped : SIRApplicationState::Failed, std::memory_order_release );
	if ( !bStopped ) {
		requestExit( 1 );
	}
}
