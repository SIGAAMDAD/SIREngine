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

#ifndef __SIR_RAW_INPUT_DECODER_H__
#define __SIR_RAW_INPUT_DECODER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// This view is borrowed: the native report storage remains owned by the caller.
struct SIRRawInputReportView
{
	HANDLE hDevice = nullptr;
	DWORD nType = 0;
	RAWKEYBOARD key{};
	RAWMOUSE mouse{};
	const uint8_t *pHidBytes = nullptr;
	uint32_t nHidCount = 0;
	uint32_t nHidReportSize = 0;
};

class SIRRawInputDecoder final
{
public:
	static bool decodeRecord( const void *pBytes, uint32_t nBytes, SIRRawInputReportView *pReport ) noexcept;
	static bool validateBatch( const void *pBytes, uint32_t nBytes, uint32_t nCount ) noexcept;
};

#endif // __SIR_RAW_INPUT_DECODER_H__
