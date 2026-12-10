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

#ifndef __SIR_PLATFORM_STACK_WALK_H__
#define __SIR_PLATFORM_STACK_WALK_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Views/SIRSpan.h>

struct SIRResolvedStackFrame
{
	uintptr_t nProgramCounter{};
	uintptr_t nModuleBase{};
	uint64_t nModuleOffset{};
	uint32_t nLine{};
	char szModule[512]{};
	char szSymbol[256]{};
	char szFile[512]{};
};

class SIRPlatformStackWalk final
{
public:
	static uint32_t capture( SIRSpan<uintptr_t, uint32_t> frames, uint32_t nSkip ) noexcept;
	static bool resolve( uintptr_t nAddress, SIRResolvedStackFrame& frame ) noexcept;
};

#endif // __SIR_PLATFORM_STACK_WALK_H__
