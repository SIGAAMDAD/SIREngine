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

#ifndef __SIR_RENDER_TEXTURE1D_H__
#define __SIR_RENDER_TEXTURE1D_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRRenderTexture.h"

class SIRRenderTexture1D : public SIRRenderTexture
{
public:
	SIRRenderTexture1D( const SIRRenderTexture1D& ) noexcept = delete;
	SIRRenderTexture1D( SIRRenderTexture1D&& ) noexcept = delete;
	~SIRRenderTexture1D() noexcept override = default;

	SIRRenderTexture1D& operator=( const SIRRenderTexture1D& ) noexcept = delete;
	SIRRenderTexture1D& operator=( SIRRenderTexture1D&& ) noexcept = delete;

protected:
	explicit SIRRenderTexture1D( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& rDesc ) noexcept;
};

#endif // __SIR_RENDER_TEXTURE1D_H__
