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

#ifndef __SIR_GL_SAMPLER_H__
#define __SIR_GL_SAMPLER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../SIRGLShared.h"
#include <Renderer/RHI/SIRRenderSampler.h>

/**
 * @brief
 */
class SIRGLSampler final : public SIRRenderSampler
{
public:
	explicit SIRGLSampler( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderSamplerDesc& rDesc ) noexcept;
	SIRGLSampler( const SIRGLSampler& ) noexcept = delete;
	SIRGLSampler( SIRGLSampler&& ) noexcept = delete;
	~SIRGLSampler() noexcept override;

	SIRGLSampler& operator=( const SIRGLSampler& ) noexcept = delete;
	SIRGLSampler& operator=( SIRGLSampler&& ) noexcept = delete;

	void setMinFilter( const SIRRenderTextureFilter eMinFilter ) noexcept override;
	void setMagFilter( const SIRRenderTextureFilter eMagFilter ) noexcept override;
	void setMinLOD( const float fMinLOD ) noexcept override;
	void setMaxLOD( const float fMaxLOD ) noexcept override;
	void setLODBias( const float fLODBias ) noexcept override;
	void setAddressModeU( const SIRRenderAddressMode eAddressMode ) noexcept override;
	void setAddressModeV( const SIRRenderAddressMode eAddressMode ) noexcept override;
	void setAddressModeW( const SIRRenderAddressMode eAddressMode ) noexcept override;
	void setMaxAnisotropy( const uint8_t nMaxAnisotropy ) noexcept override;
	void setCompareOp( const SIRRenderCompareOp eCompareOp ) noexcept override;
	void setBorderColor( const uint8_t nBorderColor ) noexcept override;

private:
	GLuint m_hSamplerID;
};

#endif // __SIR_GL_SAMPLER_H__
