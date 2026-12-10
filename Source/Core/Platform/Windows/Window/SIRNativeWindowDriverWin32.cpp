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

#include <Core/Platform/Shared/System/SIRPlatformTime.h>
#include "SIRNativeWindowDriverWin32.h"
#include <Core/Platform/Shared/Window/SIRWindowTypes.h>
#include <Core/Platform/Shared/SIREventTypes.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>

#include <winuser.h>
#include <windowsx.h>

static constexpr wchar_t s_szWindowClass[] = L"SIREngineNativeWindow";
static SRWLOCK s_WindowClassLock = SRWLOCK_INIT;
static uint32_t s_nWindowClassUsers = 0;
static bool s_bWindowClassOwned = false;

uint64_t SIRNativeWindowDriverWin32::getEventTimestamp( void ) noexcept
{
	return SIRPlatformTime::getMonotonicNanoseconds();
}

BOOL SIRNativeWindowDriverWin32::adjustWindowFrame( RECT *pFrame, DWORD nStyle, DWORD nExStyle, HWND hWindow ) noexcept
{
	const HMODULE hUser32 = GetModuleHandleW( L"user32.dll" );
	if ( hUser32 != nullptr ) {
		typedef UINT( WINAPI * sirGetDpiFn_t )( HWND );
		typedef UINT( WINAPI * sirGetSystemDpiFn_t )( void );
		typedef BOOL( WINAPI * sirAdjustForDpiFn_t )( LPRECT, DWORD, BOOL, DWORD, UINT );
		const sirGetDpiFn_t pGetDpi = reinterpret_cast<sirGetDpiFn_t>( GetProcAddress( hUser32, "GetDpiForWindow" ) );
		const sirGetSystemDpiFn_t pGetSystemDpi = reinterpret_cast<sirGetSystemDpiFn_t>( GetProcAddress( hUser32, "GetDpiForSystem" ) );
		const sirAdjustForDpiFn_t pAdjust = reinterpret_cast<sirAdjustForDpiFn_t>( GetProcAddress( hUser32, "AdjustWindowRectExForDpi" ) );
		const UINT nDpi = hWindow != nullptr && pGetDpi != nullptr ? pGetDpi( hWindow ) : pGetSystemDpi != nullptr ? pGetSystemDpi() : 96;
		if ( pAdjust != nullptr && nDpi != 0 ) {
			return pAdjust( pFrame, nStyle, FALSE, nExStyle, nDpi );
		}
	}
	return AdjustWindowRectEx( pFrame, nStyle, FALSE, nExStyle );
}

bool SIRNativeWindowDriverWin32::registerWindowClass( void ) noexcept
{
	AcquireSRWLockExclusive( &s_WindowClassLock );
	if ( s_nWindowClassUsers == std::numeric_limits<uint32_t>::max() ) {
		ReleaseSRWLockExclusive( &s_WindowClassLock );
		return false;
	}
	if ( s_nWindowClassUsers == 0 ) {
		WNDCLASSW definition{};
		definition.lpfnWndProc = windowProc;
		definition.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
		definition.hInstance = GetModuleHandleW( nullptr );
		definition.hCursor = LoadCursorW( nullptr, MAKEINTRESOURCEW( 32512 ) );
		definition.lpszClassName = s_szWindowClass;
		const ATOM nClass = RegisterClassW( &definition );
		if ( nClass == 0 ) {
			if ( GetLastError() != ERROR_CLASS_ALREADY_EXISTS ) {
				ReleaseSRWLockExclusive( &s_WindowClassLock );
				return false;
			}
			WNDCLASSW existing{};
			if ( !GetClassInfoW( definition.hInstance, s_szWindowClass, &existing ) || existing.lpfnWndProc != windowProc ) {
				ReleaseSRWLockExclusive( &s_WindowClassLock );
				return false;
			}
		} else {
			s_bWindowClassOwned = true;
		}
	}
	++s_nWindowClassUsers;
	ReleaseSRWLockExclusive( &s_WindowClassLock );
	return true;
}

void SIRNativeWindowDriverWin32::unregisterWindowClass( void ) noexcept
{
	AcquireSRWLockExclusive( &s_WindowClassLock );
	if ( s_nWindowClassUsers != 0 ) {
		--s_nWindowClassUsers;
		if ( s_nWindowClassUsers == 0 && s_bWindowClassOwned ) {
			if ( UnregisterClassW( s_szWindowClass, GetModuleHandleW( nullptr ) ) ) {
				s_bWindowClassOwned = false;
			}
		}
	}
	ReleaseSRWLockExclusive( &s_WindowClassLock );
}

