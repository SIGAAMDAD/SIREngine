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

#ifndef __SIR_NATIVE_INPUT_DRIVER_X_INPUT_H__
#define __SIR_NATIVE_INPUT_DRIVER_X_INPUT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Xinput.h>
#include <Core/Platform/Shared/Input/SIRNativeInputDriver.h>
#include <Core/Platform/Windows/Window/SIRNativeEventPublisherWin32.h>
#include <Core/Platform/Windows/Input/SIRWin32InputState.h>
#include <Core/Platform/Windows/Input/SIRXInputDecoder.h>

// Polling-only provider. Called exclusively by the Win32 composite on the
// event producer thread; it never owns HWNDs, a message pump, or a worker.
class SIRNativeInputDriverXInput final : public SIRNativeInputDriver
{
public:
	explicit SIRNativeInputDriverXInput( SIRNativeEventPublisherWin32& rPublisher ) noexcept;
	~SIRNativeInputDriverXInput() noexcept;

	SIRNativeInputBackend getBackend( void ) const noexcept override;
	void pumpEvents( void ) noexcept override;
	bool isKeyPressed( SIRKeycode eKey ) const noexcept override;
	bool isMouseButtonPressed( SIRMouseButton eButton ) const noexcept override;

	bool initialize( void ) noexcept;
	void shutdown( void ) noexcept;
	bool isAvailable( void ) const noexcept;
	void setEnabled( bool bEnabled ) noexcept;
	void onFocusGained( void ) noexcept;
	void onFocusLost( void ) noexcept;
	bool vibrate( uint32_t nDeviceId, uint16_t nLeft, uint16_t nRight ) noexcept;
	bool supportsRumble( uint32_t nDeviceId ) const noexcept;
	uint32_t connectedDeviceCount( void ) const noexcept;
	uint32_t getConnectedDeviceId( uint32_t iOrdinal ) const noexcept;
	uint32_t getSlotDeviceId( uint32_t iSlot ) const noexcept;

private:
	using GetStateFunction = DWORD( WINAPI * )( DWORD, XINPUT_STATE * );
	using SetStateFunction = DWORD( WINAPI * )( DWORD, XINPUT_VIBRATION * );

	struct SIRXInputSlot
	{
		SIRWin32GamepadState published{};
		uint32_t nDeviceId = 0;
		DWORD nPacket = 0;
		DWORD nLastProbeTick = 0;
		bool bConnected = false;
		bool bForceSample = true;
		bool bHasPacket = false;
		bool bProbed = false;
		bool bRemoving = false;
	};

	bool loadLibrary( void ) noexcept;
	void unloadLibrary( void ) noexcept;
	void pollSlot( DWORD iSlot, DWORD nTick ) noexcept;
	bool publishControls( SIRXInputSlot& rSlot, const SIRXInputDecodedState& rDesired ) noexcept;
	bool removeSlot( DWORD iSlot ) noexcept;
	SIRXInputSlot *findConnected( uint32_t nDeviceId ) noexcept;
	const SIRXInputSlot *findConnected( uint32_t nDeviceId ) const noexcept;
	uint32_t allocateDeviceId( DWORD iSlot ) noexcept;
	void stopRumble( DWORD iSlot ) noexcept;

	SIRNativeEventPublisherWin32& m_Publisher;
	HMODULE m_hLibrary = nullptr;
	GetStateFunction m_pGetState = nullptr;
	SetStateFunction m_pSetState = nullptr;
	SIRXInputSlot m_Slots[4] = {};
	uint32_t m_nNextGeneration = 1;
	bool m_bFocused = false;
	bool m_bEnabled = true;
};

#endif // __SIR_NATIVE_INPUT_DRIVER_X_INPUT_H__
