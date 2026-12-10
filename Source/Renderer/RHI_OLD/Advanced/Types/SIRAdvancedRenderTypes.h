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

#ifndef __SIR_ADVANCED_RENDER_TYPES_H__
#define __SIR_ADVANCED_RENDER_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../../Common/Types/SIRRenderAdvancedExtensions.h"
#include "../../Common/Types/SIRRenderPipelineTypes.h"

// Advanced-only operands. None of these records is required by the portable device base.

/**
 * Query record for a candidate fragment rate/sample configuration, supported combiners and
 * rate-image texel-size bounds. Validate actual rate with MSAA and attachment restrictions;
 * Vulkan/D3d12 support is hardware-tier dependent.
 */
struct SIRRenderShadingRateSupport
{
	SIRRenderShadingRate rate;
	SIRRenderSampleDesc samples;
	uint32_t nCombinerMask;
	uint32_t nMinAttachmentTexelWidth;
	uint32_t nMinAttachmentTexelHeight;
	uint32_t nMaxAttachmentTexelWidth;
	uint32_t nMaxAttachmentTexelHeight;
};

/**
 * Mesh-shader graphics pipeline creation with task/mesh/fragment stages as applicable, graphics
 * state and target layout. Mesh workgroups produce geometry directly, so no conventional
 * vertex-input layout is required. Shader order matches supplied program; require MeshShaders and
 * exact stage support.
 */
struct SIRRenderMeshPipelineDesc
{
	SIRSpan<const SIRRenderShaderStageDesc> shaders; // Empty uses defaults; otherwise program order.
	SIRRenderGraphicsState state;
	SIRRenderTargetLayout targets;
};

/**
 * Maximum mesh shader output vertices/primitives and task/mesh workgroup dimensions. Use to choose
 * cooked meshlet sizes and shader variants. Per-axis maxima are not proof a combined workgroup or
 * output size is legal; query native additional limits where necessary.
 */
struct SIRRenderMeshLimits
{
	uint32_t nMaxOutputVertices;
	uint32_t nMaxOutputPrimitives;
	uint32_t nMaxMeshWorkgroup[3];
	uint32_t nMaxTaskWorkgroup[3];
};

/**
 * BottomLevel describes geometric primitives (BLAS); TopLevel describes instances of BLAS objects
 * (TLAS). Used for ray tracing and ray queries, not ordinary scene frustum-culling BVH storage.
 * Geometry type must match structure type.
 */
enum class SIRRenderAccelerationType : uint8_t
{
	BottomLevel,
	TopLevel
};

/**
 * Discriminant for ray geometry payload: triangles, procedural AABBs or instances. Triangles/AABBs
 * are BLAS input, instances TLAS input. Validate native geometry limits and corresponding active
 * union member.
 */
enum class SIRRenderRayGeometryType : uint8_t
{
	Triangles,
	AABBs,
	Instances
};

/**
 * Shader group kind for a ray pipeline. General is ray-generation/miss/callable; TrianglesHit uses
 * native triangle intersection with hit shaders; ProceduralHit supplies an intersection shader for
 * AABBs. Exact legal shader stage combinations require validation.
 */
enum class SIRRenderRayTracingGroupType : uint8_t
{
	General,
	TrianglesHit,
	ProceduralHit
};

// Shader ordinals are local to this pipeline description, not resource identities.
/**
 * Pipeline-local shader ordinals for one general/hit group. Use INVALID_INDEX for absent shader
 * slots where permitted. E.g. closest-hit plus optional any-hit for alpha-tested triangles. Group
 * ordinal later identifies shader-table records; these are not global shader handles.
 */
struct SIRRenderRayTracingGroup
{
	uint32_t nGeneralShader;
	uint32_t nClosestHit;
	uint32_t nAnyHit;
	uint32_t nIntersection;
	SIRRenderRayTracingGroupType eType;
};

/**
 * Geometry build hints controlling opacity and repeated any-hit invocations. Opaque can skip
 * any-hit evaluation; NoDuplicateAnyHit constrains repeated callbacks. Only set when actual
 * material/algorithm permits; may influence traversal performance.
 */
enum class SIRRenderRayGeometryFlag : uint32_t
{
	None = 0,
	Opaque = 1U << 0,
	NoDuplicateAnyHit = 1U << 1
};

/**
 * Build policy bits for update, compaction, fast tracing/building and reduced memory. E.g. static
 * geometry prefers fast trace and compaction; deforming geometry may AllowUpdate. Native
 * update/compaction compatibility and size requirements must be queried before allocation.
 */
enum class SIRRenderAccelerationBuildFlag : uint32_t
{
	None = 0,
	AllowUpdate = 1U << 0,
	AllowCompaction = 1U << 1,
	PreferFastTrace = 1U << 2,
	PreferFastBuild = 1U << 3,
	MinimizeMemory = 1U << 4
};

