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

#include <Tools/ShaderCooker/MaterialIR/SIRMaterialIR.h>

#include <stdio.h>
#include <stdlib.h>

#define REQUIRE( condition )                                                                                                               \
	do {                                                                                                                                   \
		if ( !( condition ) ) {                                                                                                            \
			fprintf( stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition );                                                              \
			abort();                                                                                                                       \
		}                                                                                                                                  \
	} while ( false )

static SIRMaterialIRNode makeNode( SIRMaterialIROp eOp, SIRMaterialIRType eType, uint16_t iA = SIR_MATERIAL_IR_NO_INPUT,
                                     uint16_t iB = SIR_MATERIAL_IR_NO_INPUT ) noexcept
{
	SIRMaterialIRNode node = {};
	node.eOp = eOp;
	node.eType = eType;
	node.iA = iA;
	node.iB = iB;
	node.iC = SIR_MATERIAL_IR_NO_INPUT;
	return node;
}

static void testDeterministicMaps( void ) noexcept
{
	SIRMaterialIRNode szNodes[5] = {};
	szNodes[0] = makeNode( SIRMaterialIROp::Constant, SIRMaterialIRType::Float4 );
	szNodes[1] = makeNode( SIRMaterialIROp::Constant, SIRMaterialIRType::Float4 );
	szNodes[2] = makeNode( SIRMaterialIROp::StaticSwitch, SIRMaterialIRType::Float4, 0, 1 );
	szNodes[2].nSwitchBit = 1;
	szNodes[3] = makeNode( SIRMaterialIROp::Output, SIRMaterialIRType::Float4, 2 );
	szNodes[4] = makeNode( SIRMaterialIROp::Output, SIRMaterialIRType::Float4, 0 );
	SIRMaterialIRSwitch szSwitches[2] = {};
	szSwitches[0].nBit = 1;
	szSwitches[1].nBit = 2;
	szSwitches[1].nRequires = 1;
	SIRMaterialIRPass szPasses[2] = {};
	szPasses[0] = { ShaderPassColor, 3, SIR_GRAPHICS_STAGE_VERTEX | SIR_GRAPHICS_STAGE_FRAGMENT, SIR_GRAPHICS_FEATURE_GRAPHICS };
	szPasses[1] = { ShaderPassDepth, 4, SIR_GRAPHICS_STAGE_VERTEX, SIR_GRAPHICS_FEATURE_GRAPHICS };
	SIRMaterialIRGraph graph = {};
	graph.nAssetId = 17;
	graph.nSourceHash = 95;
	graph.pNodes = szNodes;
	graph.nNodeCount = 5;
	graph.pSwitches = szSwitches;
	graph.nSwitchCount = 2;
	graph.pPasses = szPasses;
	graph.nPassCount = 2;
	SIRMaterialIRCompileOptions options = { SIR_GRAPHICS_FEATURE_GRAPHICS, true };
	SIRMaterialShaderMapEntry szEntries[16] = {};
	SIRMaterialIRCompileOutput output = { szEntries, 5, 0, 0 };
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::CapacityExceeded );
	REQUIRE( output.nRequiredCount == 8 );
	REQUIRE( output.nProducedCount == 0 && szEntries[0].nCodeHash == 0 );
	output.nCapacity = 16;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( output.nProducedCount == 8 );
	REQUIRE( szEntries[0].nPermutationMask == 0 );
	REQUIRE( szEntries[1].nPermutationMask == 1 );
	REQUIRE( szEntries[2].nPermutationMask == 3 );
	REQUIRE( szEntries[3].bUberFallback && szEntries[3].nPermutationMask == UINT32_MAX );
	REQUIRE( szEntries[4].ePass == ShaderPassDepth && szEntries[7].bUberFallback );
	REQUIRE( szEntries[0].nCodeHash != szEntries[1].nCodeHash );
	REQUIRE( szEntries[4].nCodeHash == szEntries[5].nCodeHash && szEntries[4].nCodeHash == szEntries[6].nCodeHash );
	const uint64_t nFirstHash = szEntries[0].nCodeHash;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( szEntries[0].nCodeHash == nFirstHash );
	// SIRNode orders and pass hashes remain fixed when switch metadata order differs.
	SIRMaterialIRSwitch temp = szSwitches[0];
	szSwitches[0] = szSwitches[1];
	szSwitches[1] = temp;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( szEntries[0].nCodeHash == nFirstHash );
	output.nCapacity = 1;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::CapacityExceeded );
	REQUIRE( output.nRequiredCount == 8 && output.nProducedCount == 0 );
	REQUIRE( szEntries[0].nCodeHash == nFirstHash );
}

