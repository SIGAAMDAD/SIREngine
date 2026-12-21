/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_EDITOR_IMGUI_ALLOCATOR_H__
#define __SIR_EDITOR_IMGUI_ALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Storage/SIRStorageTypes.h>

void *ImGui_MemAlloc( size_t nSizeBytes, void *pUserData );
void ImGui_MemFree( void *pAllocation, void *pUserData );

#endif // __SIR_EDITOR_IMGUI_ALLOCATOR_H__
