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

#ifndef __SIR_NATIVE_INPUT_DRIVER_HID_H__
#define __SIR_NATIVE_INPUT_DRIVER_HID_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <hidsdi.h>
#include <Core/Memory/Allocators/SIRLinearAllocator.h>
#include <Core/Memory/Allocators/SIRPoolAllocator.h>
#include <hidpi.h>
#include <Core/Platform/Shared/Input/SIRNativeInputDriver.h>
#include <Core/Platform/Windows/Window/SIRNativeEventPublisherWin32.h>
#include <Core/Platform/Windows/Input/SIRWin32InputState.h>
#include <Core/Platform/Windows/Input/SIRRawInputDecoder.h>
#include <Core/Platform/Windows/Input/SIRHIDDecoder.h>

// A Raw Input HID consumer, not another HWND registration/message pump.
// Reports are borrowed from Raw Input and translated on the producer thread.
class SIRNativeInputDriverHID final : public SIRNativeInputDriver
{
public:
	explicit SIRNativeInputDriverHID( SIRNativeEventPublisherWin32& rPublisher ) noexcept;
	~SIRNativeInputDriverHID() noexcept;
	SIRNativeInputBackend getBackend( void ) const noexcept override;
	void pumpEvents( void ) noexcept override;
	bool isKeyPressed( SIRKeycode eKey ) const noexcept override;
	bool isMouseButtonPressed( SIRMouseButton eButton ) const noexcept override;

	struct SIRStorageConfig
	{
		uint32_t nDevices;
		uint32_t nPreparsedBytes;
		uint32_t nButtonCaps;
		uint32_t nValueCaps;
		uint32_t nPathCharacters;
	};

	static uint32_t descriptorSlotBytes( const SIRStorageConfig& rConfig ) noexcept;
	bool configureStorage( SIRLinearAllocator& rArena, SIRPoolAllocator& rDescriptors, const SIRStorageConfig& rConfig ) noexcept;
	void initialize( void ) noexcept;
	void shutdown( void ) noexcept;
	void onFocusGained( void ) noexcept;
	void onFocusLost( void ) noexcept;
	void setEnabled( bool bEnabled ) noexcept;
	bool isEnabled( void ) const noexcept;
	void onReport( const SIRRawInputReportView& rReport, uint32_t nRawDeviceId ) noexcept;
	void onDeviceRemoved( HANDLE hDevice ) noexcept;
	uint32_t connectedDeviceCount( void ) const noexcept;
	uint32_t getConnectedDeviceId( uint32_t iDevice ) const noexcept;
	bool sendOutputReport( uint32_t nDeviceId, const uint8_t *pBytes, uint32_t nBytes ) noexcept;

private:
	static constexpr uint32_t MAX_BUTTONS = 128;
	static constexpr uint32_t MAX_AXES = 8;
	static constexpr uint32_t MAX_HATS = 4;
	using SIRHIDState = SIRWin32JoystickState;

	struct SIRHIDSlot
	{
		HANDLE hNative = nullptr;
		PHIDP_PREPARSED_DATA pPreparsed = nullptr;
		HIDP_BUTTON_CAPS *pButtonCaps = nullptr;
		HIDP_VALUE_CAPS *pValueCaps = nullptr;
		SIRHIDState desired{};
		SIRHIDState published{};
		uint32_t nDeviceId = 0;
		uint32_t nRawDeviceId = 0;
		uint32_t nPreparsedSize = 0;
		uint16_t nOutputReportBytes = 0;
		uint16_t nButtonCaps = 0;
		uint16_t nValueCaps = 0;
		uint8_t nCurrentHatIndex = 0;
		bool bAdded = false;
		bool bRemoving = false;
	};

	SIRHIDSlot *findSlot( HANDLE hDevice ) noexcept;
	SIRHIDSlot *findById( uint32_t nDeviceId ) noexcept;
	SIRHIDSlot *acquireSlot( HANDLE hDevice, uint32_t nRawDeviceId ) noexcept;
	bool initializeCaps( SIRHIDSlot& rSlot ) noexcept;
	void decodeButtons( SIRHIDSlot& rSlot, const uint8_t *pReport, uint32_t nBytes ) noexcept;
	void decodeValues( SIRHIDSlot& rSlot, const uint8_t *pReport, uint32_t nBytes ) noexcept;
	void processValue( SIRHIDSlot& rSlot, const HIDP_VALUE_CAPS& rCap, uint16_t nUsage, const uint8_t *pReport, uint32_t nBytes ) noexcept;
	bool publishChanges( SIRHIDSlot& rSlot ) noexcept;
	bool publishRemoval( SIRHIDSlot& rSlot ) noexcept;
	void releaseSlot( SIRHIDSlot& rSlot ) noexcept;
	uint32_t allocateDeviceId( uint32_t iDevice ) noexcept;

	SIRNativeEventPublisherWin32& m_Publisher;
	SIRSpan<SIRHIDSlot> m_Devices{};
	SIRPoolAllocator *m_pDescriptors{};
	SIRSpan<wchar_t> m_PathScratch{};
	SIRStorageConfig m_Storage{};
	uint32_t m_nButtonOffset{};
	uint32_t m_nValueOffset{};
	uint32_t m_nNextGeneration = 1;
	bool m_bInitialized = false;
	bool m_bFocused = false;
	bool m_bEnabled = false;
};

#endif // __SIR_NATIVE_INPUT_DRIVER_HID_H__