/**
 * Triangle vertex/index/optional transform ranges plus vertex stride, highest vertex index and
 * format. Operands are supplied separately; indices empty and index type None for nonindexed
 * geometry. Validate vertex format, offsets, alignment and primitive counts against
 * Vulkan/DXR/other native build requirements.
 */
struct SIRRenderRayTriangles
{
	SIRRenderBufferRange vertices; // Relative to separately supplied vertex buffer.
	SIRRenderBufferRange indices; // Empty for unindexed triangles.
	SIRRenderBufferRange transform; // Empty when no transform buffer is supplied.
	uint32_t nVertexStrideBytes;
	uint32_t nMaxVertex;
	SIRRenderFormat eVertexFormat;
	SIRRenderIndexType eIndexType; // None for unindexed triangles.
};

/**
 * Range of procedural axis-aligned bounds and byte stride in a separately supplied buffer.
 * Typically six floats per AABB in the native representation; driver checks layout and alignment.
 * Intersection shader determines actual hit inside each box.
 */
struct SIRRenderRayAABBs
{
	SIRRenderBufferRange boxes; // Relative to separately supplied AABB buffer.
	uint32_t nStrideBytes;
};

/**
 * Per-instance traversal overrides for triangle facing/culling and opacity. E.g. ForceNonOpaque
 * for alpha-tested instances. ForceOpaque and ForceNonOpaque are incompatible; translate winding
 * consistently with native transform conventions.
 */
enum class SIRRenderRayInstanceFlag : uint32_t
{
	None = 0,
	DisableTriangleCull = 1U << 0,
	FlipTriangleFacing = 1U << 1,
	ForceOpaque = 1U << 2,
	ForceNonOpaque = 1U << 3
};

/**
 * Logical instance record: row-major 3x4 transform, custom index, shader-record offset, flags and
 * 8-bit visibility mask. BLAS reference is supplied separately; driver packs native instance
 * records and checks native bit-field widths. Not a native binary ABI record; ray mask filters
 * instances.
 */
struct SIRRenderRayInstance
{
	float szTransform[12]; // Row-major affine 3x4 matrix.
	uint32_t nCustomIndex;
	uint32_t nShaderRecordOffset;
	uint32_t nFlags;
	uint8_t nMask;
};

/**
 * Borrowed instance descriptions for top-level acceleration build. BLAS objects are supplied in
 * matching order (including repeated objects for multiple instances). Capture descriptions and
 * dependencies for deferred execution; validate all referenced structures and count.
 */
struct SIRRenderRayInstances
{
	SIRSpan<const SIRRenderRayInstance> instances; // BLAS objects are supplied in the same order.
};

/**
 * Union of triangle, AABB and instance geometry layouts. Read only the member selected by
 * SIRRenderRayGeometry::eType. Contains descriptions/ranges, not GPU addresses or owning BLAS
 * references.
 */
union SIRRenderRayGeometryPayload
{
	SIRRenderRayTriangles triangles;
	SIRRenderRayAABBs boxes;
	SIRRenderRayInstances instances;
};

/**
 * Tagged build input plus primitive count and geometry flags. Select matching active payload;
 * count denotes triangles, boxes or instances according to kind. Used to query allocation sizes
 * and record a build with matching separately supplied resources.
 */
struct SIRRenderRayGeometry
{
	SIRRenderRayGeometryType eType;
	SIRRenderRayGeometryPayload payload;
	uint32_t nPrimitiveCount;
	uint32_t nFlags;
};

/**
 * Ray shader stage list, shader groups, recursion depth and payload/attribute byte limits. E.g.
 * one raygen, miss and triangle hit group for shadows. Vulkan ray pipelines/DXR state objects use
 * different native construction; retain/copy borrowed group and stage data and validate limits.
 */
struct SIRRenderRayTracingPipelineDesc
{
	SIRSpan<const SIRRenderShaderStageDesc> shaders; // Empty uses defaults; otherwise program order.
	SIRSpan<const SIRRenderRayTracingGroup> groups;
	uint32_t nMaxRecursionDepth;
	uint32_t nMaxPayloadBytes;
	uint32_t nMaxAttributeBytes;
};

/**
 * Creation capacity, BLAS/TLAS type and allowed build flags. Allocate using previously queried
 * build sizes; capacity is bytes, not primitive count. Native backing and resource identity are
 * supplied/managed by driver.
 */
struct SIRRenderAccelerationStructureDesc
{
	SIRRenderAccelerationType eType;
	uint32_t nBuildFlags;
	uint64_t nCapacityBytes;
};

// Build layout and flags only; source, destination and geometry buffers are separate.
/**
 * Borrowed geometry descriptions, build flags and update selection. bUpdate requests update/refit
 * of compatible existing structure, not arbitrary rebuild. Source/destination, input buffers and
 * scratch are separate operands; enforce build compatibility and dependencies.
 */
