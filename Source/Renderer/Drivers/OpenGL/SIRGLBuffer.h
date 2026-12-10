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

#ifndef __SIR_GL_STORAGE_BUFFER_H__
#define __SIR_GL_STORAGE_BUFFER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRGLShared.h"
#include "SIRGLDevice.h"
#include <Renderer/RHI/SIRRenderBuffer.h>

class SIRGLBuffer final : public SIRRenderBuffer
{
public:
	explicit SIRGLBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept;
	~SIRGLBuffer() noexcept override;

	SIRRenderResult map( uint64_t nSizeBytes, uint64_t nOffsetBytes, void **ppMapping ) noexcept override;
	SIRRenderResult unmap( void ) noexcept override;
	SIRRenderResult invalidateMappedRange( uint64_t nSizeBytes, uint64_t nOffsetBytes ) noexcept override;
	SIRRenderResult clear( uint64_t nOffsetBytes ) noexcept override;
	SIRRenderResult bind( void ) noexcept override;
	SIRRenderResult unbind( void ) noexcept override;
	SIRRenderResult copy(
		SIRResourceWritePtr<SIRRenderBuffer> pDst,
		uint64_t nSizeBytes,
		uint64_t nSrcOffsetBytes,
		uint64_t nDstOffsetBytes
	) noexcept override;
	SIRRenderResult slice( uint64_t nOffsetBytes, uint64_t nSizeBytes, SIRResourcePtr<SIRRenderBufferRange>& pOut ) noexcept override;

private:
	GLuint m_hBufferID;
	GLenum m_eTarget;
	GLbitfield m_eMapFlags;
};

#endif // __SIR_GL_STORAGE_BUFFER_H__