static void testInvalidGraphs( void ) noexcept
{
	SIRMaterialIRNode szNodes[3] = {};
	szNodes[0] = makeNode( SIRMaterialIROp::Constant, SIRMaterialIRType::Float3 );
	szNodes[1] = makeNode( SIRMaterialIROp::Constant, SIRMaterialIRType::Float4 );
	szNodes[2] = makeNode( SIRMaterialIROp::Add, SIRMaterialIRType::Float4, 0, 1 );
	SIRMaterialIRPass pass = { ShaderPassColor, 2, SIR_GRAPHICS_STAGE_FRAGMENT, SIR_GRAPHICS_FEATURE_GRAPHICS };
	SIRMaterialIRGraph graph = {};
	graph.nAssetId = 7;
	graph.nSourceHash = 11;
	graph.pNodes = szNodes;
	graph.nNodeCount = 3;
	graph.pPasses = &pass;
	graph.nPassCount = 1;
	SIRMaterialShaderMapEntry szEntries[8] = {};
	SIRMaterialIRCompileOutput output = { szEntries, 8, 0, 0 };
	const SIRMaterialIRCompileOptions options = { SIR_GRAPHICS_FEATURE_GRAPHICS, false };
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	szNodes[2] = makeNode( SIRMaterialIROp::Output, SIRMaterialIRType::Float4, 2 );
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	szNodes[2] = makeNode( SIRMaterialIROp::Output, SIRMaterialIRType::Float4, 1 );
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
	pass.nRequiredFeatures = 0;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	pass.nRequiredFeatures = SIR_GRAPHICS_FEATURE_GRAPHICS;
	pass.nStageMask = SIR_GRAPHICS_STAGE_VERTEX | SIR_GRAPHICS_STAGE_GEOMETRY | SIR_GRAPHICS_STAGE_FRAGMENT;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	pass.nRequiredFeatures |= SIR_GRAPHICS_FEATURE_GEOMETRY_SHADER;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Unsupported );
	const SIRMaterialIRCompileOptions withGeometry = { SIR_GRAPHICS_FEATURE_GRAPHICS | SIR_GRAPHICS_FEATURE_GEOMETRY_SHADER, false };
	REQUIRE( sirMaterialIRCompile( graph, withGeometry, &output ) == SIRShaderCookResult::Ok );
	pass.nStageMask = SIR_GRAPHICS_STAGE_VERTEX | SIR_GRAPHICS_STAGE_TESS_CONTROL | SIR_GRAPHICS_STAGE_TESS_EVALUATION;
	pass.nRequiredFeatures = SIR_GRAPHICS_FEATURE_GRAPHICS;
	REQUIRE( sirMaterialIRCompile( graph, withGeometry, &output ) == SIRShaderCookResult::InvalidArgument );
	pass.nRequiredFeatures |= SIR_GRAPHICS_FEATURE_TESSELLATION;
	const SIRMaterialIRCompileOptions withTessellation = { SIR_GRAPHICS_FEATURE_GRAPHICS | SIR_GRAPHICS_FEATURE_TESSELLATION, false };
	REQUIRE( sirMaterialIRCompile( graph, withTessellation, &output ) == SIRShaderCookResult::Ok );
	pass.nStageMask = SIR_GRAPHICS_STAGE_MESH | SIR_GRAPHICS_STAGE_FRAGMENT;
	pass.nRequiredFeatures = SIR_GRAPHICS_FEATURE_GRAPHICS;
	REQUIRE( sirMaterialIRCompile( graph, withGeometry, &output ) == SIRShaderCookResult::InvalidArgument );
	pass.nRequiredFeatures |= SIR_GRAPHICS_FEATURE_MESH_SHADER;
	const SIRMaterialIRCompileOptions withMesh = { SIR_GRAPHICS_FEATURE_GRAPHICS | SIR_GRAPHICS_FEATURE_MESH_SHADER, false };
	REQUIRE( sirMaterialIRCompile( graph, withMesh, &output ) == SIRShaderCookResult::Ok );
	pass.ePass = ShaderPassCompute;
	pass.nStageMask = SIR_GRAPHICS_STAGE_COMPUTE;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	pass.nRequiredFeatures = SIR_GRAPHICS_FEATURE_COMPUTE;
	const SIRMaterialIRCompileOptions withCompute = { SIR_GRAPHICS_FEATURE_COMPUTE, false };
	REQUIRE( sirMaterialIRCompile( graph, withCompute, &output ) == SIRShaderCookResult::Ok );
	pass.ePass = ShaderPassColor;
	pass.nStageMask = SIR_GRAPHICS_STAGE_FRAGMENT;
	pass.nRequiredFeatures = SIR_GRAPHICS_FEATURE_GRAPHICS;
	pass.nStageMask |= SIR_GRAPHICS_STAGE_COMPUTE;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	pass.nStageMask = SIR_GRAPHICS_STAGE_FRAGMENT;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
	SIRMaterialIRPass second = pass;
	second.ePass = ShaderPassColor;
	SIRMaterialIRPass szPasses[2] = { pass, second };
	graph.pPasses = szPasses;
	graph.nPassCount = 2;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	graph.nPassCount = 1;
	graph.pPasses = &pass;
	SIRMaterialIRCompileOptions unsupported = { 0, false };
	REQUIRE( sirMaterialIRCompile( graph, unsupported, &output ) == SIRShaderCookResult::Unsupported );
	REQUIRE( output.nProducedCount == 0 && output.nRequiredCount == 0 );
	graph.nNodeCount = SIR_MATERIAL_IR_MAX_NODES + 1;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	graph.nNodeCount = 3;
	graph.pNodes = nullptr;
	output.nRequiredCount = 99;
	output.nProducedCount = 99;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	REQUIRE( output.nRequiredCount == 0 && output.nProducedCount == 0 );
}

