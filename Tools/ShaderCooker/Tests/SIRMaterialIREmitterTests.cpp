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

#include <Tools/ShaderCooker/MaterialIR/SIRMaterialIREmitter.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE( condition )                                                                                                               \
	do {                                                                                                                                   \
		if ( !( condition ) ) {                                                                                                            \
			fprintf( stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition );                                                              \
			abort();                                                                                                                       \
		}                                                                                                                                  \
	} while ( false )

static SIRMaterialIRNode makeNode( SIRMaterialIROp eOp, SIRMaterialIRType eType, uint16_t iA, uint16_t iB ) noexcept
{
	SIRMaterialIRNode node = {};
	node.eOp = eOp;
	node.eType = eType;
	node.iA = iA;
	node.iB = iB;
	node.iC = SIR_MATERIAL_IR_NO_INPUT;
	return node;
}

static void testStaticSwitchPruningAndBounds( void ) noexcept
{
	SIRMaterialIRNode szNodes[5] = {};
	szNodes[0] = makeNode( SIRMaterialIROp::Parameter, SIRMaterialIRType::Float4, SIR_MATERIAL_IR_NO_INPUT, SIR_MATERIAL_IR_NO_INPUT );
	szNodes[1] = makeNode( SIRMaterialIROp::Parameter, SIRMaterialIRType::Float4, SIR_MATERIAL_IR_NO_INPUT, SIR_MATERIAL_IR_NO_INPUT );
	szNodes[2] = makeNode( SIRMaterialIROp::StaticSwitch, SIRMaterialIRType::Float4, 0, 1 );
	szNodes[2].nSwitchBit = 1;
	szNodes[3] = makeNode( SIRMaterialIROp::Output, SIRMaterialIRType::Float4, 2, SIR_MATERIAL_IR_NO_INPUT );
	szNodes[4] = makeNode( SIRMaterialIROp::Parameter, SIRMaterialIRType::Float4, SIR_MATERIAL_IR_NO_INPUT, SIR_MATERIAL_IR_NO_INPUT );
	SIRMaterialIRSwitch choice = {};
	choice.nBit = 1;
	SIRMaterialIRPass pass = { ShaderPassColor, 3, SIR_GRAPHICS_STAGE_FRAGMENT, SIR_GRAPHICS_FEATURE_GRAPHICS };
	SIRMaterialIRGraph graph = {};
	graph.nAssetId = 71;
	graph.nSourceHash = 45;
	graph.pNodes = szNodes;
	graph.nNodeCount = 5;
	graph.pSwitches = &choice;
	graph.nSwitchCount = 1;
	graph.pPasses = &pass;
	graph.nPassCount = 1;
	const char *szSymbols[5] = { "ColorA", "ColorB", nullptr, nullptr, nullptr };
	SIRMaterialIREmitRequest request = { &graph, szSymbols, 5, 0, SIR_GRAPHICS_FEATURE_GRAPHICS, ShaderPassColor, nullptr };
	char szText[1024] = {};
	SIRMaterialIREmitOutput output = { szText, sizeof( szText ), 0 };
	REQUIRE( sirMaterialIREmitHLSL( request, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( strstr( szText, "float4 sirEvaluateMaterialPass1( void )" ) != nullptr );
	REQUIRE( strstr( szText, "ColorB" ) != nullptr );
	REQUIRE( strstr( szText, "ColorA" ) == nullptr );
	REQUIRE( strstr( szText, "sirValue2 = sirValue1" ) != nullptr );
	const uint32_t nRequired = output.nRequiredBytes;
	output.nCapacity = 1;
	szText[0] = '!';
	REQUIRE( sirMaterialIREmitHLSL( request, &output ) == SIRShaderCookResult::CapacityExceeded );
	REQUIRE( output.nRequiredBytes == nRequired && szText[0] == '!' );
	output.nCapacity = sizeof( szText );
	request.nPermutationMask = 1;
	REQUIRE( sirMaterialIREmitHLSL( request, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( strstr( szText, "ColorA" ) != nullptr );
	REQUIRE( strstr( szText, "ColorB" ) == nullptr );
	request.nPermutationMask = 2;
	REQUIRE( sirMaterialIREmitHLSL( request, &output ) == SIRShaderCookResult::InvalidArgument );
	request.nPermutationMask = 0;
	szSymbols[1] = "Color.Bad";
	REQUIRE( sirMaterialIREmitHLSL( request, &output ) == SIRShaderCookResult::InvalidArgument );
	szSymbols[1] = "sirValue3";
	REQUIRE( sirMaterialIREmitHLSL( request, &output ) == SIRShaderCookResult::InvalidArgument );
	szSymbols[1] = "ColorB";
	request.nSymbolCount = 4;
	REQUIRE( sirMaterialIREmitHLSL( request, &output ) == SIRShaderCookResult::InvalidArgument );
	request.nSymbolCount = 5;
	request.ePass = ShaderPassDepth;
	REQUIRE( sirMaterialIREmitHLSL( request, &output ) == SIRShaderCookResult::Unsupported );
}

static void testTextureSamplingFallback( void ) noexcept
{
	SIRMaterialIRNode szNodes[4] = {};
	szNodes[0] = makeNode( SIRMaterialIROp::Parameter, SIRMaterialIRType::Texture2D, SIR_MATERIAL_IR_NO_INPUT, SIR_MATERIAL_IR_NO_INPUT );
	szNodes[1] = makeNode( SIRMaterialIROp::Parameter, SIRMaterialIRType::Float2, SIR_MATERIAL_IR_NO_INPUT, SIR_MATERIAL_IR_NO_INPUT );
	szNodes[2] = makeNode( SIRMaterialIROp::Sample2D, SIRMaterialIRType::Float4, 0, 1 );
	szNodes[3] = makeNode( SIRMaterialIROp::Output, SIRMaterialIRType::Float4, 2, SIR_MATERIAL_IR_NO_INPUT );
	SIRMaterialIRPass pass = { ShaderPassColor, 3, SIR_GRAPHICS_STAGE_FRAGMENT, SIR_GRAPHICS_FEATURE_GRAPHICS };
	SIRMaterialIRGraph graph = {};
	graph.nAssetId = 72;
	graph.nSourceHash = 46;
	graph.pNodes = szNodes;
	graph.nNodeCount = 4;
	graph.pPasses = &pass;
	graph.nPassCount = 1;
	const char *szSymbols[4] = { "AlbedoTexture", "SurfaceUV", nullptr, nullptr };
	SIRMaterialIREmitRequest request = { &graph, szSymbols, 4, 0, SIR_GRAPHICS_FEATURE_GRAPHICS, ShaderPassColor, "LinearSampler" };
	char szText[2048] = {};
	SIRMaterialIREmitOutput output = { szText, sizeof( szText ), 0 };
	REQUIRE( sirMaterialIREmitHLSL( request, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( strstr( szText, "AlbedoTexture.SampleLevel( LinearSampler, sirValue1, 0.0 )" ) != nullptr );
	request.pszSampler = nullptr;
	REQUIRE( sirMaterialIREmitHLSL( request, &output ) == SIRShaderCookResult::Unsupported );
	request.pszSampler = "Not.Valid";
	REQUIRE( sirMaterialIREmitHLSL( request, &output ) == SIRShaderCookResult::Unsupported );
	request.pszSampler = "LinearSampler";
	REQUIRE( sirMaterialIREmitHLSL( request, nullptr ) == SIRShaderCookResult::InvalidArgument );
}

int main( void )
{
	testStaticSwitchPruningAndBounds();
	testTextureSamplingFallback();
	return 0;
}
