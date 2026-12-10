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

#ifndef __SIRENGINE_SIRMATERIALIR_H__
#define __SIRENGINE_SIRMATERIALIR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Renderer/Shaders/SIRShaderContracts.h>
#include <Renderer/Shaders/SIRShaderMaterial.h>
#include <Tools/ShaderCooker/Frontend/SIRShaderFrontend.h>

constexpr uint32_t SIR_MATERIAL_IR_MAX_NODES = 64;
constexpr uint32_t SIR_MATERIAL_IR_MAX_SWITCHES = 8;
constexpr uint32_t SIR_MATERIAL_IR_MAX_PASSES = 16;
constexpr uint32_t SIR_MATERIAL_IR_MAX_BINDINGS = 32;
constexpr uint16_t SIR_MATERIAL_IR_NO_INPUT = UINT16_MAX;

enum class SIRMaterialIRType : uint8_t {
	Float = 1,
	Float2 = 2,
	Float3 = 3,
	Float4 = 4,
	Bool = 5,
	Texture2D = 6,
	Sampler = 7
};

enum class SIRMaterialIROp : uint8_t {
	Constant = 1,
	Parameter = 2,
	Add = 3,
	Multiply = 4,
	Sample2D = 5,
	Select = 6,
	StaticSwitch = 7,
	Output = 8
};

// Topologically ordered operands; indices always refer to earlier nodes.
// Dynamic parameters never expand the static permutation domain.
struct SIRMaterialIRNode
{
	SIRMaterialIROp eOp;
	SIRMaterialIRType eType;
	uint16_t iA;
	uint16_t iB;
	uint16_t iC;
	uint16_t nParameter;
	uint32_t nSwitchBit;
	uint64_t nValueHash;
};
struct SIRMaterialIRSwitch
{
	uint32_t nBit;
	uint32_t nRequires;
	uint32_t nExcludes;
	uint64_t nRequiredFeatures;
	bool bDynamic;
};
struct SIRMaterialIRPass
{
	sirShaderPass_t ePass;
	uint16_t iOutput;
	uint16_t nStageMask;
	uint64_t nRequiredFeatures;
};
struct SIRMaterialIRGraph
{
	uint64_t nAssetId;
	uint64_t nSourceHash;
	const SIRMaterialIRNode *pNodes;
	uint32_t nNodeCount;
	const SIRMaterialIRSwitch *pSwitches;
	uint32_t nSwitchCount;
	const SIRMaterialIRPass *pPasses;
	uint32_t nPassCount;
	const uint8_t *pEncodedBindings;
	uint32_t nBindingCount;
};
struct SIRMaterialIRCompileOptions
{
	uint64_t nAvailableFeatures;
	bool bGenerateUberFallback;
};
struct SIRMaterialShaderMapEntry
{
	sirShaderPass_t ePass;
	uint32_t nStageMask;
	uint32_t nPermutationMask;
	uint64_t nRequiredFeatures;
	uint64_t nCodeHash;
	uint64_t nReflectionSignature;
	bool bUberFallback;
};
// Caller-supplied bounded output. A capacity failure reports the full count
// without modifying the output entry array.
struct SIRMaterialIRCompileOutput
{
	SIRMaterialShaderMapEntry *pEntries;
	uint32_t nCapacity;
	uint32_t nRequiredCount;
	uint32_t nProducedCount;
};
// Offline, allocation-free compiler planning; DXC and platform-specific
// emission are separate owners. Shader-map entries are sorted by pass and
// permutation. Static switches unused by a stage share its code hash.
SIRShaderCookResult sirMaterialIRCompile( const SIRMaterialIRGraph& graph, const SIRMaterialIRCompileOptions& options,
                                            SIRMaterialIRCompileOutput *pOutput ) noexcept;

// Offline bridge from a validated shader-map entry to the portable pipeline
// recipe consumed by renderer shader caching. No physical device state.
struct SIRMaterialIRPipelineSettings
{
	uint64_t nPackageManifestHash;
	uint64_t nRenderStateHash;
	uint64_t nColorFormatsHash;
	sirGraphicsFormat_t eDepthFormat;
	uint32_t nSampleCount;
	bool bAlphaMasked;
	bool bDoubleSided;
	bool bWritesVelocity;
};
SIRShaderCookResult sirMaterialIRBuildPipelineRecipe( const SIRMaterialIRGraph& graph, const SIRMaterialShaderMapEntry& entry,
                                                        const SIRMaterialIRPipelineSettings& settings,
                                                        SIRShaderPipelineRecipe *pRecipe ) noexcept;

// Offline projection into the existing material-pass wire record. The
// serializer remains the authoritative owner of the byte format and hash.
struct SIRMaterialIRCookedPassSettings
{
	SIRMaterialIRPipelineSettings pipeline;
	uint32_t iShaderDependency;
	uint32_t nDependencyCount;
};
SIRShaderCookResult sirMaterialIRBuildCookedPass( const SIRMaterialIRGraph& graph, const SIRMaterialShaderMapEntry& entry,
                                                    const SIRMaterialIRCookedPassSettings& settings,
                                                    SIRShaderMaterialPassRecord *pPass ) noexcept;

#endif // __SIRENGINE_SIRMATERIALIR_H__