static void testStaticDynamicSeparation( void ) noexcept
{
	SIRMaterialIRNode szNodes[3] = {};
	szNodes[0] = makeNode( SIRMaterialIROp::Constant, SIRMaterialIRType::Float4 );
	szNodes[1] = makeNode( SIRMaterialIROp::StaticSwitch, SIRMaterialIRType::Float4, 0, 0 );
	szNodes[1].nSwitchBit = 1;
	szNodes[2] = makeNode( SIRMaterialIROp::Output, SIRMaterialIRType::Float4, 1 );
	SIRMaterialIRSwitch choice = {};
	choice.nBit = 1;
	choice.bDynamic = true;
	SIRMaterialIRPass pass = { ShaderPassColor, 2, SIR_GRAPHICS_STAGE_VERTEX, SIR_GRAPHICS_FEATURE_GRAPHICS };
	SIRMaterialIRGraph graph = {};
	graph.nAssetId = 5;
	graph.nSourceHash = 10;
	graph.pNodes = szNodes;
	graph.nNodeCount = 3;
	graph.pSwitches = &choice;
	graph.nSwitchCount = 1;
	graph.pPasses = &pass;
	graph.nPassCount = 1;
	SIRMaterialShaderMapEntry szEntries[2] = {};
	SIRMaterialIRCompileOutput output = { szEntries, 2, 0, 0 };
	SIRMaterialIRCompileOptions options = { SIR_GRAPHICS_FEATURE_GRAPHICS, false };
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	choice.bDynamic = false;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
	szNodes[1].iC = 0;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	szNodes[1].iC = SIR_MATERIAL_IR_NO_INPUT;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( output.nProducedCount == 2 );
	choice.nRequires = 2;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	choice.nRequires = 0;
	choice.nExcludes = 1;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( output.nProducedCount == 1 );
}

