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

#ifndef __SIR_GAME_INPUT_DECODER_H__
#define __SIR_GAME_INPUT_DECODER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/SIREventTypes.h>
#include <Core/Platform/Windows/Input/SIRWin32InputState.h>
#include <stdint.h>

struct SIRGameInputRawState
{
	uint32_t nButtons = 0;
	float fLeftX = 0.0F;
	float fLeftY = 0.0F;
	float fRightX = 0.0F;
	float fRightY = 0.0F;
	float fLeftTrigger = 0.0F;
	float fRightTrigger = 0.0F;
};

struct SIRGameInputDecodedState
{
	uint32_t nButtons = 0;
	int16_t nAxes[6] = {};
	bool bValid = false;
};

class SIRGameInputDecoder final
{
public:
	static SIRWin32GamepadState toCanonical( const SIRGameInputDecodedState& rDecoded ) noexcept;
	static constexpr uint32_t BUTTON_COUNT = 14;
	static constexpr uint32_t AXIS_COUNT = 6;

	static SIRGameInputDecodedState decode( const SIRGameInputRawState& rRaw ) noexcept;
	static SIRGamepadButton buttonForIndex( uint32_t iButton ) noexcept;
	static uint32_t nativeButtonMask( uint32_t iButton ) noexcept;
	static bool buttonDown( uint32_t nButtons, uint32_t iButton ) noexcept;
	static int16_t normalizeAxis( float fValue, bool bTrigger ) noexcept;
};

#endif // __SIR_GAME_INPUT_DECODER_H__
