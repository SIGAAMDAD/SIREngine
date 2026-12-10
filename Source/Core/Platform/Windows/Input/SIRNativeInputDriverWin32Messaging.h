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

#ifndef __SIR_NATIVE_INPUT_DRIVER_WIN32_MESSAGING_H__
#define __SIR_NATIVE_INPUT_DRIVER_WIN32_MESSAGING_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Windows/Window/SIRNativeEventPublisherWin32.h>
#include <Core/Platform/Windows/Input/SIRNativeInputDriverWin32Message.h>

enum class SIRWin32CursorMode : uint8_t
{
	Free,
	Hidden,
	Captured
};

class SIRNativeInputDriverWin32Messaging final : public SIRNativeInputDriverWin32Message
{
public:
	explicit SIRNativeInputDriverWin32Messaging( SIRNativeEventPublisherWin32& eventPublisher ) noexcept;
	~SIRNativeInputDriverWin32Messaging() noexcept override = default;

	SIRNativeInputBackend getBackend( void ) const noexcept override;
	void pumpEvents( void ) noexcept override;
	bool isKeyPressed( SIRKeycode eKey ) const noexcept override;
	bool isMouseButtonPressed( SIRMouseButton eButton ) const noexcept override;
	SIRWin32InputMessageResult handleWindowMessage( const MSG& rMessage ) noexcept override;
	SIRWindowResult onWindowCreated( HWND hWindow, uint32_t nWindowId ) noexcept override;
	void onWindowDestroyed( HWND hWindow, uint32_t nWindowId ) noexcept override;
	void onFocusGained( uint32_t nWindowId ) noexcept override;
	void setPhysicalInputEnabled( bool bEnabled ) noexcept;
	bool setTextEnabled( bool bEnabled ) noexcept;
	uint32_t takeCommittedText( uint32_t *pCodepoints, uint32_t nCapacity ) noexcept;
	uint32_t copyPreeditText( uint32_t *pCodepoints, uint32_t nCapacity, uint32_t *pCaret ) const noexcept;
	bool setCursorMode( SIRWin32CursorMode eMode ) noexcept;
	static uint8_t resolveNativeVirtualKey( uint8_t nVirtualKey, uint16_t nScanCode, bool bExtended ) noexcept;
	static SIRKeycode mapNativeKey( uint8_t nVirtualKey, uint16_t nScanCode, bool bExtended ) noexcept;
	static SIRScancode mapNativeScanCode( uint16_t nScanCode, bool bExtended ) noexcept;
	void onFocusLost( uint32_t nWindowId ) noexcept override;

private:
	SIRWindowResult handleKeyEvent( const MSG& rMessage, bool bDown ) noexcept;
	SIRWindowResult handleMouseMoveEvent( const MSG& rMessage ) noexcept;
	SIRWindowResult handleMouseButtonEvent( const MSG& rMessage, SIRMouseButton eButton, bool bDown ) noexcept;
	SIRWindowResult handleMouseWheelEvent( const MSG& rMessage, bool bHorizontal ) noexcept;
	SIRWindowResult publishKeyEvent( const MSG& rMessage, bool bDown, bool bRepeat ) noexcept;
	SIRWindowResult publishMouseButtonEvent( const MSG& rMessage, SIRMouseButton eButton, bool bDown ) noexcept;

	void appendUtf16( uint16_t nUnit ) noexcept;
	void appendCodepoint( uint32_t nCodepoint ) noexcept;
	void updatePreedit( HWND hWindow ) noexcept;
	bool updateCursorCapture( void ) noexcept;
	SIRNativeEventPublisherWin32& m_EventPublisher;
	HWND m_hWindow = nullptr;
	uint32_t m_nWindowId = 0;
	uint32_t m_szCommitted[256] = {};
	uint32_t m_szPreedit[128] = {};
	uint32_t m_nCommittedCount = 0;
	uint32_t m_nPreeditCount = 0;
	uint32_t m_nPreeditCaret = 0;
	uint16_t m_nPendingHighSurrogate = 0;
	SIRWin32CursorMode m_eCursorMode = SIRWin32CursorMode::Free;
	bool m_bFocused = false;
	bool m_bCursorCaptured = false;
	bool m_bTextEnabled = true;
	bool m_bPhysicalInputEnabled = true;
	bool m_bKeysDown[256] = {};
	bool m_bExtendedKeysDown[256] = {};
	uint16_t m_nKeyScanCodes[256] = {};
	bool m_bMousePositionValid = false;
	float m_fMouseX = 0.0F;
	float m_fMouseY = 0.0F;
	uint32_t m_nMouseButtonState = 0;
	uint32_t m_nFocusLostWindowId = 0;
	bool m_bFocusReleasePending = false;
};

#endif // __SIR_NATIVE_INPUT_DRIVER_WIN32_MESSAGING_H__
