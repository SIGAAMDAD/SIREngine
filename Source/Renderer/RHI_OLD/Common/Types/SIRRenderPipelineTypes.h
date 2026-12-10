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

#ifndef __SIR_RENDER_PIPELINE_TYPES_H__
#define __SIR_RENDER_PIPELINE_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderShaderExtensions.h"
#include "SIRRenderTypes.h"

// Programmable-only operand vocabulary. Stages, subgroup features and stream output require
// actual profile support; pre-cooked specialization variants can replace native specialization.

/**
 * Mask of supported lane-group operations within shaders. E.g. ballot plus shuffle compacts
 * visible meshlets within a wave; arithmetic supports reductions. Subgroup size and stage support
 * are separate; Vulkan subgroup capabilities, DX wave operations or GL extensions must be checked.
 */
enum class SIRRenderSubgroupOperation : uint32_t
{
	None = 0,
	Basic = 1U << 0,
	Vote = 1U << 1,
	Arithmetic = 1U << 2,
	Ballot = 1U << 3,
	Shuffle = 1U << 4,
	ShuffleRelative = 1U << 5,
	Clustered = 1U << 6,
	Quad = 1U << 7
};

/**
 * Input artifact format, not source language alone. Dxbc suits D3d10/11 shader models, Dxil modern
 * D3d12, D3DShaderTokens older D3D, Spirv Vulkan/compatible GL, Glsl source GL, Msl Metal and
 * ARBAssembly legacy programmable GL. NativeBinary is backend-specific. Query format/stage/target
 * support.
 */
/**
 * Logical shader-visible resource category. UniformBuffer holds constants, StorageBuffer may be
 * writable, ReadOnlyStorageBuffer supports SRV-style reads, TexelBuffer is typed sampled access,
 * StorageTexelBuffer typed storage access. Combined samplers, input attachments, inline constants
 * and acceleration structures require compatible native lowering.
 */
enum class SIRRenderBindingType : uint8_t
{
	UniformBuffer,
	StorageBuffer,
	SampledTexture,
	StorageTexture,
	CombinedTextureSampler,
	Sampler,
	TexelBuffer,
	InputAttachment,
	AccelerationStructure,
	ReadOnlyStorageBuffer,
	StorageTexelBuffer,
	InlineConstants
};

// Binding-table interpretation, separate from descriptor category. Zero preserves the
// existing ordinary bound-slot aggregate initialization. Bindless uses paired
// texture/sampler entries in the shared profile; non-uniform use is separately gated.
enum class SIRRenderBindingMode : uint8_t
{
	Bound,
	Bindless,
	BindlessNonUniform
};

/** Logical binding location, array count, visibility and operand kind. */
struct SIRRenderBindingSlotDesc
{
	uint32_t nSet;
	uint32_t nBinding;
	uint32_t nCount;
	uint32_t nShaderStageMask;
	SIRRenderBindingType eType;
	SIRRenderBindingMode eMode;
};

/**
 * Borrowed binding declarations and inline constant byte/stage limits for createBindingLayout.
 * Used to validate immutable binding sets and pipeline compatibility.
 * Driver retains owned copies of the layout.
 */
struct SIRRenderBindingLayoutDesc
{
	SIRSpan<const SIRRenderBindingSlotDesc> slots;
	uint32_t nConstantByteCount;
	uint32_t nConstantStageMask;
};

