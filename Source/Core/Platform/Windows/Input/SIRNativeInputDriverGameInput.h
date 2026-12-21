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

#ifndef __SIR_NATIVEINPUTDRIVERGAMEINPUT_H__
#define __SIR_NATIVEINPUTDRIVERGAMEINPUT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#if defined( SIR_WITH_GAMEINPUT ) && SIR_WITH_GAMEINPUT && defined( __has_include )
	#if __has_include( <GameInput.h> )
		#include <GameInput.h>
		#define SIR_HAS_GAMEINPUT_V1_SDK 1
	#else
		#define SIR_HAS_GAMEINPUT_V1_SDK 0
	#endif
#else
	#define SIR_HAS_GAMEINPUT_V1_SDK 0
#endif

#include <atomic>
#include <Core/Memory/Allocators/SIRLinearAllocator.h>
#include <Core/Platform/Shared/Input/SIRNativeInputDriver.h>
#include <Core/Platform/Windows/Window/SIRNativeEventPublisherWin32.h>
#include <Core/Platform/Windows/Input/SIRWin32InputState.h>
#include <Core/Platform/Windows/Input/SIRGameInputDecoder.h>

// GameInput v1 callbacks only retain native device refs. All engine events
// are emitted by the composite's owning thread during pumpEvents().
class SIRNativeInputDriverGameInput final : public SIRNativeInputDriver
{
public:
	explicit SIRNativeInputDriverGameInput( SIRNativeEventPublisherWin32& rPublisher ) noexcept;
	~SIRNativeInputDriverGameInput() noexcept;

	SIRNativeInputBackend getBackend( void ) const noexcept override;
	void pumpEvents( void ) noexcept override;
	bool isKeyPressed( SIRKeycode eKey ) const noexcept override;
	bool isMouseButtonPressed( SIRMouseButton eButton ) const noexcept override;
	bool configureStorage( SIRLinearAllocator& rArena, uint32_t nDevices, uint32_t nPending ) noexcept;
	bool initialize( void ) noexcept;
	void shutdown( void ) noexcept;
	bool isAvailable( void ) const noexcept;
	void setEnabled( bool bEnabled ) noexcept;
	void onFocusGained( void ) noexcept;
	void onFocusLost( void ) noexcept;
	uint32_t connectedDeviceCount( void ) const noexcept;
	uint32_t getConnectedDeviceId( uint32_t iDevice ) const noexcept;
	bool supportsRumble( uint32_t nDeviceId ) const noexcept;
	bool supportsTriggerRumble( uint32_t nDeviceId ) const noexcept;
	bool vibrate( uint32_t nDeviceId, uint16_t nLeft, uint16_t nRight ) noexcept;
	bool vibrateTriggers( uint32_t nDeviceId, uint16_t nLeft, uint16_t nRight ) noexcept;

private:
#if SIR_HAS_GAMEINPUT_V1_SDK
	static constexpr uint32_t HISTORY_BUDGET = 64;

	struct SIRGameInputSlot
	{
		GameInput::v1::IGameInputDevice *pNative = nullptr;
		SIRWin32GamepadState published{};
		bool bHasReading = false;
		uint32_t nDeviceId = 0;
		uint16_t nLeftMotor = 0;
		uint16_t nRightMotor = 0;
		uint16_t nLeftTrigger = 0;
		uint16_t nRightTrigger = 0;
		uint32_t nMotorMask = 0;
		bool bAdded = false;
		bool bRemoving = false;
	};

	static void CALLBACK onDeviceChanged(
		GameInput::v1::GameInputCallbackToken nToken,
		void *pContext,
		GameInput::v1::IGameInputDevice *pDevice,
		uint64_t nTimestamp,
		GameInput::v1::GameInputDeviceStatus eCurrent,
		GameInput::v1::GameInputDeviceStatus ePrevious
	) noexcept;
	void enqueueDevice( GameInput::v1::IGameInputDevice *pDevice ) noexcept;
	void consumeNotifications( void ) noexcept;
	void refreshEnumeration( void ) noexcept;
	void dropDisconnectedDevices( void ) noexcept;
	bool acquireDevice( GameInput::v1::IGameInputDevice *pNative ) noexcept;
	SIRGameInputSlot *findDevice( const GameInput::v1::IGameInputDevice *pNative ) noexcept;
	SIRGameInputSlot *findDeviceById( uint32_t nDeviceId ) noexcept;
	const SIRGameInputSlot *findDeviceById( uint32_t nDeviceId ) const noexcept;
	bool processReading( GameInput::v1::IGameInputReading *pReading ) noexcept;
	bool publishState( SIRGameInputSlot& rSlot, const SIRGameInputDecodedState& rDesired ) noexcept;
	bool publishRemoval( SIRGameInputSlot& rSlot ) noexcept;
	void releaseSlot( SIRGameInputSlot& rSlot ) noexcept;
	void resetHistory( void ) noexcept;
	void stopMotors( SIRGameInputSlot& rSlot ) noexcept;
	bool updateRumble( SIRGameInputSlot& rSlot ) noexcept;
	uint32_t allocateDeviceId( uint32_t iSlot ) noexcept;

	SIRNativeEventPublisherWin32& m_Publisher;
	HMODULE m_hLibrary = nullptr;
	GameInput::v1::IGameInput *m_pInput = nullptr;
	GameInput::v1::IGameInputReading *m_pCursor = nullptr;
	GameInput::v1::GameInputCallbackToken m_nCallbackToken = 0;
	SIRSpan<SIRGameInputSlot> m_Devices{};
	SIRSpan<std::atomic<GameInput::v1::IGameInputDevice *>> m_Pending{};
	std::atomic<bool> m_bOverflow{ false };
	uint32_t m_nNextGeneration = 1;
	bool m_bFocused = false;
	bool m_bEnabled = true;
#endif
};

#endif // __SIR_NATIVEINPUTDRIVERGAMEINPUT_H__
