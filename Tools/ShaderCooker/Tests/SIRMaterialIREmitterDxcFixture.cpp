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
#include <string.h>

static SIRMaterialIRNode sirEmitterFixtureNode( SIRMaterialIROp eOp, SIRMaterialIRType eType ) noexcept
{
	SIRMaterialIRNode node = {};
	node.eOp = eOp;
	node.eType = eType;
	node.iA = SIR_MATERIAL_IR_NO_INPUT;
	node.iB = SIR_MATERIAL_IR_NO_INPUT;
	node.iC = SIR_MATERIAL_IR_NO_INPUT;
	return node;
}

static bool sirEmitterFixtureWrite( const char *pszDirectory, const char *pszName, const char *pszPrelude, const char *pszBody ) noexcept
{
	char szPath[512] = {};
	const int nPath = snprintf( szPath, sizeof( szPath ), "%s/%s.hlsl", pszDirectory, pszName );
	if ( nPath < 0 || ( uint32_t )nPath >= sizeof( szPath ) ) {
		return false;
	}
	FILE *pFile = fopen( szPath, "wb" );
	if ( pFile == nullptr ) {
		return false;
	}
	const int nWritten =
	    fprintf( pFile, "%s\n%s\nfloat4 main( void ) : SV_Target0\n{\n\treturn sirEvaluateMaterialPass1();\n}\n", pszPrelude, pszBody );
	const bool bSuccess = nWritten > 0 && fflush( pFile ) == 0 && ferror( pFile ) == 0;
	const bool bClosed = fclose( pFile ) == 0;
	return bSuccess && bClosed;
}

static bool sirEmitterFixtureSwitch( const char *pszDirectory, uint32_t nMask, const char *pszName ) noexcept
{
	SIRMaterialIRNode szNodes[4] = {};
	szNodes[0] = sirEmitterFixtureNode( SIRMaterialIROp::Parameter, SIRMaterialIRType::Float4 );
	szNodes[1] = sirEmitterFixtureNode( SIRMaterialIROp::Parameter, SIRMaterialIRType::Float4 );
	szNodes[2] = sirEmitterFixtureNode( SIRMaterialIROp::StaticSwitch, SIRMaterialIRType::Float4 );
	szNodes[2].iA = 0;
	szNodes[2].iB = 1;
	szNodes[2].nSwitchBit = 1;
	szNodes[3] = sirEmitterFixtureNode( SIRMaterialIROp::Output, SIRMaterialIRType::Float4 );
	szNodes[3].iA = 2;
	SIRMaterialIRSwitch choice = {};
	choice.nBit = 1;
	SIRMaterialIRPass pass = { ShaderPassColor, 3, SIR_GRAPHICS_STAGE_FRAGMENT, SIR_GRAPHICS_FEATURE_GRAPHICS };
	SIRMaterialIRGraph graph = {};
	graph.nAssetId = 301;
	graph.nSourceHash = 11;
	graph.pNodes = szNodes;
	graph.nNodeCount = 4;
	graph.pSwitches = &choice;
	graph.nSwitchCount = 1;
	graph.pPasses = &pass;
	graph.nPassCount = 1;
	const char *szSymbols[4] = { "ColorA", "ColorB", nullptr, nullptr };
	SIRMaterialIREmitRequest request = { &graph, szSymbols, 4, nMask, SIR_GRAPHICS_FEATURE_GRAPHICS, ShaderPassColor, nullptr };
	char szHLSL[2048] = {};
	SIRMaterialIREmitOutput output = { szHLSL, sizeof( szHLSL ), 0 };
	if ( sirMaterialIREmitHLSL( request, &output ) != SIRShaderCookResult::Ok ) {
		return false;
	}
	constexpr const char *PRELUDE = "cbuffer MaterialParams : register(b0)\n{\n\tfloat4 ColorA;\n\tfloat4 ColorB;\n};";
	return sirEmitterFixtureWrite( pszDirectory, pszName, PRELUDE, szHLSL );
}

static bool sirEmitterFixtureTexture( const char *pszDirectory ) noexcept
{
	SIRMaterialIRNode szNodes[4] = {};
	szNodes[0] = sirEmitterFixtureNode( SIRMaterialIROp::Parameter, SIRMaterialIRType::Texture2D );
	szNodes[1] = sirEmitterFixtureNode( SIRMaterialIROp::Parameter, SIRMaterialIRType::Float2 );
	szNodes[2] = sirEmitterFixtureNode( SIRMaterialIROp::Sample2D, SIRMaterialIRType::Float4 );
	szNodes[2].iA = 0;
	szNodes[2].iB = 1;
	szNodes[3] = sirEmitterFixtureNode( SIRMaterialIROp::Output, SIRMaterialIRType::Float4 );
	szNodes[3].iA = 2;
	SIRMaterialIRPass pass = { ShaderPassColor, 3, SIR_GRAPHICS_STAGE_FRAGMENT, SIR_GRAPHICS_FEATURE_GRAPHICS };
	SIRMaterialIRGraph graph = {};
	graph.nAssetId = 302;
	graph.nSourceHash = 12;
	graph.pNodes = szNodes;
	graph.nNodeCount = 4;
	graph.pPasses = &pass;
	graph.nPassCount = 1;
	const char *szSymbols[4] = { "AlbedoTexture", "SurfaceUV", nullptr, nullptr };
	SIRMaterialIREmitRequest request = { &graph, szSymbols, 4, 0, SIR_GRAPHICS_FEATURE_GRAPHICS, ShaderPassColor, "LinearSampler" };
	char szHLSL[2048] = {};
	SIRMaterialIREmitOutput output = { szHLSL, sizeof( szHLSL ), 0 };
	if ( sirMaterialIREmitHLSL( request, &output ) != SIRShaderCookResult::Ok ) {
		return false;
	}
	constexpr const char *PRELUDE = "Texture2D<float4> AlbedoTexture : register(t0);\n"
	                                "SamplerState LinearSampler : register(s0);\n"
	                                "cbuffer MaterialParams : register(b0)\n{\n\tfloat2 SurfaceUV;\n};";
	return sirEmitterFixtureWrite( pszDirectory, "texture", PRELUDE, szHLSL );
}

int main( int nArgs, const char *const *pszArgs )
{
	if ( nArgs != 2 || pszArgs[1] == nullptr ) {
		return 2;
	}
	if ( !sirEmitterFixtureSwitch( pszArgs[1], 0, "switch-off" ) || !sirEmitterFixtureSwitch( pszArgs[1], 1, "switch-on" ) ||
	     !sirEmitterFixtureTexture( pszArgs[1] ) ) {
		return 1;
	}
	return 0;
}