/**
 * One compile-time constant override identified by module-local constant ID, with exact typed
 * bytes. E.g. ID 0 uint32 value 8 sets shadow sample count; ID 1 VkBool32 value 1 enables shadows.
 * Vulkan uses VkSpecializationInfo at pipeline creation; GL SPIR-V uses glSpecializeShader before
 * link with supported 32-bit values. D3D bytecode needs a cooked/compiled variant; arbitrary
 * Dxbc/Dxil cannot be specialized in place. Match declared type/width, reject duplicate or invalid
 * IDs, copy bytes if deferred. For SPIR-V Vulkan booleans use VkBool32, not C++ bool. Values
 * remain constant for the resulting pipeline.
 *
 * Example (value bytes live through pipeline creation):
 *   uint32_t nSamples = 8;
 *   SIRRenderShaderSpecialization samples{ 0, { &nSamples, sizeof( nSamples ) } };
 *   // SPIR-V: layout(constant_id = 0) const uint SHADOW_SAMPLES = 16;
 *   // Slang: [vk::constant_id(0)] const uint SHADOW_SAMPLES = 16;
 */
struct SIRRenderShaderSpecialization
{
	uint32_t nConstantId;
	SIRRenderByteView value;
};

/**
 * Borrowed specialization overrides, paired in order with shader objects supplied via
 * the program. The shader object determines the stage. Example: fragment ID 0 selects PCF
 * sample count; compute ID 2 selects a workgroup size. An empty list uses module defaults or
 * pre-specialized bytecode.
 * Specialization is part of pipeline identity; never change it during a draw or mutate a shared
 * shader/program used by other variants.
 *
 * Example: supply the specialization array for the fragment shader in program order.
 * The program is supplied separately to createGraphicsPipeline; a new constant value
 * requires a new specialized pipeline. Legacy D3D variants are selected before creation.
 */
struct SIRRenderShaderStageDesc
{
	SIRSpan<const SIRRenderShaderSpecialization> specializations;
};

/**
 * Artifact consumed by createShader: bytecode/source bytes, backend-specific cooked binding
 * metadata, entry point, stage, format and target version. E.g. Slang-generated SPIR-V versus
 * Dxbc. Entry point must fit and be terminated where required. Copy borrowed artifacts if retained
 * for compilation, linking or variant creation.
 */
struct SIRRenderShaderCode
{
	SIRRenderByteView bytes;
	SIRRenderByteView bindingMetadata; // Cooked for this backend; driver interprets it.
	char szEntryPoint[64];
	SIRRenderShaderFormat eFormat;
	SIRRenderShaderStage eStage;
	SIRRenderVersion targetVersion;
};

/**
 * Shader-stage/format-specific limits used by the cooker or runtime compiler. Older D3D profiles
 * constrain instruction/register counts; modern profiles expose buffer/image limits, dynamic
 * branching, derivatives and subgroup operations. Zero/unavailable fields require backend
 * interpretation; query exact target rather than assume parity.
 */
struct SIRRenderShaderTargetCapabilities
{
	SIRRenderShaderFormat eFormat;
	SIRRenderShaderStage eStage;
	SIRRenderVersion targetVersion;
	uint32_t nMaxInstructionSlots;
	uint32_t nMaxFloatRegisters;
	uint32_t nMaxIntRegisters;
	uint32_t nMaxBoolRegisters;
	uint32_t nMaxSampledTextures;
	uint32_t nMaxSamplers;
	uint32_t nMaxUniformBuffers;
	uint32_t nMaxStorageBuffers;
	uint32_t nMaxStorageImages;
	uint32_t nSubgroupOperationMask; // Driver-normalized operations; zero if unavailable.
	uint32_t nMinSubgroupSize;
	uint32_t nMaxSubgroupSize;
	uint64_t nMaxUniformBufferRangeBytes;
	uint64_t nMaxStorageBufferRangeBytes;
	bool bDynamicBranching;
	bool bDerivatives;
};

/**
 * Identifies stream output source location and component range mapped to a destination output
 * slot. Used to capture vertex/geometry shader outputs, e.g. GPU-generated particles. Native D3D
 * stream-output semantic names or GL transform-feedback varyings come from shader metadata;
 * validate component ranges.
 */
struct SIRRenderStreamOutputElement
{
	uint32_t nStream;
	uint32_t nOutputSlot;
	uint32_t nLocation;
	uint8_t nFirstComponent;
	uint8_t nComponentCount;
};

