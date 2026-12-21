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

#ifndef __SIR_SEGMENTEDTEXT_H__
#define __SIR_SEGMENTEDTEXT_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Core/Strings/SIRString.h>

// Internal immutable segmented storage policy. Logical values have pool
// identities; physical chunks are private reference-counted byte allocations.
class SIRSegmentedText final
{
public:
	static uint32_t count( const SIRStringExternalStorage *pStorage, uint32_t nLength ) noexcept;
	static bool tryChunk( const SIRString& rString, uint32_t iChunk, SIRStringView& rView ) noexcept;
	static bool tryReplace( SIRString& rString, uint32_t iOffset, uint32_t nRemove, SIRStringView input ) noexcept;
};

#endif // __SIR_SEGMENTEDTEXT_H__