static void testSampleOperandValidation( void ) noexcept
{
	SIRMaterialIRNode szNodes[4] = {};
	szNodes[0] = makeNode( SIRMaterialIROp::Constant, SIRMaterialIRType::Texture2D );
	szNodes[1] = makeNode( SIRMaterialIROp::Constant, SIRMaterialIRType::Float2 );
	szNodes[2] = makeNode( SIRMaterialIROp::Sample2D, SIRMaterialIRType::Float4, 0, 1 );
	szNodes[3] = makeNode( SIRMaterialIROp::Output, SIRMaterialIRType::Float4, 2 );
	SIRMaterialIRPass pass = { ShaderPassColor, 3, SIR_GRAPHICS_STAGE_FRAGMENT, SIR_GRAPHICS_FEATURE_GRAPHICS };
	SIRMaterialIRGraph graph = {};
	graph.nAssetId = 19;
	graph.nSourceHash = 101;
	graph.pNodes = szNodes;
	graph.nNodeCount = 4;
	graph.pPasses = &pass;
	graph.nPassCount = 1;
	SIRMaterialShaderMapEntry szEntries[2] = {};
	SIRMaterialIRCompileOutput output = { szEntries, 2, 0, 0 };
	const SIRMaterialIRCompileOptions options = { SIR_GRAPHICS_FEATURE_GRAPHICS, false };
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
	szNodes[2].iC = 0;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	szNodes[2].iC = SIR_MATERIAL_IR_NO_INPUT;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
}

static void testReflectionBindingValidation( void ) noexcept
{
	SIRMaterialIRNode szNodes[2] = {};
	szNodes[0] = makeNode( SIRMaterialIROp::Constant, SIRMaterialIRType::Float4 );
	szNodes[1] = makeNode( SIRMaterialIROp::Output, SIRMaterialIRType::Float4, 0 );
	SIRMaterialIRPass pass = { ShaderPassColor, 1, SIR_GRAPHICS_STAGE_FRAGMENT, SIR_GRAPHICS_FEATURE_GRAPHICS };
	uint8_t szBindings[2 * SIR_SHADER_PACKAGE_BINDING_BYTES] = {};
	szBindings[4] = SIR_GRAPHICS_BINDING_SAMPLED_TEXTURE;
	szBindings[8] = ShaderBindingMaterial;
	szBindings[9] = SIR_GRAPHICS_STAGE_FRAGMENT;
	szBindings[12] = 1;
	szBindings[16] = 0x42;
	szBindings[24 + 2] = 1;
	szBindings[24 + 4] = SIR_GRAPHICS_BINDING_SAMPLER;
	szBindings[24 + 8] = ShaderBindingMaterial;
	szBindings[24 + 9] = SIR_GRAPHICS_STAGE_FRAGMENT;
	szBindings[24 + 12] = 1;
	szBindings[24 + 16] = 0x43;
	SIRMaterialIRGraph graph = {};
	graph.nAssetId = 47;
	graph.nSourceHash = 71;
	graph.pNodes = szNodes;
	graph.nNodeCount = 2;
	graph.pPasses = &pass;
	graph.nPassCount = 1;
	graph.pEncodedBindings = szBindings;
	graph.nBindingCount = 2;
	SIRMaterialShaderMapEntry entry = {};
	SIRMaterialIRCompileOutput output = { &entry, 1, 0, 0 };
	SIRMaterialIRCompileOptions options = { SIR_GRAPHICS_FEATURE_GRAPHICS, false };
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( output.nRequiredCount == 1 && output.nProducedCount == 1 );
	const uint64_t nFirstSignature = entry.nReflectionSignature;
	szBindings[24 + 16] = 0x44;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( entry.nReflectionSignature != nFirstSignature );
	szBindings[24 + 16] = 0x43;
	szBindings[24 + 2] = 0;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	szBindings[24 + 2] = 1;
	szBindings[2] = 2;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	szBindings[2] = 0;
	szBindings[4] = SIR_GRAPHICS_BINDING_SAMPLER + 1;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	szBindings[4] = SIR_GRAPHICS_BINDING_SAMPLED_TEXTURE;
	szBindings[8] = ShaderBindingDraw + 1;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	szBindings[8] = ShaderBindingMaterial;
	szBindings[9] = SIR_GRAPHICS_STAGE_VERTEX;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	szBindings[9] = SIR_GRAPHICS_STAGE_FRAGMENT;
	szBindings[12] = 0;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	szBindings[12] = 1;
	szBindings[14] = 1;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	szBindings[14] = 0;
	szBindings[16] = 0;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	szBindings[16] = 0x42;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( entry.nReflectionSignature == nFirstSignature );
}

