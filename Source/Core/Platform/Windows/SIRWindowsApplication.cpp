#include "SIRWindowsApplication.h"

#include <Core/Diagnostics/Crash/SIRCrashHandler.h>
#include <Core/Events/Queues/SIRSPSCEventRing.h>
#include <Core/Memory/SIRMemoryLayoutPlanner.h>
#include <Core/Platform/Shared/Window/SIRNativeWindowDriver.h>
#include <Core/Platform/Windows/Window/SIRNativeEventPublisherWin32.h>
#include <Core/Platform/Windows/Window/SIRNativeWindowDriverWin32.h>
#include <Core/Strings/SIRFixedString.h>
#include <cstdlib>
#include <Windows.h>

SIRWindowsApplication::SIRWindowsApplication( const SIRMemoryProfile& rProfile, const SIRApplicationProfile& rApplicationProfile ) noexcept
	: SIRApplication( rApplicationProfile ),
	  m_Profile( rProfile )
{
	SIRSIMD::initialize();
}

SIRWindowsApplication::~SIRWindowsApplication() noexcept
{
	shutdown();
}

bool SIRWindowsApplication::initializePlatform( void ) noexcept
{
	const SIRApplicationProfile& rProfile = getProfile();
	if ( rProfile.eWindowBackend == SIRWindowBackendPreference::Headless ) {
		m_bHeadless = true;
		return true;
	}

	// The Win32 host currently supplies the native backend. SDL can still be
	// selected by other hosts, but is not silently substituted here because its
	// event and input lifetimes must be owned by this application instance.
	if ( rProfile.eWindowBackend == SIRWindowBackendPreference::Sdl ) {
		return false;
	}

	const uint32_t nHidSlotBytes = SIRNativeInputDriverHID::descriptorSlotBytes( m_Profile.Input.Hid );
	if ( !nHidSlotBytes ) {
		return false;
	}
	const uint64_t nHidStride = ( uint64_t( nHidSlotBytes ) + 15 ) & ~UINT64_C( 15 );
	const uint64_t nHidSlots = m_Profile.nHidPoolBytes / nHidStride;
	if ( nHidSlots < m_Profile.Input.Hid.nDevices || nHidSlots > UINT32_MAX ) {
		return false;
	}

	const SIRMemoryLayoutEntry entries[] = {
		{ m_Profile.nPlatformBytes, m_Profile.nPlatformBytes, 0, false, false },
		{ m_Profile.nInputBytes, m_Profile.nInputBytes, 0, false, false },
		{ m_Profile.nHidPoolBytes, m_Profile.nHidPoolBytes, ( ( nHidSlots + 63 ) / 64 ) * 8, false, false }
	};
	SIRMemoryLayoutResult layout{};
	const SIRMemoryConfig& memoryConfig = rProfile.Memory;
	const SIRMemoryBudgetProfile budget{ memoryConfig.nCommitBudgetBytes, memoryConfig.nCommitBudgetBytes };
	if ( !SIRMemoryLayoutPlanner::preflight( memoryConfig, budget, entries, 3, &layout ) ) {
		return false;
	}

	SIRCrashConfig crashConfig{};
	crashConfig.ReportPath = "Logs/Crash.sirc";
	crashConfig.DumpPath = "Logs/Crash.dmp";
	crashConfig.BuildIdentity = "SIREngine-Alpha";
	if ( !SIRCrashHandler::initialize( crashConfig ) ) {
		return false;
	}
	m_bCrashHandlerInitialized = true;

	SIRMemoryManager& memory = getMemoryManager();
	m_pPlatformSegment = memory.createSegment( "Platform.Persistent", m_Profile.nPlatformBytes, m_Profile.nPlatformBytes, SIRMemoryDomain::MemoryDomainCore );
	m_pInputSegment = memory.createSegment( "Input.Persistent", m_Profile.nInputBytes, m_Profile.nInputBytes, SIRMemoryDomain::MemoryDomainCore );
	m_pHidSegment = memory.createSegment( "Input.HIDDescriptors", m_Profile.nHidPoolBytes, m_Profile.nHidPoolBytes, SIRMemoryDomain::MemoryDomainCore );
	if ( !m_pPlatformSegment || !m_pInputSegment || !m_pHidSegment || !m_PlatformAllocator.init( m_pPlatformSegment ) ||
		 !m_PlatformAllocator.precommit( m_Profile.nPlatformBytes ) || !m_InputAllocator.init( m_pInputSegment ) ||
		 !m_InputAllocator.precommit( m_Profile.nInputBytes ) || !m_HidAllocator.init( m_pHidSegment, nHidSlotBytes ) ) {
		return false;
	}

	SIRSpan<SIREventData> pending = m_PlatformAllocator.allocCommittedArray<SIREventData>( m_Profile.nPendingEvents );
	SIRSpan<SIREventData> events = m_PlatformAllocator.allocCommittedArray<SIREventData>( m_Profile.nEventCapacity );
	if ( pending.empty() || events.empty() || !m_EventQueue.bindStorage( events ) ) {
		return false;
	}

	void *pPublisherStorage = m_PlatformAllocator.allocCommitted( sizeof( SIRNativeEventPublisherWin32 ), alignof( SIRNativeEventPublisherWin32 ) );
	if ( !pPublisherStorage ) {
		return false;
	}
	m_pPublisher = new ( pPublisherStorage ) SIRNativeEventPublisherWin32( m_EventQueue, pending );
	void *pInputStorage = m_PlatformAllocator.allocCommitted( sizeof( SIRNativeInputDriverWin32 ), alignof( SIRNativeInputDriverWin32 ) );
	if ( !pInputStorage ) {
		shutdownPlatform();
		return false;
	}
	m_pInputDriver = new ( pInputStorage ) SIRNativeInputDriverWin32( *m_pPublisher );
	if ( !m_pInputDriver->configureStorage( m_InputAllocator, m_HidAllocator, m_Profile.Input ) ) {
		shutdownPlatform();
		return false;
	}
	if ( !SIRTryAdoptShared<SIRNativeInputDriver>(
			 m_pInputDriver,
			 []( SIRNativeInputDriver *pInput ) noexcept {
				 pInput->~SIRNativeInputDriver();
			 },
			 m_InputOwner
		 ) ) {
		shutdownPlatform();
		return false;
	}
	void *pInputSystemStorage = m_PlatformAllocator.allocCommitted( sizeof( SIRInputSystem ), alignof( SIRInputSystem ) );
	if ( !pInputSystemStorage ) {
		shutdownPlatform();
		return false;
	}
	m_pInputSystem = new ( pInputSystemStorage ) SIRInputSystem( m_InputOwner );
	if ( m_pInputSystem->initialize() != SIRSystemResult::SystemOk ) {
		shutdownPlatform();
		return false;
	}

	void *pWindowStorage = m_PlatformAllocator.allocCommitted( sizeof( SIRNativeWindowDriverWin32 ), alignof( SIRNativeWindowDriverWin32 ) );
	if ( !pWindowStorage ) {
		shutdownPlatform();
		return false;
	}
	m_pWindowDriver = new ( pWindowStorage ) SIRNativeWindowDriverWin32( *m_pPublisher );
	if ( m_pWindowDriver->attachInputDriver( static_cast<SIRNativeInputDriverWin32Message *>( m_pInputDriver ) ) != SIRWindowResult::Ok ) {
		shutdownPlatform();
		return false;
	}
	SIRWindowResult result = m_pWindowDriver->initialize();
	SIRFixedString<MAX_NATIVE_WINDOW_NAME_LENGTH> title;
	if ( !title.tryAssign( SIRStringView( "SIREngine" ) ) ) {
		shutdownPlatform();
		return false;
	}
	const SIRNativeWindowConfiguration
		windowConfig{ title, rProfile.nWindowPositionX, rProfile.nWindowPositionY, rProfile.nWindowWidth, rProfile.nWindowHeight, rProfile.fWindowDpi };
	if ( result == SIRWindowResult::Ok ) {
		result = m_pWindowDriver->createWindow( windowConfig );
	}
	if ( result != SIRWindowResult::Ok || m_pWindowDriver->setTitle( "SIREngine" ) != SIRWindowResult::Ok ) {
		shutdownPlatform();
		return false;
	}
	return true;
}

