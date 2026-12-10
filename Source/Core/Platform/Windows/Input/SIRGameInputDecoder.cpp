/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til
This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/
#include <Core/Platform/Windows/Input/SIRGameInputDecoder.h>

static constexpr uint32_t s_szGameInputButtonMasks[] = { 0x00000004U,
	0x00000008U,
	0x00000010U,
	0x00000020U,
	0x00000002U,
	0x00000001U,
	0x00001000U,
	0x00002000U,
	0x00000400U,
	0x00000800U,
	0x00000040U,
	0x00000080U,
	0x00000100U,
	0x00000200U };

static constexpr SIRGamepadButton s_szGameInputButtonCodes[] = { SIRGamepadButton::South,
	SIRGamepadButton::East,
	SIRGamepadButton::West,
	SIRGamepadButton::North,
	SIRGamepadButton::Back,
	SIRGamepadButton::Start,
	SIRGamepadButton::LeftStick,
	SIRGamepadButton::RightStick,
	SIRGamepadButton::LeftShoulder,
	SIRGamepadButton::RightShoulder,
	SIRGamepadButton::DPadUp,
	SIRGamepadButton::DPadDown,
	SIRGamepadButton::DPadLeft,
	SIRGamepadButton::DPadRight };

int16_t SIRGameInputDecoder::normalizeAxis( float fValue, bool bTrigger ) noexcept
{
	// Comparisons also reject NaNs without needing a floating point library.
	if ( !( fValue >= -1.0F && fValue <= 1.0F ) ) {
		fValue = fValue > 1.0F ? 1.0F : ( fValue < -1.0F ? -1.0F : 0.0F );
	}
	if ( bTrigger && fValue < 0.0F ) {
		fValue = 0.0F;
	}
	const float fScaled = fValue * 32767.0F;
	return static_cast<int16_t>( fScaled + ( fScaled >= 0.0F ? 0.5F : -0.5F ) );
}

SIRGamepadButton SIRGameInputDecoder::buttonForIndex( uint32_t iButton ) noexcept
{
	return iButton < BUTTON_COUNT ? s_szGameInputButtonCodes[iButton] : SIRGamepadButton::Invalid;
}

uint32_t SIRGameInputDecoder::nativeButtonMask( uint32_t iButton ) noexcept
{
	return iButton < BUTTON_COUNT ? s_szGameInputButtonMasks[iButton] : 0;
}

bool SIRGameInputDecoder::buttonDown( uint32_t nButtons, uint32_t iButton ) noexcept
{
	return iButton < BUTTON_COUNT && ( nButtons & s_szGameInputButtonMasks[iButton] ) != 0;
}

SIRGameInputDecodedState SIRGameInputDecoder::decode( const SIRGameInputRawState& rRaw ) noexcept
{
	SIRGameInputDecodedState result{};
	result.nButtons = rRaw.nButtons;
	result.nAxes[0] = normalizeAxis( rRaw.fLeftX, false );
	result.nAxes[1] = normalizeAxis( rRaw.fLeftY, false );
	result.nAxes[2] = normalizeAxis( rRaw.fRightX, false );
	result.nAxes[3] = normalizeAxis( rRaw.fRightY, false );
	result.nAxes[4] = normalizeAxis( rRaw.fLeftTrigger, true );
	result.nAxes[5] = normalizeAxis( rRaw.fRightTrigger, true );
	result.bValid = true;
	return result;
}

SIRWin32GamepadState SIRGameInputDecoder::toCanonical( const SIRGameInputDecodedState& rDecoded ) noexcept
{
	SIRWin32GamepadState state{};
	for ( uint32_t iButton = 0; iButton < BUTTON_COUNT; ++iButton ) {
		if ( buttonDown( rDecoded.nButtons, iButton ) ) {
			state.nButtons |= 1U << static_cast<uint32_t>( buttonForIndex( iButton ) );
		}
	}
	for ( uint32_t iAxis = 0; iAxis < AXIS_COUNT; ++iAxis ) {
		state.nAxes[iAxis] = rDecoded.nAxes[iAxis];
	}
	return state;
}
