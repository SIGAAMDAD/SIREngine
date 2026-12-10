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

#ifndef __SIR_WIN32_INPUT_STATE_H__
#define __SIR_WIN32_INPUT_STATE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/SIREventTypes.h>

class SIRNativeEventPublisherWin32;

// API-independent, trivially-copyable control values. Native handles and
// report storage belong to the acquiring driver, never to these snapshots.
struct SIRWin32GamepadState
{
	uint32_t nButtons = 0; // Bit index is the canonical SIRGamepadButton value.
	int16_t nAxes[6] = {};
};

struct SIRWin32JoystickState
{
	uint8_t szButtons[128] = {};
	int16_t szAxes[8] = {};
	SIRJoystickHat eHats[4] = {};
};

struct SIRWin32JoystickLimits
{
	uint8_t nButtons = 0;
	uint8_t nAxisMask = 0;
	uint8_t nHats = 0;
};

struct SIRWin32GamepadOrder
{
	const SIRGamepadButton *pButtons = nullptr;
	uint32_t nCount = 0;
};

struct SIRWin32ReconcileContext
{
	SIRNativeEventPublisherWin32 *pPublisher = nullptr;
	uint32_t nDeviceId = 0;
	uint64_t nTimestampNs = 0;
};

class SIRWin32InputStateReconciler final
{
public:
	static bool reconcileGamepad(
		const SIRWin32GamepadState& rDesired,
		SIRWin32GamepadState& rPublished,
		const SIRWin32GamepadOrder& rOrder,
		const SIRWin32ReconcileContext& rContext
	) noexcept;
	static bool reconcileJoystick(
		const SIRWin32JoystickState& rDesired,
		SIRWin32JoystickState& rPublished,
		const SIRWin32JoystickLimits& rLimits,
		const SIRWin32ReconcileContext& rContext
	) noexcept;
};

#endif // __SIR_WIN32_INPUT_STATE_H__
