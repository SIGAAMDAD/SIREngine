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

#ifndef __SIR_INPUT_TYPES_H__
#define __SIR_INPUT_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Input/SIRInputCodes.h>
#include <Core/Containers/Views/SIRSpan.h>
#include <Core/Memory/Allocators/SIRFrameAllocator.h>

// Engine input storage and device identity contracts.
// Native input drivers publish SIREventData; Core/Input consumes it to build
// these device records and frame snapshots. Virtual actions and keybindings
// are resolved by Core/Input and are not part of this physical-input wire ABI.
constexpr uint32_t SIR_INPUT_NO_USER = UINT32_MAX;

enum class SIRInputDeviceClass : uint8_t
{
	InputKeyboard = 0,
	InputPointer = 1,
	InputController = 2
};

enum class SIRInputSignal : uint8_t
{
	InputConnected = 0,
	InputDisconnected = 1,
	InputButton = 2,
	InputAxis = 3,
	InputMotion = 4,
	InputWheel = 5,
	InputResync = 6
};

enum class SIRInputBackendId : uint8_t
{
	InputWinRaw = 1,
	InputWinXinput = 2,
	InputWinGameinput = 3,
	InputWinHid = 4,
	InputLinuxX11 = 5,
	InputLinuxWayland = 6,
	InputLinuxEvdev = 7,
	InputLinuxHidraw = 8,
	InputSdl3 = 9,
	InputTest = 250
};

struct SIRInputDeviceId
{
	uint32_t nSlot;
	uint32_t nGeneration;
};

struct SIRInputHardwareKey
{
	uint64_t nPhysicalId; // 0: identity unknown; owner+native ID still unique.
	uint64_t nNativeId;
	SIRInputBackendId eBackend;
	SIRInputDeviceClass eClass;
};
enum class SIRInputClockSource : uint8_t
{
	InputClockEngineMonotonic = 0,
	InputClockEvdevMonotonic = 1,
	InputClockGameinput = 2
};

constexpr uint8_t SIR_INPUT_TIMESTAMP_NATIVE = 1;

struct SIRInputTimestamp
{
	uint64_t nSourceNs;
	uint64_t nReceivedNs;
	SIRInputClockSource eClock;
	uint8_t bNative;
};

struct SIRInputEvent
{
	uint64_t nTimestampNs;
	uint64_t nSequence;
	SIRInputDeviceId hDevice;
	uint64_t nReceivedNs;
	int32_t nValue;
	int32_t nValueY;
	// Physical control ordinal in the domain selected by eClass/eSignal:
	// keyboard = SIRScancode, pointer button = SIRMouseButton,
	// controller button = SIRGamepadButton, axis = SIRGamepadAxis.
	// SIRKeycode is 32-bit and MUST NOT be truncated into this field.
	uint16_t nControl;
	SIRInputSignal eSignal;
	SIRInputDeviceClass eClass;
	SIRInputClockSource eClock;
	uint8_t nTimestampFlags;
};

static_assert( sizeof( SIRInputEvent ) == 48, "Input event must remain 48 bytes" );

struct SIRInputControlChange
{
	SIRInputSignal eSignal;
	uint16_t nControl;
	int32_t nValue;
};

struct SIRInputDeviceState
{
	SIRSpan<uint32_t> nHeld{};
	SIRSpan<uint32_t> nPressed{};
	SIRSpan<uint32_t> nReleased{};
	SIRSpan<int32_t> nAxes{};
	int32_t nMotionX;
	int32_t nMotionY;
};

struct SIRInputFrameStorageConfig
{
	uint32_t nEvents;
	uint32_t nDevices;
	uint32_t nButtons;
	uint32_t nAxes;
};

struct SIRInputFrame
{
	// An admitted frame slot remains owned by its epoch until all readers finish.
	bool bindStorage( SIRFrameAllocator& rFrames, const SIRInputFrameStorageConfig& rConfig ) noexcept
	{
		SIRLinearAllocator *pArena = rFrames.getActiveLinear();
		if ( pArena == nullptr || !rConfig.nEvents || !rConfig.nDevices ) {
			return false;
		}
		if ( rConfig.nButtons < static_cast<uint32_t>( SIRScancode::Count ) || rConfig.nButtons > uint32_t( UINT16_MAX ) + 1 ) {
			return false;
		}
		if ( rConfig.nAxes < static_cast<uint32_t>( SIRGamepadAxis::Count ) || rConfig.nAxes > uint32_t( UINT16_MAX ) + 1 ) {
			return false;
		}
		const uint32_t nWords = ( rConfig.nButtons + 31 ) / 32;
		if ( rConfig.nDevices > UINT32_MAX / ( nWords * 3 ) || rConfig.nDevices > UINT32_MAX / rConfig.nAxes ) {
			return false;
		}
		const uint64_t nMark = pArena->getMark();
		SIRInputFrame frame{};
		frame.events = pArena->allocCommittedArray<SIRInputEvent>( rConfig.nEvents );
		frame.devices = pArena->allocCommittedArray<SIRInputDeviceId>( rConfig.nDevices );
		frame.state = pArena->allocCommittedArray<SIRInputDeviceState>( rConfig.nDevices );
		frame.nConnected = pArena->allocCommittedArray<uint8_t>( rConfig.nDevices );
		frame.nUsers = pArena->allocCommittedArray<uint32_t>( rConfig.nDevices );
		SIRSpan<uint32_t> buttons = pArena->allocCommittedArray<uint32_t>( rConfig.nDevices * nWords * 3 );
		SIRSpan<int32_t> axes = pArena->allocCommittedArray<int32_t>( rConfig.nDevices * rConfig.nAxes );
		if ( frame.events.empty() || frame.devices.empty() || frame.state.empty() || frame.nConnected.empty() || frame.nUsers.empty() || buttons.empty() ||
			 axes.empty() ) {
			static_cast<void>( pArena->rewind( nMark ) );
			return false;
		}
		for ( uint32_t i = 0; i < rConfig.nDevices; ++i ) {
			uint32_t *pButtons = buttons.data() + size_t( i ) * nWords * 3;
			frame.state[i].nHeld = SIRSpan<uint32_t>( pButtons, nWords );
			frame.state[i].nPressed = SIRSpan<uint32_t>( pButtons + nWords, nWords );
			frame.state[i].nReleased = SIRSpan<uint32_t>( pButtons + nWords * 2, nWords );
			frame.state[i].nAxes = SIRSpan<int32_t>( axes.data() + size_t( i ) * rConfig.nAxes, rConfig.nAxes );
			frame.nUsers[i] = SIR_INPUT_NO_USER;
		}
		*this = frame;
		return true;
	}

	uint64_t nTick;
	uint32_t nCount;
	uint32_t nResyncCount;
	uint64_t nCutoffNs;
	uint64_t nOldestReceiptAgeNs;
	uint64_t nNewestReceiptAgeNs;
	SIRSpan<SIRInputEvent> events{};
	SIRSpan<SIRInputDeviceId> devices{};
	SIRSpan<SIRInputDeviceState> state{};
	SIRSpan<uint8_t> nConnected{};
	SIRSpan<uint32_t> nUsers{};
};

static_assert( sizeof( SIRInputDeviceId ) == 8, "Input device handle ABI changed" );
static_assert( sizeof( SIRInputHardwareKey ) == 24, "Hardware key ABI changed" );
static_assert( sizeof( SIRInputTimestamp ) == 24, "Input timestamp ABI changed" );

#endif // __SIR_INPUT_TYPES_H__
