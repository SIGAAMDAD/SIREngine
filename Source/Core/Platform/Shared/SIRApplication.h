#ifndef __SIR_APPLICATION_H__
#define __SIR_APPLICATION_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Core/Systems/SIREngineSystem.h>
#include <Core/Console/SIRConsoleSystem.h>
#include <Core/Strings/Interning/SIRStringPool.h>
#include <Core/Scheduling/SIRTimelineCoordinator.h>
#include <Core/Scheduling/SIRSimulationSchedule.h>
#include <Core/Jobs/SIRTaskScheduler.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Platform/Shared/Window/SIRWindowDriverSelection.h>

#include <atomic>

class SIRResourceGraph;
class SIRNativeWindowDriver;
class SIRNativeInputDriver;

struct SIRApplicationProfile
{
	SIRMemoryConfig Memory{ UINT64_C( 512 ) << 20U, UINT64_C( 256 ) << 20U, UINT64_C( 4 ) << 20U, 16 };
	SIRTaskSchedulerConfig Scheduler{ 4096, 0 };
	SIRTaskGraphConfig Simulation{ 64, 256, 128 };
	SIRTimelineConfig Timeline{ UINT64_C( 16666667 ), 4, 0 };

	uint32_t nIdleWaitMilliseconds = 1;
	uint32_t nOwnerTaskBudget = 64;

	uint32_t nWindowPositionX = 0;
	uint32_t nWindowPositionY = 0;
	uint32_t nWindowWidth = 1280;
	uint32_t nWindowHeight = 720;

	float fWindowDpi = 1.0F;

	SIRWindowBackendPreference eWindowBackend = SIRWindowBackendPreference::Auto;

	bool bHeadless = false;
};

enum class SIRApplicationState : uint8_t
{
	Uninitialized,
	Initializing,
	Initialized,
	Running,
	Stopping,
	Stopped,
	Failed
};

class SIRApplication
{
public:
	explicit SIRApplication( const SIRApplicationProfile& rProfile ) noexcept;

	SIRApplication( const SIRApplication& ) noexcept = delete;
	SIRApplication( SIRApplication&& ) noexcept = delete;

	SIRApplication& operator=( const SIRApplication& ) noexcept = delete;

	SIRApplication& operator=( SIRApplication&& ) noexcept = delete;

	SIR_NODISCARD bool initialize( void ) noexcept;
	SIR_NODISCARD int32_t run( void ) noexcept;

	void shutdown( void ) noexcept;

	void requestExit( int32_t nExitCode = 0 ) noexcept;

protected:
	virtual ~SIRApplication() noexcept;

	SIR_NODISCARD const SIRApplicationProfile& getProfile( void ) const noexcept;
	SIR_NODISCARD SIRMemoryManager& getMemoryManager( void ) noexcept;

	virtual bool initializePlatform( void ) noexcept = 0;
	virtual void shutdownPlatform( void ) noexcept = 0;

	virtual void pump( void ) noexcept = 0;

	virtual void wait( uint32_t nMilliseconds ) noexcept = 0;

private:
	bool initializeSystems( void ) noexcept;
	bool initializeConsole( void ) noexcept;
	bool initializeTimelineCVars( void ) noexcept;
	bool applyTimelineCVars( void ) noexcept;
	bool initializeSimulation( void ) noexcept;
	bool initializeResources( void ) noexcept;

	void shutdownSystems( void ) noexcept;
	bool shutdownConsole( void ) noexcept;

	void serviceSimulation( uint64_t nNow ) noexcept;
	void serviceRendering( uint64_t nNow ) noexcept;
	void serviceSynchronization( uint64_t nNow ) noexcept;

	void processCompletions( void ) noexcept;
	void drainExecution( void ) noexcept;

	void waitForProgress( uint64_t nObserved ) noexcept;

	bool publishSimulation( void ) noexcept;
	bool hasAvailableRenderSlot( void ) const noexcept;
	bool isExitRequested( void ) const noexcept;

	const SIRApplicationProfile m_Profile;
	SIRTimelineConfig m_TimelineConfig;

	SIRMemoryManager m_MemoryManager;
	SIRStringPool m_StringPool;
	SIRTaskScheduler m_TaskScheduler;
	SIRTimelineCoordinator m_Timeline;
	SIRSimulationSchedule m_SimulationSchedule;

	SIRResourceGraph *m_pResourceGraph = nullptr;
	SIRConsoleSystem *m_pConsole = nullptr;
	SIRCVarHandle m_hIdleWaitCVar{};
	SIRCVarHandle m_hFixedRateCVar{};
	SIRCVarHandle m_hMaxFixedStepsCVar{};
	SIRCVarHandle m_hSyncIntervalCVar{};
	SIRCVarHandle m_hRenderFrequencyCVar{};

	std::atomic<uint64_t> m_nExitRequest{ 0 };

	std::atomic<SIRApplicationState> m_eState{ SIRApplicationState::Uninitialized };

	bool m_bResourceEpochOpen = false;
	bool m_bMemoryInitialized = false;
	bool m_bStringPoolInitialized = false;
	bool m_bConsoleInitialized = false;
	bool m_bPlatformInitialized = false;
	std::atomic<bool> m_bSchedulerInitialized{ false };
	bool m_bTimelineInitialized = false;
	bool m_bResourcesInitialized = false;
	bool m_bSimulationInitialized = false;
};

#endif // __SIR_APPLICATION_H__
