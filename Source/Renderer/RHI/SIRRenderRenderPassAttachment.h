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

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderTexture.h"

class SIRRenderRenderPassAttachment : public SIRRenderTexture
{
public:
	virtual ~SIRRenderRenderPassAttachment() noexcept = default;

protected:
	explicit SIRRenderRenderPassAttachment( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& rDesc ) noexcept
		: SIRRenderTexture( pDevice, rDesc )
	{
	}
};

#endif // __SIR_RENDER_RENDER_PASS_ATTACHMENT_H__
