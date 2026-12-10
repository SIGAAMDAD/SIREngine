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

#ifndef __SIRRENDER_BINDING_SET_H__
#define __SIRRENDER_BINDING_SET_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Device/SIRRenderForwardDeclarations.h"
#include "../../Common/Resources/SIRRenderResource.h"
#include "../../Common/Resources/SIRRenderTextureView.h"
#include "../../Common/Types/SIRRenderPipelineTypes.h"

class SIRRenderBindingSet : public SIRRenderResource
{
public:
	~SIRRenderBindingSet() noexcept override;

	// The immutable layout determines semantic use. Full textures and texture views remain distinct.
	struct BufferBinding
	{
		uint32_t nBinding;
		uint32_t nArrayIndex;
		SIRResourcePtr<SIRRenderStorageBuffer> pBuffer;
		SIRRenderBufferRange range;
	};

	struct BufferViewBinding
	{
		uint32_t nBinding;
		uint32_t nArrayIndex;
		SIRResourcePtr<SIRRenderStorageBufferView> pView;
	};

	struct TextureBinding
	{
		uint32_t nBinding;
		uint32_t nArrayIndex;
		SIRResourcePtr<SIRRenderTexture> pTexture;
		SIRResourcePtr<SIRRenderSampler> pSampler; // Only for combined bindings.
	};

	struct TextureViewBinding
	{
		uint32_t nBinding;
		uint32_t nArrayIndex;
		SIRResourcePtr<SIRRenderTextureView> pView;
		SIRResourcePtr<SIRRenderSampler> pSampler; // Only for combined bindings.
	};

	struct SamplerBinding
	{
		uint32_t nBinding;
		uint32_t nArrayIndex;
		SIRResourcePtr<SIRRenderSampler> pSampler;
	};

	struct ConstantBinding
	{
		uint32_t nBinding;
		uint32_t nArrayIndex;
		SIRRenderByteView constants;
	};

	struct AccelerationBinding
	{
		uint32_t nBinding;
		uint32_t nArrayIndex;
		SIRResourcePtr<SIRRenderAccelerationStructure> pAcceleration;
	};

	struct Bindings
	{
		uint32_t nSetIndex;
		SIRSpan<const BufferBinding> buffers;
		SIRSpan<const BufferViewBinding> bufferViews;
		SIRSpan<const TextureBinding> textures;
		SIRSpan<const TextureViewBinding> textureViews;
		SIRSpan<const SamplerBinding> samplers;
		SIRSpan<const ConstantBinding> constants;
		SIRSpan<const AccelerationBinding> acceleration;
	};

	const SIRResourcePtr<SIRRenderBindingLayout>& getLayout( void ) const noexcept
	{
		return m_pLayout;
	}

	uint32_t getSetIndex( void ) const noexcept
	{
		return m_Bindings.nSetIndex;
	}

	Bindings getBindings( void ) const noexcept
	{
		return hasValidMetadata() ? m_Bindings : Bindings{};
	}

protected:
	SIRRenderBindingSet(
		const SIRSharedPtr<SIRRenderDevice>& pDevice,
		const SIRResourcePtr<SIRRenderBindingLayout>& pLayout,
		const Bindings& rBindings
	) noexcept;

private:
	const SIRResourcePtr<SIRRenderBindingLayout> m_pLayout;
	Bindings m_Bindings{};
	void *m_pMetadata{};
	size_t m_nMetadataBytes{};
};

#endif // __SIRRENDER_BINDING_SET_H__
