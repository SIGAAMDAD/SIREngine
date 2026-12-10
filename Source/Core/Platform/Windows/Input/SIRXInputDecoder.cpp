/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/
#include <Core/Platform/Windows/Input/SIRXInputDecoder.h>

struct SIRXInputButtonMapping
{
	WORD nNativeMask;
	SIRGamepadButton eButton;
};

static constexpr SIRXInputButtonMapping s_ButtonMap[] = { { XINPUT_GAMEPAD_A, SIRGamepadButton::South },
	{ XINPUT_GAMEPAD_B, SIRGamepadButton::East },
	{ XINPUT_GAMEPAD_X, SIRGamepadButton::West },
	{ XINPUT_GAMEPAD_Y, SIRGamepadButton::North },
	{ XINPUT_GAMEPAD_LEFT_SHOULDER, SIRGamepadButton::LeftShoulder },
	{ XINPUT_GAMEPAD_RIGHT_SHOULDER, SIRGamepadButton::RightShoulder },
	{ XINPUT_GAMEPAD_BACK, SIRGamepadButton::Back },
	{ XINPUT_GAMEPAD_START, SIRGamepadButton::Start },
	{ XINPUT_GAMEPAD_LEFT_THUMB, SIRGamepadButton::LeftStick },
	{ XINPUT_GAMEPAD_RIGHT_THUMB, SIRGamepadButton::RightStick },
	{ XINPUT_GAMEPAD_DPAD_UP, SIRGamepadButton::DPadUp },
	{ XINPUT_GAMEPAD_DPAD_DOWN, SIRGamepadButton::DPadDown },
	{ XINPUT_GAMEPAD_DPAD_LEFT, SIRGamepadButton::DPadLeft },
	{ XINPUT_GAMEPAD_DPAD_RIGHT, SIRGamepadButton::DPadRight } };

static_assert(
	sizeof( s_ButtonMap ) / sizeof( s_ButtonMap[0] ) == SIRXInputDecoder::BUTTON_COUNT,
	"XInput digital mapping must match the published button count"
);

SIRXInputDecodedState SIRXInputDecoder::decode( const XINPUT_GAMEPAD& rGamepad ) noexcept
{
	SIRXInputDecodedState result{};
	result.nButtons = rGamepad.wButtons;

	// Preserve the old XInput implementation's symmetric signed-axis range.
	result.nAxes[0] = rGamepad.sThumbLX == INT16_MIN ? -32767 : rGamepad.sThumbLX;
	result.nAxes[1] = rGamepad.sThumbLY == INT16_MIN ? -32767 : rGamepad.sThumbLY;
	result.nAxes[2] = rGamepad.sThumbRX == INT16_MIN ? -32767 : rGamepad.sThumbRX;
	result.nAxes[3] = rGamepad.sThumbRY == INT16_MIN ? -32767 : rGamepad.sThumbRY;
	result.nAxes[4] = static_cast<int16_t>( static_cast<uint32_t>( rGamepad.bLeftTrigger ) * 32767U / 255U );
	result.nAxes[5] = static_cast<int16_t>( static_cast<uint32_t>( rGamepad.bRightTrigger ) * 32767U / 255U );
	return result;
}

SIRGamepadButton SIRXInputDecoder::mappedButton( uint32_t iButton ) noexcept
{
	if ( iButton >= BUTTON_COUNT ) {
		return SIRGamepadButton::Invalid;
	}

	return s_ButtonMap[iButton].eButton;
}

uint16_t SIRXInputDecoder::nativeButtonMask( uint32_t iButton ) noexcept
{
	return iButton < BUTTON_COUNT ? s_ButtonMap[iButton].nNativeMask : 0;
}

bool SIRXInputDecoder::isButtonDown( const SIRXInputDecodedState& rState, uint32_t iButton ) noexcept
{
	if ( iButton >= BUTTON_COUNT ) {
		return false;
	}

	return ( rState.nButtons & s_ButtonMap[iButton].nNativeMask ) != 0;
}

SIRWin32GamepadState SIRXInputDecoder::toCanonical( const SIRXInputDecodedState& rDecoded ) noexcept
{
	SIRWin32GamepadState state{};
	for ( uint32_t iButton = 0; iButton < BUTTON_COUNT; ++iButton ) {
		if ( isButtonDown( rDecoded, iButton ) ) {
			state.nButtons |= 1U << static_cast<uint32_t>( mappedButton( iButton ) );
		}
	}
	for ( uint32_t iAxis = 0; iAxis < AXIS_COUNT; ++iAxis ) {
		state.nAxes[iAxis] = rDecoded.nAxes[iAxis];
	}
	return state;
}
