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

#ifndef __SIR_RENDER_TEXTURE2D_H__
#define __SIR_RENDER_TEXTURE2D_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRRenderTexture.h"

class SIRRenderTexture2D : public SIRRenderTexture
{
public:
	SIRRenderTexture2D( const SIRRenderTexture2D& ) noexcept = delete;
	SIRRenderTexture2D( SIRRenderTexture2D&& ) noexcept = delete;
	~SIRRenderTexture2D() noexcept override = default;

	SIRRenderTexture2D& operator=( const SIRRenderTexture2D& ) noexcept = delete;
	SIRRenderTexture2D& operator=( SIRRenderTexture2D&& ) noexcept = delete;

protected:
	explicit SIRRenderTexture2D( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& rDesc ) noexcept;
};

#endif // __SIR_RENDER_TEXTURE2D_H__
