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

#ifndef __SIR_NATIVE_INPUT_DRIVER_WIN32_H__
#define __SIR_NATIVE_INPUT_DRIVER_WIN32_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Windows/Input/SIRNativeInputDriverWin32Message.h>
#include <Core/Platform/Windows/Window/SIRNativeEventPublisherWin32.h>
#include <Core/Platform/Windows/Input/SIRNativeInputDriverWin32Messaging.h>
#include <Core/Platform/Windows/Input/SIRNativeInputDriverRawInput.h>
#include <Core/Platform/Windows/Input/SIRNativeInputDriverXInput.h>
#include <Core/Platform/Windows/Input/SIRNativeInputDriverDirectInput.h>
#include <Core/Platform/Windows/Input/SIRNativeInputDriverGameInput.h>
#include <Core/Platform/Windows/Input/SIRNativeInputDriverHID.h>

// Stable public Windows driver. Message translation and native report collection
// are separate owned drivers; window pump and HWND lifetime remain with WindowDriver.
class SIRNativeInputDriverWin32 final : public SIRNativeInputDriverWin32Message
{
public:
	explicit SIRNativeInputDriverWin32( SIRNativeEventPublisherWin32& rPublisher ) noexcept;
	~SIRNativeInputDriverWin32() noexcept override;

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
		SIRNativeInputDriverRawInput::SIRStorageConfig Raw;
		SIRNativeInputDriverHID::SIRStorageConfig Hid;
		uint32_t nDirectInputDevices;
		uint32_t nGameInputDevices;
		uint32_t nGameInputPending;
	};

	bool configureStorage( SIRLinearAllocator& rArena, SIRPoolAllocator& rHidPool, const SIRStorageConfig& rConfig ) noexcept;
	bool isRawInputEnabled( void ) const noexcept;
	void setRawInputPreferred( bool bPreferred ) noexcept;
	bool setTextEnabled( bool bEnabled ) noexcept;
	uint32_t takeCommittedText( uint32_t *pCodepoints, uint32_t nCapacity ) noexcept;
	uint32_t copyPreeditText( uint32_t *pCodepoints, uint32_t nCapacity, uint32_t *pCaret ) const noexcept;
	bool setCursorMode( SIRWin32CursorMode eMode ) noexcept;
	bool registerHidUsage( uint16_t nUsagePage, uint16_t nUsage ) noexcept;
	void setHidReportSink( SIRRawHidReportSink pSink, void *pUserData ) noexcept;
	bool isXInputAvailable( void ) const noexcept;
	void setXInputEnabled( bool bEnabled ) noexcept;
	uint32_t getXInputDeviceId( uint32_t iSlot ) const noexcept;
	bool vibrateXInput( uint32_t nDeviceId, uint16_t nLeft, uint16_t nRight ) noexcept;
	bool supportsXInputRumble( uint32_t nDeviceId ) const noexcept;
	bool isDirectInputAvailable( void ) const noexcept;
	void setDirectInputEnabled( bool bEnabled ) noexcept;
	void setDirectInputExcludeXInputDevices( bool bExclude ) noexcept;
	bool rescanDirectInputDevices( void ) noexcept;
	uint32_t getDirectInputDeviceCount( void ) const noexcept;
	uint32_t getDirectInputDeviceId( uint32_t iDevice ) const noexcept;
	bool supportsDirectInputForceFeedback( uint32_t nDeviceId ) const noexcept;
	bool setDirectInputConstantForce( uint32_t nDeviceId, int32_t nMagnitude, uint32_t nDurationMs ) noexcept;
	bool stopDirectInputForceFeedback( uint32_t nDeviceId ) noexcept;
	bool isGameInputAvailable( void ) const noexcept;
	void setGameInputEnabled( bool bEnabled ) noexcept;
	uint32_t getGameInputDeviceCount( void ) const noexcept;
	uint32_t getGameInputDeviceId( uint32_t iDevice ) const noexcept;
	bool vibrateGameInput( uint32_t nDeviceId, uint16_t nLeft, uint16_t nRight ) noexcept;
	bool vibrateGameInputTriggers( uint32_t nDeviceId, uint16_t nLeft, uint16_t nRight ) noexcept;
	bool supportsGameInputRumble( uint32_t nDeviceId ) const noexcept;
	bool supportsGameInputTriggerRumble( uint32_t nDeviceId ) const noexcept;
	void setHIDEnabled( bool bEnabled ) noexcept;
	uint32_t getHIDDeviceCount( void ) const noexcept;
	uint32_t getHIDDeviceId( uint32_t iDevice ) const noexcept;
	bool sendHIDOutputReport( uint32_t nDeviceId, const uint8_t *pBytes, uint32_t nBytes ) noexcept;

private:
	static void onNativeHIDReport( void *pUserData, const SIRRawInputReportView& rReport, uint32_t nDeviceId ) noexcept;
	static void onNativeHIDRemoved( void *pUserData, HANDLE hDevice ) noexcept;
	SIRNativeEventPublisherWin32& m_Publisher;
	SIRNativeInputDriverWin32Messaging m_Messaging;
	SIRNativeInputDriverRawInput m_Raw;
	SIRNativeInputDriverXInput m_XInput;
	SIRNativeInputDriverDirectInput m_DirectInput;
	SIRNativeInputDriverGameInput m_GameInput;
	SIRNativeInputDriverHID m_HID;
	SIRRawHidReportSink m_pExternalHidSink = nullptr;
	void *m_pExternalHidContext = nullptr;
	HWND m_hWindow = nullptr;
	uint32_t m_nWindowId = 0;
	bool m_bRawPreferred = true;
	bool m_bRawActive = false;
};

#endif // __SIR_NATIVE_INPUT_DRIVER_WIN32_H__