/**
 * Stream-output element list, destination strides in bytes and rasterized stream selection.
 * INVALID_INDEX disables rasterization; empty elements disable capture. Maps to D3D stream output
 * or GL transform feedback when supported; retained arrays must be copied. Actual destination
 * buffers are bound separately.
 */
struct SIRRenderStreamOutputDesc
{
	SIRSpan<const SIRRenderStreamOutputElement> elements;
	SIRSpan<const uint32_t> strides; // Bytes per output slot.
	uint32_t nRasterizedStream; // INVALID_INDEX disables rasterization.
};

/**
 * Creates immutable programmable draw state from stage specializations, vertex layout, graphics
 * state, target signature and optional stream output. Pair shader entries with program shader
 * order; e.g. build opaque and transparent variants from the same program. GL/D3d11 may retain
 * state for binding, Vulkan/D3d12 create pipeline state; validate nested borrowed arrays.
 */
struct SIRRenderGraphicsPipelineDesc
{
	SIRSpan<const SIRRenderShaderStageDesc> shaders; // Per-stage specialization for the supplied prepared program; empty uses defaults.
	SIRRenderGraphicsState state;
	SIRRenderTargetLayout targets;
	SIRRenderStreamOutputDesc streamOutput; // Empty elements disable stream output.
};

/**
 * Compute pipeline specialization for the program's compute stage. E.g. compile a meshlet culling
 * kernel with fixed workgroup size. Does not set dispatch group count; use
 * SIRRenderDispatchArguments for each invocation. Compute capability and actual shader target are
 * mandatory.
 */
struct SIRRenderComputePipelineDesc
{
	SIRRenderShaderStageDesc shader;
};

// Buffer views, sparse page descriptions and GPU command data layouts

/**
 * Describes interpretation of a buffer range: Raw byte-addressed, Structured fixed-stride records,
 * Typed formatted elements. D3D raw/structured SRV/UAV and GL/Vulkan storage/texel buffers have
 * distinct rules. Validate format, stride, usage and alignment for the selected kind.
 */
enum class SIRRenderBufferViewKind : uint8_t
{
	Raw,
	Structured,
	Typed
};

/**
 * Requests a storage-view counter for append/consume or explicit counter operations. Useful for
 * compact visibility lists and generated workloads. D3d11 UAV counters or shader-managed counters
 * can implement supported semantics; driver owns backing and initialization behavior.
 */
enum class SIRRenderBufferCounterMode : uint8_t
{
	None,
	AppendConsume,
	Counter
};

/**
 * View of separately supplied buffer range with usage, stride, format, interpretation and optional
 * counter. E.g. structured light records or R32Uint texel table. Offset is relative to logical
 * buffer; enforce native range alignment and counter restrictions. View does not allocate payload
 * storage.
 */
struct SIRRenderBufferViewDesc
{
	SIRRenderBufferRange range; // Relative to the buffer supplied separately.
	SIRRenderBufferUsage eUsage;
	uint32_t nStrideBytes;
	SIRRenderFormat eFormat;
	SIRRenderBufferViewKind eKind;
	SIRRenderBufferCounterMode eCounterMode; // Driver owns any required counter backing.
};

// Commitment intent for one separately supplied resource.

// Argument and count offsets refer to independently supplied buffers.
/**
 * Describes indirect argument-buffer offsets, stride, maximum command count and optional separate
 * count buffer. Indexed selects indexed record format; counted draws require matching count
 * support. E.g. GPU culling writes compact commands; D3d11 may support single indirect draws but
 * not GPU-counted multidraw. Check bounds and ordering.
 */
struct SIRRenderIndirectArguments
{
	uint64_t nArgumentOffsetBytes;
	uint64_t nCountOffsetBytes;
	uint32_t nMaxCommandCount;
	uint32_t nStrideBytes;
	bool bIndexed;
	bool bCounted; // Count buffer supplied separately when true.
};

