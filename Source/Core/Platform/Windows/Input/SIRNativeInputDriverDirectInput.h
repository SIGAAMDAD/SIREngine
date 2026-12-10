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

#ifndef __SIR_NATIVE_INPUT_DRIVER_DIRECT_INPUT_H__
#define __SIR_NATIVE_INPUT_DRIVER_DIRECT_INPUT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif

#include <dinput.h>
#include <Core/Memory/Allocators/SIRLinearAllocator.h>
#include <Core/Platform/Shared/Input/SIRNativeInputDriver.h>
#include <Core/Platform/Windows/Window/SIRNativeEventPublisherWin32.h>
#include <Core/Platform/Windows/Input/SIRWin32InputState.h>
#include <Core/Platform/Windows/Input/SIRDirectInputDecoder.h>

// Single-threaded producer. The Win32 composite owns the HWND and the pump;
// this provider only enumerates, polls and publishes legacy joystick devices.
class SIRNativeInputDriverDirectInput final : public SIRNativeInputDriver
{
public:
	explicit SIRNativeInputDriverDirectInput( SIRNativeEventPublisherWin32& rPublisher ) noexcept;
	~SIRNativeInputDriverDirectInput() noexcept;

	SIRNativeInputBackend getBackend( void ) const noexcept override;
	void pumpEvents( void ) noexcept override;
	bool isKeyPressed( SIRKeycode eKey ) const noexcept override;
	bool isMouseButtonPressed( SIRMouseButton eButton ) const noexcept override;

	bool configureStorage( SIRLinearAllocator& rArena, uint32_t nDevices ) noexcept;
	bool initialize( HWND hWindow ) noexcept;
	void shutdown( void ) noexcept;
	bool isAvailable( void ) const noexcept;
	void onFocusGained( void ) noexcept;
	void onFocusLost( void ) noexcept;
	void setEnabled( bool bEnabled ) noexcept;
	bool rescanDevices( void ) noexcept;
	void setExcludeXInputDevices( bool bExclude ) noexcept;
	uint32_t connectedDeviceCount( void ) const noexcept;
	uint32_t getConnectedDeviceId( uint32_t iDevice ) const noexcept;
	bool supportsForceFeedback( uint32_t nDeviceId ) const noexcept;
	bool setConstantForce( uint32_t nDeviceId, int32_t nMagnitude, uint32_t nDurationMs ) noexcept;
	bool stopForceFeedback( uint32_t nDeviceId ) noexcept;

private:
	static constexpr uint32_t BUFFERED_BATCH = 32;
	static constexpr uint32_t MAX_BATCHES_PER_PUMP = 4;
	static constexpr DWORD RESCAN_INTERVAL_MS = 2000;

	struct SIRDirectInputSlot
	{
		GUID guidInstance{};
		LPDIRECTINPUTDEVICE8W pDevice = nullptr;
		LPDIRECTINPUTEFFECT pEffect = nullptr;
		SIRWin32JoystickState published{};
		DIDEVICEOBJECTDATA pending[BUFFERED_BATCH] = {};
		uint32_t nPending = 0;
		uint32_t iPending = 0;
		SIRDirectInputAxisRange ranges[8] = {};
		uint32_t nDeviceId = 0;
		DWORD nActuatorOffset = 0;
		uint8_t nAxisMask = 0;
		uint8_t nButtonCount = 0;
		uint8_t nHatCount = 0;
		bool bForceFeedback = false;
		bool bHasActuator = false;
		bool bBuffered = false;
		bool bSeen = false;
		bool bPublished = false;
		bool bRemoving = false;
	};

	static BOOL CALLBACK enumerateDeviceCallback( const DIDEVICEINSTANCEW *pInstance, VOID *pContext ) noexcept;
	static BOOL CALLBACK enumerateObjectCallback( const DIDEVICEOBJECTINSTANCEW *pObject, VOID *pContext ) noexcept;
	bool registerDevice( const DIDEVICEINSTANCEW& rInstance ) noexcept;
	void describeObjects( SIRDirectInputSlot& rSlot ) noexcept;
	bool shouldExclude( LPDIRECTINPUTDEVICE8W pDevice ) const noexcept;
	void pollDevice( SIRDirectInputSlot& rSlot ) noexcept;
	bool removeDevice( SIRDirectInputSlot& rSlot ) noexcept;
	bool publishControls( SIRDirectInputSlot& rSlot, const SIRWin32JoystickState& rDesired ) noexcept;
	bool pollBufferedData( SIRDirectInputSlot& rSlot ) noexcept;
	bool publishBufferedItem( SIRDirectInputSlot& rSlot, const DIDEVICEOBJECTDATA& rItem ) noexcept;
	SIRDirectInputSlot *findDevice( uint32_t nDeviceId ) noexcept;
	const SIRDirectInputSlot *findDevice( uint32_t nDeviceId ) const noexcept;
	void stopEffect( SIRDirectInputSlot& rSlot ) noexcept;
	void releaseDevice( SIRDirectInputSlot& rSlot ) noexcept;
	uint32_t allocateDeviceId( uint32_t iSlot ) noexcept;

	SIRNativeEventPublisherWin32& m_Publisher;
	LPDIRECTINPUT8W m_pDirectInput = nullptr;
	SIRSpan<SIRDirectInputSlot> m_Devices{};
	HWND m_hWindow = nullptr;
	DWORD m_nLastScanTick = 0;
	uint32_t m_nGeneration = 1;
	bool m_bFocused = false;
	bool m_bEnabled = true;
	bool m_bExcludeXInputDevices = true;
	bool m_bHasScanned = false;
};

#endif // __SIR_NATIVE_INPUT_DRIVER_DIRECT_INPUT_H__
