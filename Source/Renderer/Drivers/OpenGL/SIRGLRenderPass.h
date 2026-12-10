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

#ifndef __SIR_GL_RENDER_PASS_H__
#define __SIR_GL_RENDER_PASS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Renderer/RHI/SIRRenderRenderPass.h>
#include "SIRGLShared.h"

class SIRGLRenderPass final : public SIRRenderRenderPass
{
public:
	explicit SIRGLRenderPass( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderRenderPassDesc& desc ) noexcept;
	~SIRGLRenderPass() noexcept override;

	SIRRenderResult beginRender( void ) noexcept override;
	SIRRenderResult clear( const SIRRenderBufferMask eMask ) noexcept override;
	SIRRenderResult blit( SIRResourceWritePtr<SIRRenderRenderPass>& pDest ) noexcept override;
	SIRRenderResult endRender( void ) noexcept override;

private:
	GLuint m_hFramebufferID;
};

#endif // __SIR_GL_RENDER_PASS_H__
