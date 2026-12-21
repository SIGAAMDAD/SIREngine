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

#ifndef __SIR_GL_SHARED_BUFFER_H__
#define __SIR_GL_SHARED_BUFFER_H__

#include "Renderer/RHI/SIRRenderTypes.h"
#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRGLMappedBuffer.h"
#include <Renderer/RHI/SIRRenderSharedBuffer.h>

class SIRGLSharedBuffer final : public SIRRenderSharedBuffer, public SIRGLMappedBuffer
{
public:
	explicit SIRGLSharedBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept;
	SIRGLSharedBuffer( const SIRGLSharedBuffer& ) noexcept = delete;
	SIRGLSharedBuffer( SIRGLSharedBuffer&& ) noexcept;
	~SIRGLSharedBuffer() noexcept override = default;

	SIRGLSharedBuffer& operator=( const SIRGLSharedBuffer& ) noexcept = delete;
	SIRGLSharedBuffer& operator=( SIRGLSharedBuffer&& ) noexcept = delete;
};

#endif // __SIR_GL_SHARED_BUFFER_H__
