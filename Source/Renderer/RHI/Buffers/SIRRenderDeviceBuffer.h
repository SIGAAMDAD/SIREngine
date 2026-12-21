/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_RENDER_DEVICE_BUFFER_H__
#define __SIR_RENDER_DEVICE_BUFFER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRRenderBuffer.h"

/**
 * @brief A GPU-only shader working set buffer. This is strictly for GPU storage and cannot be read, written to, or mutated at all from the
 * client (CPU) side. This is explicitly a GPU-only allocation.
 */
class SIRRenderDeviceBuffer : public virtual SIRRenderBuffer
{
public:
	SIRRenderDeviceBuffer( const SIRRenderDeviceBuffer& ) noexcept = delete;
	SIRRenderDeviceBuffer( SIRRenderDeviceBuffer&& ) noexcept = delete;
	~SIRRenderDeviceBuffer() noexcept override = default;

	SIRRenderDeviceBuffer& operator=( const SIRRenderDeviceBuffer& ) noexcept = delete;
	SIRRenderDeviceBuffer& operator=( SIRRenderDeviceBuffer&& ) noexcept = delete;

protected:
	SIRRenderDeviceBuffer( void ) noexcept = default;
};

#endif // __SIR_RENDER_DEVICE_BUFFER_H__
