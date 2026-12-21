#include <Core/SIRPCH.h>

#include <Core/Events/Queues/SIRSPSCEventRing.h>
#include <Core/Input/SIRInputSystem.h>
#include <Core/Platform/Headless/SIRWindowDriverHeadless.h>
#include <Core/Memory/Pointers/SIRSharedPtr.h>
#include <Core/Platform/Shared/SIRApplication.h>
#include <Core/Platform/Shared/SIREventTypes.h>
#include <Core/Platform/Shared/Threading/SIRThread.h>
#include <Core/Platform/Shared/Window/SIRNativeWindowDriver.h>
#include <Core/Platform/Shared/Window/SIRWindowDriverSelection.h>
#include <Core/Strings/SIRFixedString.h>
#include <cstdlib>
#include <cstring>
#include <new>

#if defined( SIR_PLATFORM_SDL_AVAILABLE ) && SIR_PLATFORM_SDL_AVAILABLE
	#include <Core/Platform/SDL/Input/SIRNativeInputDriverSDL.h>
	#include <Core/Platform/SDL/Window/SIRNativeWindowDriverSDL.h>
#endif
#if defined( SIR_WINDOW_X11_AVAILABLE ) && SIR_WINDOW_X11_AVAILABLE
	#include <Core/Platform/Linux/Window/SIRNativeWindowDriverX11.h>
#endif

class SIRLinuxApplication final : public SIRApplication
{
public:
	explicit SIRLinuxApplication( const SIRApplicationProfile& rProfile ) noexcept
		: SIRApplication( rProfile ),
		  m_ePreference( rProfile.eWindowBackend )
	{
	}

	~SIRLinuxApplication() noexcept override
	{
		shutdown();
	}

private:
	bool initializePlatform( void ) noexcept override
	{
		if ( !m_Queue.bindStorage( SIRSpan<SIREventData>( m_Events, EVENT_CAPACITY ) ) ) {
			return false;
		}
		SIRWindowDriverCandidates candidates{ nullptr, nullptr, nullptr, false };
		if ( !constructDriver( m_HeadlessStorage, m_Queue, m_pHeadless ) ) {
			return false;
		}
		candidates.pHeadless = m_pHeadless;
#if defined( SIR_PLATFORM_SDL_AVAILABLE ) && SIR_PLATFORM_SDL_AVAILABLE
		if ( !constructDriver( m_InputStorage, m_Queue, m_pInput ) || !constructDriver( m_SDLStorage, m_Queue, m_pSDL ) ) {
			shutdownPlatform();
			return false;
		}
		if ( m_pSDL->attachInputDriver( *m_pInput ) != SIRWindowResult::Ok ) {
			shutdownPlatform();
			return false;
		}
		if ( !SIRTryAdoptShared(
				 static_cast<SIRNativeInputDriver *>( m_pInput ),
				 []( SIRNativeInputDriver *pInput ) noexcept {
					 pInput->~SIRNativeInputDriver();
				 },
				 m_InputOwner
			 ) ) {
			shutdownPlatform();
			return false;
		}
		m_pInputSystem = new ( m_InputSystemStorage ) SIRInputSystem( m_InputOwner );
		if ( m_pInputSystem->initialize() != SIRSystemResult::SystemOk ) {
			shutdownPlatform();
			return false;
		}
		candidates.pSDL = m_pSDL;
#endif
#if defined( SIR_WINDOW_X11_AVAILABLE ) && SIR_WINDOW_X11_AVAILABLE
		if ( !constructDriver( m_X11Storage, m_Queue, m_pX11 ) ) {
			shutdownPlatform();
			return false;
		}
		candidates.pNative = m_pX11;
#endif
#if defined( SIR_PREFER_NATIVE_WINDOW ) && SIR_PREFER_NATIVE_WINDOW
		candidates.bPreferNative = true;
#endif
		SIRFixedString<MAX_NATIVE_WINDOW_NAME_LENGTH> title;
		if ( !title.tryAssign( SIRStringView( "SIREngine" ) ) ) {
			shutdownPlatform();
			return false;
		}
		const SIRNativeWindowConfiguration config{
			title,
			getProfile().nWindowPositionX,
			getProfile().nWindowPositionY,
			getProfile().nWindowWidth,
			getProfile().nWindowHeight,
			getProfile().fWindowDpi
		};
		if ( SIRWindowDriverSelection::open( candidates, m_ePreference, config, m_pSelected ) != SIRWindowResult::Ok ) {
			shutdownPlatform();
			return false;
		}
		return true;
	}

	void pump( void ) noexcept override
	{
		if ( m_ePreference == SIRWindowBackendPreference::Headless ) {
			return;
		}
		if ( !m_pSelected ) {
			requestExit( 1 );
			return;
		}
		const SIRWindowResult eResult = m_pSelected->pumpEvents();
		if ( m_pInputSystem ) {
			m_pInputSystem->update( 0.0F );
		}
		SIREventReadSpan<SIREventData> first{};
		SIREventReadSpan<SIREventData> second{};
		const uint32_t nCount = m_Queue.acquireReadSpans( first, second );
		const SIREventReadSpan<SIREventData> spans[] = { first, second };
		bool bStop = false;
		for ( const SIREventReadSpan<SIREventData>& rSpan : spans ) {
			for ( uint32_t i = 0; i < rSpan.nCount; ++i ) {
				const SIREventType eType = rSpan.pData[i].type;
				bStop = bStop || eType == SIREventType::Quit || eType == SIREventType::WindowCloseRequested || eType == SIREventType::WindowDestroyed;
			}
		}
		if ( nCount != 0 && !m_Queue.commitRead( nCount ) ) {
			requestExit( 1 );
			return;
		}
		if ( eResult != SIRWindowResult::Ok && eResult != SIRWindowResult::Busy ) {
			requestExit( 1 );
			return;
		}
		if ( bStop ) {
			requestExit( 0 );
		}
	}

