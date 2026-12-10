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

#ifndef __SIR_PROGRAMMABLE_RENDER_TYPES_H__
#define __SIR_PROGRAMMABLE_RENDER_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Common/Types/SIRRenderTypes.h"
#include "../Common/Pipeline/SIRRenderShaderProgramTypes.h"
#include <stdint.h>
#include <Core/Containers/Views/SIRSpan.h>

// All descriptors are borrowed creation/call data. Native objects retain owned copies.
enum class SIRRenderProgrammableFeature : uint8_t
{
	NativeVertexArrays,
	NativeSamplerObjects,
	UniformBuffers,
	GeometryShader,
	TessellationShader,
	MultipleRenderTargets,
	DepthOnlyFramebuffer,
	Texture3D,
	TextureArray,
	NonPowerOfTwoTextures,
	SampledDepth,
	Multisample,
	ColorResolve,
	Scissor,
	SeparateAlphaBlend,
	IndependentBlend,
	TwoSidedStencil,
	Wireframe,
	BlendConstant,
	SampleMask,
	GpuCompletion,
	BaseVertex,
	VertexStreamOffset,
	Index32,
	InstancedDraw,
	IndexedInstancedDraw,
	WriteDiscard,
	WriteNoOverwrite,
	TextureCopy,
	MipmapGeneration,
	AnisotropicFilter,
	SamplerComparison,
	SRGBSampling,
	SRGBFramebuffer,
	OcclusionQuery,
	TimestampQuery,
	DepthBias,
	SlopeScaledDepthBias,
	TypedBufferViews,
	StructuredBufferViews,
	RawBufferViews,
	WritableStorageBuffers
};

struct SIRRenderProgrammableDrawableInfo
{
	uint32_t nWidth;
	uint32_t nHeight;
	uint32_t nSamples;
	SIRRenderFormat eColorFormat;
	SIRRenderFormat eDepthStencilFormat;
};

struct SIRRenderProgrammableLimits
{
	uint32_t nMaxVertexAttributes;
	uint32_t nMaxVertexStreams;
	uint32_t nMaxVertexStride;
	uint32_t nMaxColorAttachments;
	uint32_t nMaxTextureWidth;
	uint32_t nMaxTextureHeight;
	uint32_t nMaxTextureDepth;
	uint32_t nMaxTextureArrayLayers;
	uint32_t nMaxViewportWidth;
	uint32_t nMaxViewportHeight;
	uint32_t nMaxVertexIndex;
	uint32_t nMaxPrimitiveCount;
	uint64_t nMaxBufferSizeBytes;
};

// Limits are per real shader target, not the native API's advertised marketing version.
struct SIRRenderShaderLimits
{
	SIRRenderVersion version;
	uint32_t nMaxFloat4Constants;
	uint32_t nMaxSampledTextures;
	uint32_t nMaxSamplers;
	uint32_t nMaxUniformBuffers;
	uint32_t nMaxUniformBufferBytes;
};

struct SIRRenderTextureSubresource
{
	uint32_t nMip;
	uint32_t nLayer;
};

struct SIRRenderClearDesc
{
	SIRRenderColorValue color;
	float fDepth;
	uint8_t nStencil;
	bool bColor;
	bool bDepth;
	bool bStencil;
};

#endif // __SIR_PROGRAMMABLE_RENDER_TYPES_H__
