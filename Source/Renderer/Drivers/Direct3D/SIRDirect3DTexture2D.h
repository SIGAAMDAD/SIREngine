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

#ifndef __SIR_DIRECT3D_TEXTURE2D_H__
#define __SIR_DIRECT3D_TEXTURE2D_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRDirect3DResource.h"
#include <Renderer/RHI/SIRRenderTexture2D.h>

template<typename TTexture2D>
class SIRDirect3DTexture2D : public virtual SIRRenderTexture2D, public SIRDirect3DResource<TTexture2D>
{
public:
	SIRDirect3DTexture2D( const SIRDirect3DTexture2D& ) noexcept = delete;
	SIRDirect3DTexture2D( SIRDirect3DTexture2D&& ) noexcept = delete;
	~SIRDirect3DTexture2D() noexcept override = default;

	SIRDirect3DTexture2D& operator=( const SIRDirect3DTexture2D& ) noexcept = delete;
	SIRDirect3DTexture2D& operator=( SIRDirect3DTexture2D&& ) noexcept = delete;

protected:
	explicit SIRDirect3DTexture2D( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& rDesc ) noexcept
		: SIRRenderTexture2D( pDevice, rDesc )
	{
	}
};

#endif // __SIR_DIRECT3D_TEXTURE2D_H__