	void wait( const uint32_t nMilliseconds ) noexcept override
	{
		SIRThread::sleepThread( nMilliseconds );
	}

	void shutdownPlatform( void ) noexcept override
	{
#if defined( SIR_PLATFORM_SDL_AVAILABLE ) && SIR_PLATFORM_SDL_AVAILABLE
		if ( m_pSDL ) {
			static_cast<void>( m_pSDL->detachInputDriver() );
		}
#endif
		if ( m_pSelected ) {
			m_pSelected->shutdown();
			m_pSelected = nullptr;
		}
#if defined( SIR_WINDOW_X11_AVAILABLE ) && SIR_WINDOW_X11_AVAILABLE
		if ( m_pX11 ) {
			m_pX11->~SIRNativeWindowDriverX11();
			m_pX11 = nullptr;
		}
#endif
#if defined( SIR_PLATFORM_SDL_AVAILABLE ) && SIR_PLATFORM_SDL_AVAILABLE
		if ( m_pSDL ) {
			m_pSDL->~SIRNativeWindowDriverSDL();
			m_pSDL = nullptr;
		}
		if ( m_pInputSystem ) {
			static_cast<void>( m_pInputSystem->shutdown() );
			m_pInputSystem->~SIRInputSystem();
			m_pInputSystem = nullptr;
		}
		if ( m_InputOwner ) {
			m_InputOwner = {};
			m_pInput = nullptr;
		} else if ( m_pInput ) {
			m_pInput->~SIRNativeInputDriverSDL();
			m_pInput = nullptr;
		}
#endif
		if ( m_pHeadless ) {
			m_pHeadless->~SIRWindowDriverHeadless();
			m_pHeadless = nullptr;
		}
	}

	template<typename T, size_t N>
	static bool constructDriver( unsigned char ( &rStorage )[N], SIRSPSCEventRing<SIREventData, 0>& rQueue, T *& rpDriver ) noexcept
	{
		static_assert( N >= sizeof( T ), "driver storage is too small" );
		rpDriver = new ( rStorage ) T( rQueue );
		return true;
	}

	static constexpr uint32_t EVENT_CAPACITY = 512;
	SIREventData m_Events[EVENT_CAPACITY]{};
	SIRSPSCEventRing<SIREventData, 0> m_Queue;
	SIRWindowBackendPreference m_ePreference;
	SIRNativeWindowDriver *m_pSelected = nullptr;
	SIRWindowDriverHeadless *m_pHeadless = nullptr;
	alignas( SIRWindowDriverHeadless ) unsigned char m_HeadlessStorage[sizeof( SIRWindowDriverHeadless )]{};
	SIRInputSystem *m_pInputSystem = nullptr;
#if defined( SIR_PLATFORM_SDL_AVAILABLE ) && SIR_PLATFORM_SDL_AVAILABLE
	SIRNativeInputDriverSDL *m_pInput = nullptr;
	SIRNativeWindowDriverSDL *m_pSDL = nullptr;
	SIRSharedPtr<SIRNativeInputDriver> m_InputOwner;
	alignas( SIRInputSystem ) unsigned char m_InputSystemStorage[sizeof( SIRInputSystem )]{};
	alignas( SIRNativeInputDriverSDL ) unsigned char m_InputStorage[sizeof( SIRNativeInputDriverSDL )]{};
	alignas( SIRNativeWindowDriverSDL ) unsigned char m_SDLStorage[sizeof( SIRNativeWindowDriverSDL )]{};
#endif
#if defined( SIR_WINDOW_X11_AVAILABLE ) && SIR_WINDOW_X11_AVAILABLE
	SIRNativeWindowDriverX11 *m_pX11 = nullptr;
	alignas( SIRNativeWindowDriverX11 ) unsigned char m_X11Storage[sizeof( SIRNativeWindowDriverX11 )]{};
#endif
};

int main( int argc, char **argv )
{
	SIRWindowBackendPreference ePreference = SIRWindowBackendPreference::Auto;
	for ( int32_t i = 1; i < argc; ++i ) {
		if ( strcmp( argv[i], "--window=sdl" ) == 0 ) {
			ePreference = SIRWindowBackendPreference::Sdl;
		} else if ( strcmp( argv[i], "--window=native" ) == 0 ) {
			ePreference = SIRWindowBackendPreference::Native;
		} else if ( strcmp( argv[i], "--window=headless" ) == 0 ) {
			ePreference = SIRWindowBackendPreference::Headless;
		} else if ( strcmp( argv[i], "--window=auto" ) == 0 ) {
			ePreference = SIRWindowBackendPreference::Auto;
		}
	}
	SIRApplicationProfile profile{};
	profile.eWindowBackend = ePreference;
	SIRLinuxApplication application( profile );
	if ( !application.initialize() ) {
		return EXIT_FAILURE;
	}
	return application.run();
}