static void testStageTopology( void ) noexcept
{
	SIRMaterialIRNode szNodes[2] = {};
	szNodes[0] = makeNode( SIRMaterialIROp::Constant, SIRMaterialIRType::Float4 );
	szNodes[1] = makeNode( SIRMaterialIROp::Output, SIRMaterialIRType::Float4, 0 );
	SIRMaterialIRPass pass = { ShaderPassColor, 1, SIR_GRAPHICS_STAGE_VERTEX, SIR_GRAPHICS_FEATURE_GRAPHICS };
	SIRMaterialIRGraph graph = {};
	graph.nAssetId = 42;
	graph.nSourceHash = 98;
	graph.pNodes = szNodes;
	graph.nNodeCount = 2;
	graph.pPasses = &pass;
	graph.nPassCount = 1;
	SIRMaterialShaderMapEntry szEntries[1] = {};
	SIRMaterialIRCompileOutput output = { szEntries, 1, 0, 0 };
	const SIRMaterialIRCompileOptions options = { SIR_GRAPHICS_FEATURE_GRAPHICS | SIR_GRAPHICS_FEATURE_MESH_SHADER |
	                                                    SIR_GRAPHICS_FEATURE_TESSELLATION | SIR_GRAPHICS_FEATURE_GEOMETRY_SHADER,
	                                                false };
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
	pass.nRequiredFeatures |= SIR_GRAPHICS_FEATURE_MESH_SHADER;
	pass.nStageMask = SIR_GRAPHICS_STAGE_TASK;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	pass.nStageMask = SIR_GRAPHICS_STAGE_MESH | SIR_GRAPHICS_STAGE_TASK;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
	pass.nStageMask |= SIR_GRAPHICS_STAGE_VERTEX;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	pass.nRequiredFeatures = SIR_GRAPHICS_FEATURE_GRAPHICS | SIR_GRAPHICS_FEATURE_TESSELLATION;
	pass.nStageMask = SIR_GRAPHICS_STAGE_VERTEX | SIR_GRAPHICS_STAGE_TESS_CONTROL;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	pass.nStageMask = SIR_GRAPHICS_STAGE_TESS_CONTROL | SIR_GRAPHICS_STAGE_TESS_EVALUATION;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	pass.nStageMask |= SIR_GRAPHICS_STAGE_VERTEX;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
	pass.nRequiredFeatures = SIR_GRAPHICS_FEATURE_GRAPHICS | SIR_GRAPHICS_FEATURE_GEOMETRY_SHADER;
	pass.nStageMask = SIR_GRAPHICS_STAGE_GEOMETRY;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::InvalidArgument );
	pass.nStageMask |= SIR_GRAPHICS_STAGE_VERTEX;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
}

