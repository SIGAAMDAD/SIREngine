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

#ifndef __SIR_GL_TEXTURE_H__
#define __SIR_GL_TEXTURE_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRGLShared.h"
#include <Renderer/RHI/SIRRenderTexture.h>

class SIRGLTexture : public SIRRenderTexture
{
public:
	explicit SIRGLTexture( const SIRSharedPtr<SIRRenderDevice>& device, const SIRRenderTextureDesc& rDesc ) noexcept;
	SIRGLTexture( const SIRGLTexture& ) noexcept = delete;
	SIRGLTexture( SIRGLTexture&& ) noexcept = delete;
	~SIRGLTexture() noexcept override;

	SIRGLTexture& operator=( const SIRGLTexture& ) noexcept = delete;
	SIRGLTexture& operator=( SIRGLTexture&& ) noexcept = delete;

	SIRRenderResult clear( const SIRRenderRect& rRegion ) noexcept override;
	SIRRenderResult copy( SIRResourceWritePtr<SIRRenderTexture>& pDest, const SIRRenderRect& rBox ) noexcept override;
	SIRRenderResult read( SIRSpan<uint8_t>& rDest, const SIRRenderRect& rRegion ) noexcept override;
	SIRRenderResult upload( const SIRSpan<const uint8_t>& rSource, const SIRRenderRect& rSourceRegion, const SIRRenderRect& rTargetRegion ) noexcept override;

protected:
	GLuint m_hTextureID;
};

#endif // __SIR_GL_TEXTURE_H__