void SIRWindowsApplication::pump( void ) noexcept
{
	if ( m_bHeadless ) {
		return;
	}
	if ( !m_pWindowDriver || !m_pInputDriver ) {
		requestExit( 1 );
		return;
	}
	const SIRWindowResult windowStatus = m_pWindowDriver->pumpEvents();
	if ( windowStatus != SIRWindowResult::Ok && windowStatus != SIRWindowResult::Busy ) {
		requestExit( 1 );
		return;
	}
	if ( m_pInputSystem ) {
		m_pInputSystem->update( 0.0F );
	}
	SIREventData events[64]{};
	const uint32_t count = m_EventQueue.dequeueBatch( events, static_cast<uint32_t>( _countof( events ) ) );
	for ( uint32_t i = 0; i < count; ++i ) {
		if ( events[i].type == SIREventType::Quit || events[i].type == SIREventType::WindowDestroyed || events[i].type == SIREventType::WindowCloseRequested ) {
			requestExit( 0 );
			return;
		}
	}
}

void SIRWindowsApplication::wait( uint32_t nMilliseconds ) noexcept
{
	::Sleep( nMilliseconds );
}

void SIRWindowsApplication::shutdownPlatform( void ) noexcept
{
	if ( m_pWindowDriver ) {
		m_pWindowDriver->detachInputDriver();
		m_pWindowDriver->shutdown();
		m_pWindowDriver->~SIRNativeWindowDriverWin32();
		m_pWindowDriver = nullptr;
	}
	if ( m_pInputSystem ) {
		static_cast<void>( m_pInputSystem->shutdown() );
		m_pInputSystem->~SIRInputSystem();
		m_pInputSystem = nullptr;
	}
	if ( m_InputOwner ) {
		m_InputOwner = {};
		m_pInputDriver = nullptr;
	} else if ( m_pInputDriver ) {
		m_pInputDriver->~SIRNativeInputDriverWin32();
		m_pInputDriver = nullptr;
	}
	if ( m_pPublisher ) {
		m_pPublisher->~SIRNativeEventPublisherWin32();
		m_pPublisher = nullptr;
	}
	if ( m_bCrashHandlerInitialized ) {
		m_bCrashHandlerInitialized = false;
		static_cast<void>( SIRCrashHandler::shutdown() );
	}
}

int WINAPI WinMain( HINSTANCE, HINSTANCE, LPSTR, int )
{
	const SIRWindowsApplication::SIRMemoryProfile
		platformProfile{ 1ULL << 20U, 8ULL << 20U, 8ULL << 20U, 256, 256, { { 32, 16, 1U << 20U }, { 32, 65536, 128, 128, 32768 }, 32, 16, 64 } };
	SIRApplicationProfile profile{};
	profile.Memory = { 32ULL << 20U, 24ULL << 20U, 1ULL << 20U, 16 };
	SIRWindowsApplication application( platformProfile, profile );
	if ( !application.initialize() ) {
		return EXIT_FAILURE;
	}
	const int32_t result = application.run();
	application.shutdown();
	return result;
}
