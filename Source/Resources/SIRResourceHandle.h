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

#ifndef __SIR_RESOURCE_HANDLE_H__
#define __SIR_RESOURCE_HANDLE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdint>
#include <limits>

// Lightweight generational resource identifier. A handle identifies a logical
// resource independent of its physical backing storage or current version slot.
struct SIRResourceHandle
{
	uint32_t nSlot = UINT32_MAX;
	uint32_t nGeneration = 0;
	uint32_t nType = 0;
	explicit operator bool( void ) const noexcept
	{
		return nSlot != UINT32_MAX && nGeneration != 0;
	}
};
inline bool operator==( SIRResourceHandle a, SIRResourceHandle b ) noexcept
{
	return a.nSlot == b.nSlot && a.nGeneration == b.nGeneration && a.nType == b.nType;
}
inline bool operator!=( SIRResourceHandle a, SIRResourceHandle b ) noexcept
{
	return !( a == b );
}

#endif // __SIR_RESOURCE_HANDLE_H__
