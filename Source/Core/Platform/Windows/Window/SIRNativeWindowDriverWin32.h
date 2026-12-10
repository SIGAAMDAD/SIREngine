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

#ifndef __SIR_NATIVE_WINDOW_DRIVER_WIN32_H__
#define __SIR_NATIVE_WINDOW_DRIVER_WIN32_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Events/Queues/SIRSPSCEventRing.h>
#include <Core/Platform/Shared/Window/SIRNativeWindowDriver.h>
#include <Core/Platform/Shared/Window/SIRWindowTypes.h>
#include <Core/Platform/Windows/Window/SIRNativeEventPublisherWin32.h>
#include <Core/Platform/Windows/Input/SIRNativeInputDriverWin32Message.h>

/// Authoritative owner of a native Win32 window and its message pump.
class SIRNativeWindowDriverWin32 final : public SIRNativeWindowDriver
{
public:
	explicit SIRNativeWindowDriverWin32( SIRNativeEventPublisherWin32& eventPublisher ) noexcept;
	~SIRNativeWindowDriverWin32() noexcept override;

	SIRWindowResult initialize( void ) noexcept override;
	SIRWindowResult createWindow( const SIRNativeWindowConfiguration& config ) noexcept override;
	void shutdown( void ) noexcept override;

	SIRWindowResult setTitle( const char *pszWindowTitle ) noexcept override;
	SIRWindowResult setPosition( uint32_t nPositionX, uint32_t nPositionY ) noexcept override;
	SIRWindowResult setSize( uint32_t nWidth, uint32_t nHeight ) noexcept override;
	SIRWindowResult pumpEvents( void ) noexcept override;

	SIRWindowResult destroyWindow( void ) noexcept;
	bool isServerLost( void ) const noexcept;
	SIRWindowResult attachInputDriver( SIRNativeInputDriverWin32Message *pInputDriver ) noexcept;
	void detachInputDriver( void ) noexcept;

private:
	SIRWindowResult createWindowNative( const SIRNativeWindowConfiguration& config ) noexcept;
	SIRWindowResult pumpEventsNative( void ) noexcept;
	SIRWindowResult processWindowMessage( HWND hWindow, UINT nMessage, WPARAM wParam, LPARAM lParam ) noexcept;
	SIRWindowResult queueWindowEvent( SIREventType eType, uint32_t nWindowId, int32_t nData1 = 0, int32_t nData2 = 0 ) noexcept;
	void shutdownNative( void ) noexcept;
	SIRWindowResult handleWindowSizeChanged( uint32_t nWindowId, WPARAM wParam, LPARAM lParam ) noexcept;

	static LRESULT CALLBACK windowProc( HWND hWindow, UINT nMessage, WPARAM nWParam, LPARAM nLParam );
	static BOOL adjustWindowFrame( RECT *pFrame, DWORD nStyle, DWORD nExStyle, HWND hWindow ) noexcept;
	static uint64_t getEventTimestamp( void ) noexcept;
	static bool registerWindowClass( void ) noexcept;
	static void unregisterWindowClass( void ) noexcept;

	HINSTANCE m_hInstance = nullptr;
	HWND m_hWindow = nullptr;
	uint32_t m_nWindowWidth = 0;
	uint32_t m_nWindowHeight = 0;
	int32_t m_nWindowX = 0;
	int32_t m_nWindowY = 0;
	uint32_t m_nWindowGeneration = 0;
	SIRNativeEventPublisherWin32& m_EventPublisher;
	SIRNativeInputDriverWin32Message *m_pInputDriver = nullptr;
	bool m_bWindowLost = false;
};

#endif // __SIR_NATIVE_WINDOW_DRIVER_WIN32_H__