static void testPortablePipelineRecipes( void ) noexcept
{
	SIRMaterialIRNode szNodes[4] = {};
	szNodes[0] = makeNode( SIRMaterialIROp::Constant, SIRMaterialIRType::Float4 );
	szNodes[1] = makeNode( SIRMaterialIROp::Constant, SIRMaterialIRType::Float4 );
	szNodes[2] = makeNode( SIRMaterialIROp::StaticSwitch, SIRMaterialIRType::Float4, 0, 1 );
	szNodes[2].nSwitchBit = 1;
	szNodes[3] = makeNode( SIRMaterialIROp::Output, SIRMaterialIRType::Float4, 2 );
	SIRMaterialIRSwitch choice = {};
	choice.nBit = 1;
	SIRMaterialIRPass pass = { ShaderPassColor, 3, SIR_GRAPHICS_STAGE_FRAGMENT, SIR_GRAPHICS_FEATURE_GRAPHICS };
	SIRMaterialIRGraph graph = {};
	graph.nAssetId = 811;
	graph.nSourceHash = 33;
	graph.pNodes = szNodes;
	graph.nNodeCount = 4;
	graph.pSwitches = &choice;
	graph.nSwitchCount = 1;
	graph.pPasses = &pass;
	graph.nPassCount = 1;
	SIRMaterialShaderMapEntry szEntries[3] = {};
	SIRMaterialIRCompileOptions options = { SIR_GRAPHICS_FEATURE_GRAPHICS, true };
	SIRMaterialIRCompileOutput output = { szEntries, 3, 0, 0 };
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( output.nProducedCount == 3 );
	SIRMaterialIRPipelineSettings settings = {};
	settings.nPackageManifestHash = 0x102;
	settings.nRenderStateHash = 0x18;
	settings.nColorFormatsHash = 0x38;
	settings.nSampleCount = 4;
	settings.bAlphaMasked = true;
	SIRShaderPipelineRecipe recipe = {};
	for ( uint32_t iEntry = 0; iEntry < output.nProducedCount; ++iEntry ) {
		REQUIRE( sirMaterialIRBuildPipelineRecipe( graph, szEntries[iEntry], settings, &recipe ) == SIRShaderCookResult::Ok );
		REQUIRE( recipe.pass.ePass == ShaderPassColor );
		REQUIRE( recipe.pass.nBindingSignature == szEntries[iEntry].nReflectionSignature );
		REQUIRE( recipe.nAssetId == 811 && recipe.nSourceRevision == 33 && recipe.nPackageSchema == SIR_SHADER_PACKAGE_SCHEMA );
		REQUIRE( recipe.nPermutationKey == szEntries[iEntry].nPermutationMask );
		REQUIRE( recipe.pass.nSampleCount == 4 && recipe.pass.bAlphaMasked );
	}
	SIRMaterialShaderMapEntry broken = szEntries[0];
	broken.nCodeHash ^= 1;
	recipe.nPackageSchema = 93;
	REQUIRE( sirMaterialIRBuildPipelineRecipe( graph, broken, settings, &recipe ) == SIRShaderCookResult::InvalidArgument );
	REQUIRE( recipe.nPackageSchema == 93 );
	broken = szEntries[0];
	broken.nStageMask = SIR_GRAPHICS_STAGE_VERTEX;
	REQUIRE( sirMaterialIRBuildPipelineRecipe( graph, broken, settings, &recipe ) == SIRShaderCookResult::InvalidArgument );
	broken = szEntries[0];
	broken.nReflectionSignature ^= 1;
	REQUIRE( sirMaterialIRBuildPipelineRecipe( graph, broken, settings, &recipe ) == SIRShaderCookResult::InvalidArgument );
	broken = szEntries[0];
	broken.nPermutationMask = 3;
	REQUIRE( sirMaterialIRBuildPipelineRecipe( graph, broken, settings, &recipe ) == SIRShaderCookResult::InvalidArgument );
	broken = szEntries[2];
	broken.bUberFallback = false;
	REQUIRE( sirMaterialIRBuildPipelineRecipe( graph, broken, settings, &recipe ) == SIRShaderCookResult::InvalidArgument );
	settings.nSampleCount = 3;
	REQUIRE( sirMaterialIRBuildPipelineRecipe( graph, szEntries[0], settings, &recipe ) == SIRShaderCookResult::InvalidArgument );
	settings.nSampleCount = 1;
	settings.nPackageManifestHash = 0;
	REQUIRE( sirMaterialIRBuildPipelineRecipe( graph, szEntries[0], settings, &recipe ) == SIRShaderCookResult::InvalidArgument );
	settings.nPackageManifestHash = 0x102;
	REQUIRE( sirMaterialIRBuildPipelineRecipe( graph, szEntries[0], settings, nullptr ) == SIRShaderCookResult::InvalidArgument );
	choice.nRequiredFeatures = SIR_GRAPHICS_FEATURE_GEOMETRY_SHADER;
	options.nAvailableFeatures |= SIR_GRAPHICS_FEATURE_GEOMETRY_SHADER;
	REQUIRE( sirMaterialIRCompile( graph, options, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( ( szEntries[1].nRequiredFeatures & SIR_GRAPHICS_FEATURE_GEOMETRY_SHADER ) != 0 );
	REQUIRE( sirMaterialIRBuildPipelineRecipe( graph, szEntries[1], settings, &recipe ) == SIRShaderCookResult::Ok );
	broken = szEntries[1];
	broken.nRequiredFeatures = SIR_GRAPHICS_FEATURE_GRAPHICS;
	REQUIRE( sirMaterialIRBuildPipelineRecipe( graph, broken, settings, &recipe ) == SIRShaderCookResult::InvalidArgument );
}

static void testCookedMaterialPassProjection( void ) noexcept
{
	SIRMaterialIRNode szNodes[2] = {};
	szNodes[0] = makeNode( SIRMaterialIROp::Constant, SIRMaterialIRType::Float4 );
	szNodes[1] = makeNode( SIRMaterialIROp::Output, SIRMaterialIRType::Float4, 0 );
	SIRMaterialIRPass pass = { ShaderPassColor, 1, SIR_GRAPHICS_STAGE_FRAGMENT, SIR_GRAPHICS_FEATURE_GRAPHICS };
	SIRMaterialIRGraph graph = {};
	graph.nAssetId = 916;
	graph.nSourceHash = 213;
	graph.pNodes = szNodes;
	graph.nNodeCount = 2;
	graph.pPasses = &pass;
	graph.nPassCount = 1;
	SIRMaterialShaderMapEntry szEntries[2] = {};
	SIRMaterialIRCompileOutput compiled = { szEntries, 2, 0, 0 };
	const SIRMaterialIRCompileOptions options = { SIR_GRAPHICS_FEATURE_GRAPHICS, true };
	REQUIRE( sirMaterialIRCompile( graph, options, &compiled ) == SIRShaderCookResult::Ok );
	REQUIRE( compiled.nProducedCount == 2 );
	SIRMaterialIRCookedPassSettings settings = {};
	settings.pipeline.nPackageManifestHash = 0x45;
	settings.pipeline.nRenderStateHash = 0x1234;
	settings.pipeline.nSampleCount = 1;
	settings.nDependencyCount = 4;
	settings.iShaderDependency = 2;
	SIRShaderMaterialPassRecord cooked = {};
	for ( uint32_t iEntry = 0; iEntry < compiled.nProducedCount; ++iEntry ) {
		REQUIRE( sirMaterialIRBuildCookedPass( graph, szEntries[iEntry], settings, &cooked ) == SIRShaderCookResult::Ok );
		REQUIRE( cooked.nPass == ( uint32_t )ShaderPassColor );
		REQUIRE( cooked.iShaderDependency == 2 );
		REQUIRE( cooked.nRequiredFeatures == SIR_GRAPHICS_FEATURE_GRAPHICS );
		REQUIRE( cooked.nPermutationKey == szEntries[iEntry].nPermutationMask );
		REQUIRE( cooked.nRenderStateHash == 0x1234 );
	}
	cooked.nPass = 0xabcd;
	settings.iShaderDependency = settings.nDependencyCount;
	REQUIRE( sirMaterialIRBuildCookedPass( graph, szEntries[0], settings, &cooked ) == SIRShaderCookResult::InvalidArgument );
	REQUIRE( cooked.nPass == 0xabcd );
	settings.iShaderDependency = 1;
	settings.nDependencyCount = SIR_SHADER_MATERIAL_MAX_DEPENDENCIES + 1;
	REQUIRE( sirMaterialIRBuildCookedPass( graph, szEntries[0], settings, &cooked ) == SIRShaderCookResult::InvalidArgument );
	settings.nDependencyCount = 0;
	REQUIRE( sirMaterialIRBuildCookedPass( graph, szEntries[0], settings, &cooked ) == SIRShaderCookResult::InvalidArgument );
	settings.nDependencyCount = 4;
	SIRMaterialShaderMapEntry invalid = szEntries[0];
	invalid.nRequiredFeatures |= SIR_GRAPHICS_FEATURE_FIXED_FUNCTION;
	REQUIRE( sirMaterialIRBuildCookedPass( graph, invalid, settings, &cooked ) == SIRShaderCookResult::InvalidArgument );
	invalid = szEntries[0];
	invalid.nRequiredFeatures |= ( SIR_GRAPHICS_FEATURE_PRESENT << 1 );
	REQUIRE( sirMaterialIRBuildCookedPass( graph, invalid, settings, &cooked ) == SIRShaderCookResult::InvalidArgument );
	invalid = szEntries[0];
	invalid.nCodeHash ^= 1;
	REQUIRE( sirMaterialIRBuildCookedPass( graph, invalid, settings, &cooked ) == SIRShaderCookResult::InvalidArgument );
	settings.pipeline.nPackageManifestHash = 0;
	REQUIRE( sirMaterialIRBuildCookedPass( graph, szEntries[0], settings, &cooked ) == SIRShaderCookResult::InvalidArgument );
	settings.pipeline.nPackageManifestHash = 0x45;
	REQUIRE( sirMaterialIRBuildCookedPass( graph, szEntries[0], settings, nullptr ) == SIRShaderCookResult::InvalidArgument );
	REQUIRE( cooked.nPass == 0xabcd );
}

int main( void )
{
	testDeterministicMaps();
	testInvalidGraphs();
	testStaticDynamicSeparation();
	testSampleOperandValidation();
	testReflectionBindingValidation();
	testStageTopology();
	testPortablePipelineRecipes();
	testCookedMaterialPassProjection();
	return 0;
}