SIRNativeWindowDriverWin32::SIRNativeWindowDriverWin32( SIRNativeEventPublisherWin32& eventPublisher ) noexcept
	: SIRNativeWindowDriver( eventPublisher.eventQueue() ),
	  m_EventPublisher( eventPublisher )
{
}

SIRNativeWindowDriverWin32::~SIRNativeWindowDriverWin32() noexcept
{
	detachInputDriver();
	shutdown();
}

bool SIRNativeWindowDriverWin32::isServerLost( void ) const noexcept
{
	// Win32 has no display-server transport that can be lost; window loss is
	// reported through the WindowDestroyed event instead.
	return false;
}

SIRWindowResult SIRNativeWindowDriverWin32::queueWindowEvent( SIREventType eType, uint32_t nWindowId, int32_t nData1, int32_t nData2 ) noexcept
{
	SIREventData event{};
	event.type = eType;
	event.timestamp = getEventTimestamp();
	event.window.windowId = nWindowId;
	event.window.data1 = nData1;
	event.window.data2 = nData2;

	return m_EventPublisher.publish( event );
}

SIRWindowResult SIRNativeWindowDriverWin32::attachInputDriver( SIRNativeInputDriverWin32Message *pInputDriver ) noexcept
{
	if ( pInputDriver == nullptr ) {
		return SIRWindowResult::InvalidArgument;
	}
	if ( m_pInputDriver == pInputDriver ) {
		return SIRWindowResult::Ok;
	}
	if ( m_pInputDriver != nullptr ) {
		return SIRWindowResult::Busy;
	}
	if ( m_hWindow != nullptr ) {
		const SIRWindowResult eResult = pInputDriver->onWindowCreated( m_hWindow, m_nWindowGeneration );
		if ( eResult != SIRWindowResult::Ok ) {
			return eResult;
		}
	}
	m_pInputDriver = pInputDriver;
	return SIRWindowResult::Ok;
}

void SIRNativeWindowDriverWin32::detachInputDriver( void ) noexcept
{
	if ( m_pInputDriver != nullptr && m_hWindow != nullptr ) {
		m_pInputDriver->onWindowDestroyed( m_hWindow, m_nWindowGeneration );
	}
	m_pInputDriver = nullptr;
}

