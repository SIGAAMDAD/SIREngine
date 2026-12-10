#include <Core/Events/Queues/SIRSPSCEventRing.h>
#include <Core/Platform/Windows/Input/SIRNativeInputDriverWin32Message.h>
#include <Core/Platform/Windows/Window/SIRNativeWindowDriverWin32.h>
#include <Core/Strings/SIRFixedString.h>
#include <Core/Diagnostics/Crash/SIRCrashHandler.h>
#include "SIRWindowsApplication.h"
#include <Core/Memory/SIRMemoryLayoutPlanner.h>
#include <cstdlib>

SIRWindowsApplication::SIRWindowsApplication( const SIRMemoryProfile& rProfile ) noexcept
	: SIRApplication(),
	  m_Profile( rProfile )
{
}

SIRWindowsApplication::~SIRWindowsApplication() noexcept
{
}

int32_t SIRWindowsApplication::run( void ) noexcept
{
	SIRSIMD::initialize();

	const uint32_t nHidSlotBytes = SIRNativeInputDriverHID::descriptorSlotBytes( m_Profile.Input.Hid );
	if ( !nHidSlotBytes ) {
		return EXIT_FAILURE;
	}

	const uint64_t nHidStride = ( uint64_t( nHidSlotBytes ) + 15 ) & ~UINT64_C( 15 );
	const uint64_t nHidSlots = m_Profile.nHidPoolBytes / nHidStride;
	if ( nHidSlots < m_Profile.Input.Hid.nDevices || nHidSlots > UINT32_MAX ) {
		return EXIT_FAILURE;
	}

	const SIRMemoryLayoutEntry entries[] = { { m_Profile.nPlatformBytes, m_Profile.nPlatformBytes, 0, false, false },
		{ m_Profile.nInputBytes, m_Profile.nInputBytes, 0, false, false },
		{ m_Profile.nHidPoolBytes, m_Profile.nHidPoolBytes, ( ( nHidSlots + 63 ) / 64 ) * 8, false, false } };
	SIRMemoryLayoutResult layout{};
	const SIRMemoryBudgetProfile budget{ m_Profile.Manager.nCommitBudgetBytes, m_Profile.Manager.nCommitBudgetBytes };
	if ( !SIRMemoryLayoutPlanner::preflight( m_Profile.Manager, budget, entries, 3, &layout ) ) {
		return EXIT_FAILURE;
	}

	SIRMemoryManager memory;
	if ( !memory.init( m_Profile.Manager ) ) {
		return EXIT_FAILURE;
	}

	SIRCrashConfig crashConfig{};

	crashConfig.ReportPath = "Logs/Crash.sirc";
	crashConfig.DumpPath = "Logs/Crash.dmp";
	crashConfig.BuildIdentity = "SIREngine-Alpha";

	SIR_CHECK( SIRCrashHandler::initialize( crashConfig ) );

	SIRMemorySegment *pPlatform =
		memory.createSegment( "Platform.Persistent", m_Profile.nPlatformBytes, m_Profile.nPlatformBytes, SIRMemoryDomain::MemoryDomainCore );

	SIRMemorySegment *pInput = memory.createSegment( "Input.Persistent", m_Profile.nInputBytes, m_Profile.nInputBytes, SIRMemoryDomain::MemoryDomainCore );

	SIRMemorySegment *pHid =
		memory.createSegment( "Input.HIDDescriptors", m_Profile.nHidPoolBytes, m_Profile.nHidPoolBytes, SIRMemoryDomain::MemoryDomainCore );

	SIRLinearAllocator platform;
	SIRLinearAllocator input;
	SIRPoolAllocator hid;
	if ( !platform.init( pPlatform ) || !platform.precommit( m_Profile.nPlatformBytes ) || !input.init( pInput ) || !input.precommit( m_Profile.nInputBytes ) ||
		 !hid.init( pHid, nHidSlotBytes ) ) {
		return EXIT_FAILURE;
	}

	SIRSPSCEventRing<SIREventData, 0> eventQueue;
	SIRSpan<SIREventData> pending = platform.allocCommittedArray<SIREventData>( m_Profile.nPendingEvents );
	if ( pending.empty() || !eventQueue.bindStorage( platform.allocCommittedArray<SIREventData>( m_Profile.nEventCapacity ) ) ) {
		return EXIT_FAILURE;
	}

	SIRNativeEventPublisherWin32 eventPublisher( eventQueue, pending );
	SIRNativeInputDriverWin32 inputDriver( eventPublisher );
	if ( !inputDriver.configureStorage( input, hid, m_Profile.Input ) ) {
		return EXIT_FAILURE;
	}

	SIRNativeWindowDriverWin32 windowsDriver( eventPublisher );
	const SIRNativeWindowConfiguration windowConfig{ SIRFixedString<MAX_NATIVE_WINDOW_NAME_LENGTH>(), 0, 0, 1280, 720, 1.0F };
	if ( windowsDriver.attachInputDriver( dynamic_cast<SIRNativeInputDriverWin32Message *>( &inputDriver ) ) != SIRWindowResult::Ok ) {
		return EXIT_FAILURE;
	}
	if ( windowsDriver.initialize() != SIRWindowResult::Ok || windowsDriver.createWindow( windowConfig ) != SIRWindowResult::Ok ) {
		return EXIT_FAILURE;
	}
	if ( windowsDriver.setTitle( "SIREngine" ) != SIRWindowResult::Ok ) {
		windowsDriver.shutdown();
		return EXIT_FAILURE;
	}

	m_bIsRunning = true;
	while ( m_bIsRunning ) {
		const SIRWindowResult eWindowStatus = windowsDriver.pumpEvents();
		if ( eWindowStatus != SIRWindowResult::Ok && eWindowStatus != SIRWindowResult::Busy ) {
			m_bIsRunning = false;
		}
		inputDriver.pumpEvents();
		SIREventData events[64]{};
		const uint32_t nEvents = eventQueue.dequeueBatch( events, static_cast<uint32_t>( _countof( events ) ) );
		for ( uint32_t iEvent = 0; iEvent < nEvents; ++iEvent ) {
			if ( events[iEvent].type == SIREventType::Quit || events[iEvent].type == SIREventType::WindowDestroyed ||
				 events[iEvent].type == SIREventType::WindowCloseRequested ) {
				m_bIsRunning = false;
			}
		}
	}
	windowsDriver.detachInputDriver();
	windowsDriver.shutdown();
	return EXIT_SUCCESS;
}

int WINAPI WinMain( HINSTANCE, HINSTANCE, LPSTR, int )
{
	// Standalone demonstration profile. Engine composition roots supply their own budgets.
	const SIRWindowsApplication::SIRMemoryProfile profile{ { 32ULL << 20, 24ULL << 20, 1ULL << 20, 3 },
		1ULL << 20,
		8ULL << 20,
		8ULL << 20,
		256,
		256,
		{ { 32, 16, 1U << 20 }, { 32, 65536, 128, 128, 32768 }, 32, 16, 64 } };
	SIRWindowsApplication application( profile );

	return application.run();
}