struct SIRRenderAccelerationBuild
{
	SIRSpan<const SIRRenderRayGeometry> geometries;
	uint32_t nBuildFlags;
	bool bUpdate;
};

/**
 * Required acceleration-structure storage plus separate build/update scratch capacities in bytes.
 * Use to allocate/reuse scratch through GRDG; native alignment and update eligibility still apply.
 * Storage cannot be reused until the relevant build/trace consumers complete.
 */
struct SIRRenderAccelerationBuildSizes
{
	uint64_t nAccelerationBytes;
	uint64_t nBuildScratchBytes;
	uint64_t nUpdateScratchBytes;
};

/**
 * Clone copies an existing structure; Compact copies to smaller queried storage where the build
 * permits it. E.g. build static BLAS, query compacted size, compact and retire original after GPU
 * completion. Not a raw memcpy operation.
 */
enum class SIRRenderAccelerationCopyMode : uint8_t
{
	Clone,
	Compact
};

// Group ordinal is local to the separately supplied pipeline.
/**
 * Pipeline-local shader group index plus borrowed per-record local data. Driver obtains shader
 * identifier/handle and constructs native aligned records; e.g. hit record includes material-local
 * constants. Must match group and local layout; local bytes alone are not a native shader record.
 */
struct SIRRenderShaderTableRecord
{
	uint32_t nGroupIndex;
	SIRRenderByteView localData; // Cooked per group; driver builds native records.
};

/**
 * Raygen record and miss/hit/callable record arrays for a separately supplied ray pipeline. Driver
 * packs/aligned native shader table regions and captures local data; record ordering matters for
 * ray/miss indices and instance shader-record offsets. Rebuild when incompatible pipeline changes.
 */
struct SIRRenderShaderTableDesc
{
	SIRRenderShaderTableRecord rayGeneration;
	SIRSpan<const SIRRenderShaderTableRecord> miss;
	SIRSpan<const SIRRenderShaderTableRecord> hit;
	SIRSpan<const SIRRenderShaderTableRecord> callable;
};

/**
 * Ray dispatch dimensions (width, height, depth), not compute workgroup counts. Example: one
 * ray-generation invocation per pixel. Shader table supplied separately; validate native dispatch
 * limits and ray pipeline compatibility.
 */
struct SIRRenderTraceRaysArguments
{
	uint32_t nWidth;
	uint32_t nHeight;
	uint32_t nDepth;
};

#define SIR_RHI_ASSERT_POD( Type ) \
	static_assert( \
		std::is_trivial<Type>::value && std::is_standard_layout<Type>::value && std::is_trivially_copyable<Type>::value && std::is_aggregate<Type>::value, \
		#Type " must be a POD aggregate" \
	)
static_assert(
	std::is_standard_layout<SIRRenderShadingRateSupport>::value && std::is_trivially_copyable<SIRRenderShadingRateSupport>::value &&
		std::is_aggregate<SIRRenderShadingRateSupport>::value,
	"SIRRenderShadingRateSupport must be a trivially copyable standard-layout aggregate"
);
static_assert(
	std::is_standard_layout<SIRRenderMeshPipelineDesc>::value && std::is_trivially_copyable<SIRRenderMeshPipelineDesc>::value &&
		std::is_aggregate<SIRRenderMeshPipelineDesc>::value,
	"SIRRenderMeshPipelineDesc must be a trivially copyable standard-layout aggregate"
);
SIR_RHI_ASSERT_POD( SIRRenderMeshLimits );
SIR_RHI_ASSERT_POD( SIRRenderRayTracingGroup );
SIR_RHI_ASSERT_POD( SIRRenderRayTriangles );
SIR_RHI_ASSERT_POD( SIRRenderRayAABBs );
SIR_RHI_ASSERT_POD( SIRRenderRayInstance );
SIR_RHI_ASSERT_POD( SIRRenderRayInstances );
SIR_RHI_ASSERT_POD( SIRRenderRayGeometryPayload );
SIR_RHI_ASSERT_POD( SIRRenderRayGeometry );
SIR_RHI_ASSERT_POD( SIRRenderRayTracingPipelineDesc );
SIR_RHI_ASSERT_POD( SIRRenderAccelerationStructureDesc );
SIR_RHI_ASSERT_POD( SIRRenderAccelerationBuild );
SIR_RHI_ASSERT_POD( SIRRenderAccelerationBuildSizes );
SIR_RHI_ASSERT_POD( SIRRenderShaderTableRecord );
SIR_RHI_ASSERT_POD( SIRRenderShaderTableDesc );
SIR_RHI_ASSERT_POD( SIRRenderTraceRaysArguments );
#undef SIR_RHI_ASSERT_POD

#endif // __SIR_ADVANCED_RENDER_TYPES_H__
