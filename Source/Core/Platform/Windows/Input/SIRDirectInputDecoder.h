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

#ifndef __SIR_DIRECT_INPUT_DECODER_H__
#define __SIR_DIRECT_INPUT_DECODER_H__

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
#include <Core/Platform/Shared/SIREventTypes.h>
#include <Core/Platform/Windows/Input/SIRWin32InputState.h>

struct SIRDirectInputAxisRange
{
	int32_t nMinimum = 0;
	int32_t nMaximum = 65535;
};

struct SIRDirectInputDecodedState
{
	int16_t nAxes[8] = {};
	SIRJoystickHat eHats[4] = { SIRJoystickHat::Centered, SIRJoystickHat::Centered, SIRJoystickHat::Centered, SIRJoystickHat::Centered };
	uint8_t nButtons[128] = {};
};

class SIRDirectInputDecoder final
{
public:
	static SIRWin32JoystickState toCanonical( const SIRDirectInputDecodedState& rDecoded ) noexcept;
	static constexpr uint32_t AXIS_COUNT = 8;
	static constexpr uint32_t BUTTON_COUNT = 128;
	static constexpr uint32_t HAT_COUNT = 4;

	static SIRDirectInputDecodedState decode( const DIJOYSTATE2& rState, const SIRDirectInputAxisRange *pRanges ) noexcept;
	static int16_t normalizeAxis( int32_t nValue, const SIRDirectInputAxisRange& rRange ) noexcept;
	static SIRJoystickHat decodeHat( DWORD nHundredths ) noexcept;
	static int32_t getNativeAxis( const DIJOYSTATE2& rState, uint32_t iAxis ) noexcept;
	static int32_t axisFromOffset( DWORD nOffset ) noexcept;
};

#endif // __SIR_DIRECT_INPUT_DECODER_H__
