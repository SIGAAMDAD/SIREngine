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

#ifndef __SIR_DIRECTX_TEXTURE1D_H__
#define __SIR_DIRECTX_TEXTURE1D_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRDirectXResource.h"
#include <Renderer/RHI/SIRRenderTexture1D.h>

template<typename TTexture1D>
class SIRDirectXTexture1D : public virtual SIRRenderTexture1D, public SIRDirectXResource<TTexture1D>
{
public:
	SIRDirectXTexture1D( const SIRDirectXTexture1D& ) noexcept = delete;
	SIRDirectXTexture1D( SIRDirectXTexture1D&& ) noexcept = delete;
	~SIRDirectXTexture1D() noexcept override = default;

	SIRDirectXTexture1D& operator=( const SIRDirectXTexture1D& ) noexcept = delete;
	SIRDirectXTexture1D& operator=( SIRDirectXTexture1D&& ) noexcept = delete;

protected:
	explicit SIRDirectXTexture1D( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& rDesc ) noexcept
		: SIRRenderTexture1D( pDevice, rDesc )
	{
	}
};

#endif // __SIR_DIRECTX_TEXTURE1D_H__
