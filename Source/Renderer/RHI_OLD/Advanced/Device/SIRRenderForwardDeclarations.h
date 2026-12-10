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

#ifndef __SIRRENDER_FORWARD_DECLARATIONS_H__
#define __SIRRENDER_FORWARD_DECLARATIONS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Pointers/SIRSharedPtr.h>
#include "../../Common/SIRRenderForwardDeclarations.h"

class SIRRenderGlobalBuffer;
class SIRRenderPipeline;
class SIRRenderRasterPipeline;
class SIRRenderCommandContext;
class SIRRenderSynchronization;
class SIRRenderSurface;
class SIRRenderPresentation;
class SIRRenderMemoryAllocator;
class SIRRenderBindingLayout;
class SIRRenderBindingSet;
class SIRRenderQueryPool;
class SIRRenderCommandList;
class SIRRenderTimelineSynchronization;
class SIRRenderBinarySynchronization;
class SIRRenderQueue;
class SIRRenderSwapchain;
class SIRRenderAccelerationStructure;
class SIRRenderShaderBindingTable;
class SIRAdvancedRenderDevice;

#endif // __SIRRENDER_FORWARD_DECLARATIONS_H__
