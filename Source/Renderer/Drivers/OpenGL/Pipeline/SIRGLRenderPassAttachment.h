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

#ifndef __SIR_GL_RENDER_PASS_ATTACHMENT_H__
#define __SIR_GL_RENDER_PASS_ATTACHMENT_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "../SIRGLShared.h"
#include "../SIRGLTexture.h"
#include <Renderer/RHI/SIRRenderRenderPassAttachment.h>

class SIRGLRenderPassAttachment final : public SIRRenderRenderPassAttachment, public SIRGLTexture
{
public:
	explicit SIRGLRenderPassAttachment( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderRenderPassAttachmentDesc& rDesc ) noexcept;
	SIRGLRenderPassAttachment( const SIRGLRenderPassAttachment& ) noexcept = delete;
	SIRGLRenderPassAttachment( SIRGLRenderPassAttachment&& ) noexcept = delete;
	~SIRGLRenderPassAttachment() noexcept override = default;

	SIRGLRenderPassAttachment& operator=( const SIRGLRenderPassAttachment& ) noexcept = delete;
	SIRGLRenderPassAttachment& operator=( SIRGLRenderPassAttachment&& ) noexcept = delete;

	SIR_NODISCARD bool isAttached( void ) const noexcept override;

	/**
	 * @brief
	 * @return
	 */
	SIRRenderResult attach( const GLuint hFramebufferID ) noexcept;
};

#endif // __SIR_GL_RENDER_PASS_ATTACHMENT_H__
