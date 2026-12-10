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

#ifndef __SIR_WINDOWS_GAME_INPUT_CODEC_H__
#define __SIR_WINDOWS_GAME_INPUT_CODEC_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Input/SIRInputTypes.h>

struct SIRGameInputRawGamepad
{
	uint32_t nButtons;
	float fLX;
	float fLY;
	float fRX;
	float fRY;
	float fLT;
	float fRT;
};

struct SIRGameInputDecodedGamepad
{
	uint32_t nButtons;
	int32_t nAxes[SIRInputAxisCode::SIR_INPUT_AXIS_COUNT];
	bool bValid;
};

class SIRWindowsGameInputCodec final
{
public:
	static constexpr uint32_t MAX_CHANGES = 20;

	static int32_t normalizeAxis( float fValue, bool bTrigger ) noexcept;
	static uint64_t timestampNanoseconds( uint64_t nMicroseconds ) noexcept;
	static bool decode(
		const SIRGameInputRawGamepad& raw,
		const SIRGameInputDecodedGamepad& previous,
		SIRGameInputDecodedGamepad *pNext,
		SIRInputControlChange *pChanges,
		uint32_t nCapacity,
		uint32_t *pCount
	) noexcept;
};

#endif // __SIR_WINDOWS_GAME_INPUT_CODEC_H__