SIRWindowResult SIRNativeWindowDriverWin32::initialize( void ) noexcept
{
	if ( m_hInstance != nullptr ) {
		return SIRWindowResult::Busy;
	}
	m_hInstance = GetModuleHandleW( nullptr );
	if ( m_hInstance == nullptr ) {
		return SIRWindowResult::NativeFailure;
	}
	if ( !registerWindowClass() ) {
		m_hInstance = nullptr;
		return SIRWindowResult::NativeFailure;
	}
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRNativeWindowDriverWin32::createWindow( const SIRNativeWindowConfiguration& config ) noexcept
{
	return createWindowNative( config );
}

SIRWindowResult SIRNativeWindowDriverWin32::createWindowNative( const SIRNativeWindowConfiguration& config ) noexcept
{
	if ( m_hInstance == nullptr ) {
		return SIRWindowResult::Stopped;
	}
	if ( m_hWindow != nullptr ) {
		return SIRWindowResult::Busy;
	}
	if ( config.nWidth == 0 || config.nWidth > std::numeric_limits<uint32_t>::max() ) {
		return SIRWindowResult::InvalidArgument;
	}
	if ( config.nHeight == 0 || config.nHeight > std::numeric_limits<uint32_t>::max() ) {
		return SIRWindowResult::InvalidArgument;
	}
	if ( config.nPositionX > static_cast<uint32_t>( INT_MAX ) || config.nPositionY > static_cast<uint32_t>( INT_MAX ) ) {
		return SIRWindowResult::InvalidArgument;
	}

	const size_t nTitleLength = strnlen( config.szName.cStr(), MAX_NATIVE_WINDOW_NAME_LENGTH + 1U );
	if ( nTitleLength > MAX_NATIVE_WINDOW_NAME_LENGTH ) {
		return SIRWindowResult::InvalidArgument;
	}

	wchar_t szTitle[128] = {};
	if ( nTitleLength != 0 &&
		 MultiByteToWideChar(
			 CP_UTF8, MB_ERR_INVALID_CHARS, config.szName.cStr(), static_cast<int>( nTitleLength ), szTitle, static_cast<int>( _countof( szTitle ) )
		 ) == 0 ) {
		return SIRWindowResult::InvalidArgument;
	}

	RECT frame = { 0, 0, static_cast<LONG>( config.nWidth ), static_cast<LONG>( config.nHeight ) };
	if ( !adjustWindowFrame( &frame, WS_OVERLAPPEDWINDOW, 0, nullptr ) ) {
		return SIRWindowResult::NativeFailure;
	}

	if ( ++m_nWindowGeneration == 0 ) {
		++m_nWindowGeneration;
	}
	const HWND hWindow = CreateWindowExW(
		0,
		s_szWindowClass,
		szTitle,
		WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		frame.right - frame.left,
		frame.bottom - frame.top,
		nullptr,
		nullptr,
		m_hInstance,
		this
	);
	if ( hWindow == nullptr ) {
		return SIRWindowResult::NativeFailure;
	}

	// The window position/size supplied by the caller is honored by moving and
	// sizing after creation, since CW_USEDEFAULT was used to let the window
	// manager place the frame initially.
	if ( !SetWindowPos(
			 hWindow,
			 nullptr,
			 static_cast<int>( config.nPositionX ),
			 static_cast<int>( config.nPositionY ),
			 static_cast<int>( frame.right - frame.left ),
			 static_cast<int>( frame.bottom - frame.top ),
			 SWP_NOZORDER | SWP_NOACTIVATE
		 ) ) {
		static_cast<void>( DestroyWindow( hWindow ) );
		return SIRWindowResult::NativeFailure;
	}

	m_hWindow = hWindow;
	m_nWindowX = static_cast<int32_t>( config.nPositionX );
	m_nWindowY = static_cast<int32_t>( config.nPositionY );
	m_nWindowWidth = config.nWidth;
	m_nWindowHeight = config.nHeight;
	if ( m_pInputDriver != nullptr ) {
		const SIRWindowResult eInput = m_pInputDriver->onWindowCreated( hWindow, m_nWindowGeneration );
		if ( eInput != SIRWindowResult::Ok ) {
			static_cast<void>( DestroyWindow( hWindow ) );
			m_hWindow = nullptr;
			return eInput;
		}
	}

	ShowWindow( hWindow, SW_SHOWNORMAL );
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRNativeWindowDriverWin32::setTitle( const char *pszWindowTitle ) noexcept
{
	if ( pszWindowTitle == nullptr || m_hWindow == nullptr ) {
		return SIRWindowResult::InvalidArgument;
	}

	const size_t nLength = strnlen( pszWindowTitle, MAX_NATIVE_WINDOW_NAME_LENGTH + 1U );
	if ( nLength > MAX_NATIVE_WINDOW_NAME_LENGTH ) {
		return SIRWindowResult::InvalidArgument;
	}

	wchar_t szTitle[128] = {};
	int iResult =
		MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, pszWindowTitle, static_cast<int>( nLength ), szTitle, static_cast<int>( _countof( szTitle ) ) );
	if ( nLength != 0 && iResult == 0 ) {
		return SIRWindowResult::InvalidArgument;
	}
	if ( !SetWindowTextW( m_hWindow, szTitle ) ) {
		return SIRWindowResult::NativeFailure;
	}
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRNativeWindowDriverWin32::setPosition( uint32_t nPositionX, uint32_t nPositionY ) noexcept
{
	if ( nPositionX > static_cast<uint32_t>( INT_MAX ) || nPositionY > static_cast<uint32_t>( INT_MAX ) || m_hWindow == nullptr ) {
		return SIRWindowResult::InvalidArgument;
	}
	if ( !SetWindowPos(
			 m_hWindow, nullptr, static_cast<int>( nPositionX ), static_cast<int>( nPositionY ), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE
		 ) ) {
		return SIRWindowResult::NativeFailure;
	}

	m_nWindowX = static_cast<int32_t>( nPositionX );
	m_nWindowY = static_cast<int32_t>( nPositionY );

	return SIRWindowResult::Ok;
}

SIRWindowResult SIRNativeWindowDriverWin32::setSize( uint32_t nWidth, uint32_t nHeight ) noexcept
{
	if ( nWidth == 0 || nHeight == 0 || nWidth > static_cast<uint32_t>( INT_MAX ) || nHeight > static_cast<uint32_t>( INT_MAX ) || m_hWindow == nullptr ) {
		return SIRWindowResult::InvalidArgument;
	}

	RECT frame = { 0, 0, static_cast<LONG>( nWidth ), static_cast<LONG>( nHeight ) };
	const DWORD nStyle = static_cast<DWORD>( GetWindowLongPtrW( m_hWindow, GWL_STYLE ) );
	const DWORD nExStyle = static_cast<DWORD>( GetWindowLongPtrW( m_hWindow, GWL_EXSTYLE ) );
	if ( !adjustWindowFrame( &frame, nStyle, nExStyle, m_hWindow ) ) {
		return SIRWindowResult::NativeFailure;
	}
	if ( !SetWindowPos( m_hWindow, nullptr, 0, 0, frame.right - frame.left, frame.bottom - frame.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE ) ) {
		return SIRWindowResult::NativeFailure;
	}

	m_nWindowWidth = nWidth;
	m_nWindowHeight = nHeight;
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRNativeWindowDriverWin32::handleWindowSizeChanged( uint32_t nWindowId, WPARAM wParam, LPARAM lParam ) noexcept
{
	switch ( wParam ) {
	case SIZE_MINIMIZED:
		return queueWindowEvent( SIREventType::WindowMinimized, nWindowId );
	case SIZE_MAXIMIZED:
		return queueWindowEvent( SIREventType::WindowMaximized, nWindowId );
	case SIZE_RESTORED:
		return queueWindowEvent( SIREventType::WindowResized, nWindowId );
	default:
		break;
	}

	const SIRWindowResult eResult =
		queueWindowEvent( SIREventType::WindowResized, nWindowId, static_cast<int32_t>( LOWORD( lParam ) ), static_cast<int32_t>( HIWORD( lParam ) ) );
	m_nWindowWidth = static_cast<uint32_t>( LOWORD( lParam ) );
	m_nWindowHeight = static_cast<uint32_t>( HIWORD( lParam ) );

	return eResult;
}

SIRWindowResult SIRNativeWindowDriverWin32::processWindowMessage( HWND hWindow, UINT nMessage, WPARAM wParam, LPARAM lParam ) noexcept
{
	const uint32_t nWindowId = m_nWindowGeneration;
	SIRWindowResult eResult = SIRWindowResult::Ok;

	switch ( nMessage ) {
	case WM_CLOSE:
		eResult = queueWindowEvent( SIREventType::WindowCloseRequested, nWindowId );
		return eResult;
	case WM_DESTROY:
		if ( m_pInputDriver != nullptr ) {
			m_pInputDriver->onWindowDestroyed( hWindow, nWindowId );
		}
		m_bWindowLost = true;
		m_hWindow = nullptr;
		eResult = queueWindowEvent( SIREventType::WindowDestroyed, nWindowId );
		return eResult;
	case WM_SHOWWINDOW:
		eResult = queueWindowEvent( SIREventType::WindowShown, nWindowId );
		break;
	case WM_SIZE:
		return handleWindowSizeChanged( nWindowId, wParam, lParam );
	case WM_MOVE:
		eResult = queueWindowEvent(
			SIREventType::WindowMoved, nWindowId, static_cast<int32_t>( GET_X_LPARAM( lParam ) ), static_cast<int32_t>( GET_Y_LPARAM( lParam ) )
		);
		m_nWindowX = static_cast<int32_t>( GET_X_LPARAM( lParam ) );
		m_nWindowY = static_cast<int32_t>( GET_Y_LPARAM( lParam ) );
		break;
	case WM_SETFOCUS:
		eResult = queueWindowEvent( SIREventType::WindowFocusGained, nWindowId );
		if ( m_pInputDriver != nullptr ) {
			m_pInputDriver->onFocusGained( nWindowId );
		}
		break;
	case WM_KILLFOCUS:
		eResult = queueWindowEvent( SIREventType::WindowFocusLost, nWindowId );
		if ( m_pInputDriver != nullptr ) {
			m_pInputDriver->onFocusLost( nWindowId );
		}
		break;
	case WM_DISPLAYCHANGE: {
		RECT client{};
		if ( GetClientRect( hWindow, &client ) ) {
			eResult = queueWindowEvent(
				SIREventType::WindowDisplayChanged,
				nWindowId,
				static_cast<int32_t>( client.right - client.left ),
				static_cast<int32_t>( client.bottom - client.top )
			);
		}
		break;
	}
	default:
		break;
	}
	return eResult;
}

LRESULT CALLBACK SIRNativeWindowDriverWin32::windowProc( HWND hWindow, UINT nMessage, WPARAM wParam, LPARAM lParam )
{
	if ( nMessage == WM_NCCREATE ) {
		const CREATESTRUCTW *pCreate = reinterpret_cast<const CREATESTRUCTW *>( lParam );
		SIRNativeWindowDriverWin32 *pDriver = static_cast<SIRNativeWindowDriverWin32 *>( pCreate->lpCreateParams );
		SetWindowLongPtrW( hWindow, GWLP_USERDATA, reinterpret_cast<LONG_PTR>( pDriver ) );
	}
	SIRNativeWindowDriverWin32 *pDriver = reinterpret_cast<SIRNativeWindowDriverWin32 *>( GetWindowLongPtrW( hWindow, GWLP_USERDATA ) );
	if ( pDriver == nullptr ) {
		return DefWindowProcW( hWindow, nMessage, wParam, lParam );
	}

	// First publish authoritative window state. The input driver independently
	// decides whether to suppress Win32 default processing for this message.
	static_cast<void>( pDriver->processWindowMessage( hWindow, nMessage, wParam, lParam ) );
	if ( nMessage == WM_CLOSE || nMessage == WM_DESTROY ) {
		return 0;
	}
	if ( pDriver->m_pInputDriver != nullptr ) {
		MSG message{};
		message.hwnd = hWindow;
		message.message = nMessage;
		message.wParam = wParam;
		message.lParam = lParam;
		const SIRWin32InputMessageResult input = pDriver->m_pInputDriver->handleWindowMessage( message );
		if ( input.handled ) {
			return input.result;
		}
	}
	return DefWindowProcW( hWindow, nMessage, wParam, lParam );
}

SIRWindowResult SIRNativeWindowDriverWin32::pumpEvents( void ) noexcept
{
	const SIRWindowResult eQueueStatus = m_EventPublisher.flushPendingEvents();
	if ( eQueueStatus != SIRWindowResult::Ok ) {
		return eQueueStatus;
	}
	return pumpEventsNative();
}

SIRWindowResult SIRNativeWindowDriverWin32::pumpEventsNative( void ) noexcept
{
	if ( m_hInstance == nullptr ) {
		return SIRWindowResult::Stopped;
	}

	MSG message{};
	while ( PeekMessageW( &message, nullptr, 0, 0, PM_REMOVE ) ) {
		if ( message.message == WM_QUIT ) {
			const uint32_t nWindowId = m_hWindow != nullptr ? m_nWindowGeneration : 0u;
			static_cast<void>( queueWindowEvent( SIREventType::Quit, nWindowId ) );
			continue;
		}
		TranslateMessage( &message );
		DispatchMessageW( &message );
	}

	return SIRWindowResult::Ok;
}

SIRWindowResult SIRNativeWindowDriverWin32::destroyWindow( void ) noexcept
{
	const SIRWindowResult eQueueStatus = m_EventPublisher.flushPendingEvents();
	if ( eQueueStatus != SIRWindowResult::Ok ) {
		return eQueueStatus;
	}

	if ( m_bWindowLost ) {
		// WM_DESTROY was already delivered (either by a prior destroyWindow or
		// by an external window teardown); the native HWND is already invalid.
		m_hWindow = nullptr;
		m_bWindowLost = false;
		return SIRWindowResult::Ok;
	}
	if ( m_hWindow == nullptr ) {
		return SIRWindowResult::InvalidHandle;
	}

	// DestroyWindow synchronously delivers WM_DESTROY, which marks the window
	// lost and queues WindowDestroyed exactly once.
	if ( !DestroyWindow( m_hWindow ) ) {
		return SIRWindowResult::NativeFailure;
	}
	m_hWindow = nullptr;
	m_bWindowLost = false;
	return SIRWindowResult::Ok;
}

void SIRNativeWindowDriverWin32::shutdown( void ) noexcept
{
	detachInputDriver();
	if ( m_hWindow != nullptr ) {
		static_cast<void>( DestroyWindow( m_hWindow ) );
		m_hWindow = nullptr;
	}
	shutdownNative();
}

void SIRNativeWindowDriverWin32::shutdownNative( void ) noexcept
{
	m_bWindowLost = false;
	m_nWindowWidth = 0;
	m_nWindowHeight = 0;
	m_nWindowX = 0;
	m_nWindowY = 0;
	m_nWindowGeneration = 0;
	m_hWindow = nullptr;

	unregisterWindowClass();
	m_hInstance = nullptr;
}
