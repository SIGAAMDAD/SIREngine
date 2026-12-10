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

#ifndef __SIR_NATIVE_INPUT_DRIVER_RAW_INPUT_H__
#define __SIR_NATIVE_INPUT_DRIVER_RAW_INPUT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Windows/Input/SIRNativeInputDriverWin32Message.h>
#include <Core/Platform/Windows/Window/SIRNativeEventPublisherWin32.h>
#include <Core/Platform/Windows/Input/SIRRawInputDecoder.h>
#include <Core/Memory/Allocators/SIRLinearAllocator.h>

using SIRRawHidDeviceSink = void ( * )( void *pUserData, HANDLE hDevice ) noexcept;
using SIRRawHidReportSink = void ( * )( void *pUserData, const SIRRawInputReportView& rReport, uint32_t nDeviceId ) noexcept;

// Native owner-thread collector. Generic HID reports are exposed as borrowed
// views; the future device/profile layer owns interpretation and arbitration.
class SIRNativeInputDriverRawInput final : public SIRNativeInputDriverWin32Message
{
public:
	explicit SIRNativeInputDriverRawInput( SIRNativeEventPublisherWin32& rPublisher ) noexcept;
	~SIRNativeInputDriverRawInput() noexcept override;

	SIRNativeInputBackend getBackend( void ) const noexcept override;
	void pumpEvents( void ) noexcept override;
	bool isKeyPressed( SIRKeycode eKey ) const noexcept override;
	bool isMouseButtonPressed( SIRMouseButton eButton ) const noexcept override;
	SIRWin32InputMessageResult handleWindowMessage( const MSG& rMessage ) noexcept override;
	SIRWindowResult onWindowCreated( HWND hWindow, uint32_t nWindowId ) noexcept override;
	void onWindowDestroyed( HWND hWindow, uint32_t nWindowId ) noexcept override;
	void onFocusGained( uint32_t nWindowId ) noexcept override;
	void onFocusLost( uint32_t nWindowId ) noexcept override;

	struct SIRStorageConfig
	{
		uint32_t nDevices;
		uint32_t nUsages;
		uint32_t nReportBytes;
	};

	bool configureStorage( SIRLinearAllocator& rArena, const SIRStorageConfig& rConfig ) noexcept;
	bool registerHidUsage( uint16_t nUsagePage, uint16_t nUsage ) noexcept;
	void setHidReportSink( SIRRawHidReportSink pSink, void *pUserData ) noexcept;
	void setHidDeviceSink( SIRRawHidDeviceSink pSink, void *pUserData ) noexcept;
	bool isRegistered( void ) const noexcept;

private:
	struct SIRRawDevice
	{
		HANDLE hNative = nullptr;
		uint32_t nDeviceId = 0;
		DWORD nType = RIM_TYPEHID;
		bool bConnected = false;
		bool bPendingRemoval = false;
		bool bKeysDown[256] = {};
		uint16_t nScanCodes[256] = {};
		bool bExtended[256] = {};
		uint32_t nButtons = 0;
		bool bAbsoluteValid = false;
		float fAbsoluteX = 0.0F;
		float fAbsoluteY = 0.0F;
	};

	struct SIRRawPointerPosition
	{
		float fX = 0.0F;
		float fY = 0.0F;
	};

	struct SIRHidUsage
	{
		uint16_t nPage = 0;
		uint16_t nUsage = 0;
	};

	bool isNativeKeyPressed( uint8_t nVirtualKey ) const noexcept;
	SIRRawDevice *findDevice( HANDLE hNative ) noexcept;
	SIRRawDevice *acquireDevice( HANDLE hNative, DWORD nType ) noexcept;
	SIRWindowResult publishDeviceChange( SIRRawDevice& rDevice, bool bConnected ) noexcept;
	SIRWindowResult releaseDeviceState( SIRRawDevice& rDevice ) noexcept;
	SIRWindowResult consumeReport( const SIRRawInputReportView& rReport ) noexcept;
	SIRWindowResult consumeKeyboard( SIRRawDevice& rDevice, const RAWKEYBOARD& rKey ) noexcept;
	SIRWindowResult consumeMouse( SIRRawDevice& rDevice, const RAWMOUSE& rMouse ) noexcept;
	SIRWindowResult publishMouseButton( SIRRawDevice& rDevice, SIRMouseButton eButton, bool bDown, const SIRRawPointerPosition& rPosition ) noexcept;
	SIRWindowResult publishMouseWheel( SIRRawDevice& rDevice, int16_t nDelta, bool bHorizontal, const SIRRawPointerPosition& rPosition ) noexcept;
	SIRWindowResult processNativeInput( HRAWINPUT hInput ) noexcept;
	SIRWindowResult processDeviceChange( WPARAM wParam, LPARAM lParam ) noexcept;
	SIRWindowResult decodeBufferedReport( const void *pData, uint32_t nBytes ) noexcept;
	void queryCursorPosition( float *pX, float *pY ) const noexcept;
	void unregisterDevices( void ) noexcept;

	SIRNativeEventPublisherWin32& m_Publisher;
	HWND m_hWindow = nullptr;
	uint32_t m_nWindowId = 0;
	uint32_t m_nNextDeviceId = 1;
	SIRSpan<SIRRawDevice> m_Devices{};
	SIRSpan<SIRHidUsage> m_Usages{};
	SIRSpan<RAWINPUTDEVICE> m_NativeUsages{};
	void *m_pReport{};
	uint32_t m_nReportBytes{};
	bool m_bReportBusy{};
	uint32_t m_nUsageCount = 0;
	SIRRawHidReportSink m_pHidSink = nullptr;
	SIRRawHidDeviceSink m_pHidDeviceSink = nullptr;
	void *m_pHidDeviceUserData = nullptr;
	void *m_pHidUserData = nullptr;
	bool m_bFocused = false;
	bool m_bReleasePending = false;
};

#endif // __SIR_NATIVE_INPUT_DRIVER_RAW_INPUT_H__
