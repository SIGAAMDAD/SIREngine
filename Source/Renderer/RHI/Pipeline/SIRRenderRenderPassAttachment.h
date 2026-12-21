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

#ifndef __SIR_RENDER_RENDER_PASS_ATTACHMENT_H__
#define __SIR_RENDER_RENDER_PASS_ATTACHMENT_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "../SIRRenderTexture.h"
#include <Resources/SIRResourcePtr.h>

class SIRRenderRenderPass;

class SIRRenderRenderPassAttachment : public virtual SIRRenderResource, public virtual SIRRenderTexture
{
public:
	SIRRenderRenderPassAttachment( const SIRRenderRenderPassAttachment& ) noexcept = delete;
	SIRRenderRenderPassAttachment( SIRRenderRenderPassAttachment&& ) noexcept = delete;
	~SIRRenderRenderPassAttachment() noexcept override = default;

	SIRRenderRenderPassAttachment& operator=( const SIRRenderRenderPassAttachment& ) noexcept = delete;
	SIRRenderRenderPassAttachment& operator=( SIRRenderRenderPassAttachment&& ) noexcept = delete;

	/**
	 * @brief Checks whether this texture is currently attached to a renderpass object.
	 * @return True if this attachment is attached to a renderpass.
	 */
	SIR_NODISCARD virtual bool isAttached( void ) const noexcept = 0;

protected:
	explicit SIRRenderRenderPassAttachment( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderRenderPassAttachmentDesc& rDesc ) noexcept
		: m_eSlot( rDesc.eSlot )
	{
	}

	const SIRRenderRenderPassAttachmentSlot m_eSlot;
};

#endif // __SIR_RENDER_RENDER_PASS_ATTACHMENT_H__
