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

#ifndef __SIR_HID_DECODER_H__
#define __SIR_HID_DECODER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/SIREventTypes.h>
#include <stdint.h>

class SIRHIDDecoder final
{
public:
	static int16_t normalizeAxis( uint32_t nRaw, int32_t nMinimum, int32_t nMaximum, uint8_t nBits ) noexcept;
	static SIRJoystickHat decodeHat( uint32_t nValue, int32_t nMinimum, int32_t nMaximum ) noexcept;
	static int32_t decodeSigned( uint32_t nValue, uint8_t nBits ) noexcept;
	static int32_t axisIndex( uint16_t nUsage ) noexcept;
};

#endif // __SIR_HID_DECODER_H__
