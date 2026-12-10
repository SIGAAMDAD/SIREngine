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

#ifndef __SIR_X_INPUT_DECODER_H__
#define __SIR_X_INPUT_DECODER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Xinput.h>
#include <Core/Platform/Shared/SIREventTypes.h>
#include <Core/Platform/Windows/Input/SIRWin32InputState.h>

// XInput's fourteen exposed digital buttons and six canonical axes.
// Guide is unavailable through the documented XInputGetState interface.
struct SIRXInputDecodedState
{
	uint16_t nButtons = 0;
	int16_t nAxes[6] = {};
};

class SIRXInputDecoder final
{
public:
	static SIRWin32GamepadState toCanonical( const SIRXInputDecodedState& rDecoded ) noexcept;
	static constexpr uint32_t BUTTON_COUNT = 14;
	static constexpr uint32_t AXIS_COUNT = 6;

	static SIRXInputDecodedState decode( const XINPUT_GAMEPAD& rGamepad ) noexcept;
	static SIRGamepadButton mappedButton( uint32_t iButton ) noexcept;
	static uint16_t nativeButtonMask( uint32_t iButton ) noexcept;
	static bool isButtonDown( const SIRXInputDecodedState& rState, uint32_t iButton ) noexcept;
};

#endif // __SIR_X_INPUT_DECODER_H__
