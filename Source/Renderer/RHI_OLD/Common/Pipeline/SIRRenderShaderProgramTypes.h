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

#ifndef __SIR_RENDER_SHADER_PROGRAM_TYPES_H__
#define __SIR_RENDER_SHADER_PROGRAM_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../SIRRenderForwardDeclarations.h"
#include <Resources/SIRResourcePtr.h>
#include "../Types/SIRRenderPipelineTypes.h"

enum class SIRRenderConstantStorage : uint8_t
{
	FloatRegisters,
	UniformArray,
	UniformBuffer
};

struct SIRRenderConstantBlockDesc
{
	uint32_t nSlot;
	uint32_t nFloat4Count;
};

// All offsets/counts are in float4 units; GLSL names denote active vec4/vec4[] or std140 blocks.
// FloatRegisters: nNativeSlot = first register, nNativeOffset = 0.
// UniformArray: szName = uniform, nNativeSlot = 0, nNativeOffset = first array element.
// UniformBuffer: nNativeSlot = stage binding (GL global binding), nNativeOffset = destination float4.
struct SIRRenderShaderConstantBinding
{
	SIRRenderShaderStage eStage;
	SIRRenderConstantStorage eStorage;
	uint32_t nBlockSlot;
	uint32_t nFirstVector;
	uint32_t nVectorCount;
	uint32_t nNativeSlot;
	uint32_t nNativeOffset;
	char szName[64];
};

struct SIRRenderShaderTextureBinding
{
	SIRRenderShaderStage eStage;
	SIRRenderTextureDimension eDimension;
	uint32_t nSlot;
	uint32_t nNativeTextureSlot;
	uint32_t nNativeSamplerSlot;
	char szName[64]; // GL combined sampler uniform; native slots equal on GL and D3D8/9.
};

// Native shader-readable/writable buffer bindings; GL names identify buffer sampler uniforms.
struct SIRRenderShaderBufferBinding
{
	SIRRenderShaderStage eStage;
	SIRRenderBufferViewKind eKind;
	uint32_t nSlot;
	uint32_t nNativeSlot;
	bool bWritable;
	char szName[64];
};

// Borrowed creation data. The program owns copies of identity and binding metadata.
struct SIRRenderShaderProgramDesc
{
	SIRSpan<const SIRResourcePtr<SIRRenderShader>> shaders;
	SIRSpan<const SIRRenderConstantBlockDesc> constants;
	SIRSpan<const SIRRenderShaderConstantBinding> constantBindings;
	SIRSpan<const SIRRenderShaderTextureBinding> textureBindings;
	SIRSpan<const SIRRenderShaderBufferBinding> bufferBindings;
};

#endif // __SIR_RENDER_SHADER_PROGRAM_TYPES_H__