/**
 * GPU-readable 16-byte nonindexed indirect draw record: vertex count, instance count, first
 * vertex, first instance. Matches VkDrawIndirectCommand and GL DrawArraysIndirect/D3d11 nonindexed
 * argument layouts; individual fields may require backend capability checks.
 */
struct SIRRenderIndirectDrawCommand
{
	uint32_t nVertexCount;
	uint32_t nInstanceCount;
	uint32_t nFirstVertex;
	uint32_t nFirstInstance;
};

/**
 * GPU-readable 20-byte indexed draw record: index count, instance count, first index, signed base
 * vertex and first instance. Matches common Vulkan/GL/D3D indexed indirect layouts. First index is
 * in elements, not bytes; do not add padding or change field order.
 */
struct SIRRenderIndirectDrawIndexedCommand
{
	uint32_t nIndexCount;
	uint32_t nInstanceCount;
	uint32_t nFirstIndex;
	int32_t nVertexOffset;
	uint32_t nFirstInstance;
};

/**
 * Three unsigned workgroup counts (12-byte indirect ABI). Used by dispatch and mesh dispatch; e.g.
 * ceil(visibleObjectCount / groupSize) in X. Counts are groups, not threads. Validate
 * per-dimension and backend limits; no implicit bounds checking of shader invocations.
 */
struct SIRRenderDispatchArguments
{
	uint32_t nGroupX;
	uint32_t nGroupY;
	uint32_t nGroupZ;
};

#define SIR_RHI_ASSERT_POD( Type ) \
	static_assert( \
		std::is_trivial<Type>::value && std::is_standard_layout<Type>::value && std::is_trivially_copyable<Type>::value && std::is_aggregate<Type>::value, \
		#Type " must be a POD aggregate" \
	)
SIR_RHI_ASSERT_POD( SIRRenderShaderSpecialization );
SIR_RHI_ASSERT_POD( SIRRenderShaderStageDesc );
SIR_RHI_ASSERT_POD( SIRRenderShaderCode );
SIR_RHI_ASSERT_POD( SIRRenderShaderTargetCapabilities );
SIR_RHI_ASSERT_POD( SIRRenderStreamOutputElement );
SIR_RHI_ASSERT_POD( SIRRenderStreamOutputDesc );
static_assert(
	std::is_standard_layout<SIRRenderGraphicsPipelineDesc>::value && std::is_trivially_copyable<SIRRenderGraphicsPipelineDesc>::value &&
		std::is_aggregate<SIRRenderGraphicsPipelineDesc>::value,
	"Graphics pipeline descriptions must be trivially copyable standard-layout aggregates"
);
SIR_RHI_ASSERT_POD( SIRRenderComputePipelineDesc );
SIR_RHI_ASSERT_POD( SIRRenderBufferViewDesc );
SIR_RHI_ASSERT_POD( SIRRenderIndirectArguments );
SIR_RHI_ASSERT_POD( SIRRenderIndirectDrawCommand );
SIR_RHI_ASSERT_POD( SIRRenderIndirectDrawIndexedCommand );
SIR_RHI_ASSERT_POD( SIRRenderDispatchArguments );
SIR_RHI_ASSERT_POD( SIRRenderBindingSlotDesc );
SIR_RHI_ASSERT_POD( SIRRenderBindingLayoutDesc );
#undef SIR_RHI_ASSERT_POD

static_assert( sizeof( SIRRenderIndirectDrawCommand ) == 16, "Indirect draw ABI" );
static_assert( sizeof( SIRRenderIndirectDrawIndexedCommand ) == 20, "Indirect indexed draw ABI" );
static_assert( sizeof( SIRRenderDispatchArguments ) == 12, "Indirect dispatch ABI" );

#endif // __SIR_RENDER_PIPELINE_TYPES_H__
