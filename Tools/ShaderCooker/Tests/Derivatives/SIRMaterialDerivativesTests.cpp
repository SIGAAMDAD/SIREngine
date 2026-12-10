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

#include <Tools/ShaderCooker/MaterialIR/Derivatives/SIRMaterialDerivatives.h>

#include <cmath>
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

static bool testNear( double fActual, double fExpected, double fTolerance = 1e-9 ) noexcept
{
	return std::fabs( fActual - fExpected ) <= fTolerance;
}

static SIRMaterialTriangleSample testTriangle( void ) noexcept
{
	SIRMaterialTriangleSample input = {};
	input.vertices[0] = { 0.0, 0.0, 0.0, 0.0, 1.0 };
	input.vertices[1] = { 4.0, 0.0, 1.0, 0.0, 1.0 };
	input.vertices[2] = { 0.0, 4.0, 0.0, 1.0, 1.0 };
	input.fScreenX = 1.0;
	input.fScreenY = 2.0;
	return input;
}

static void testTriangleGradientAndFootprint( void ) noexcept
{
	SIRMaterialTriangleSample input = testTriangle();
	SIRMaterialGradient uv = {};
	REQUIRE( sirMaterialTriangleUVGradients( input, &uv ) == SIRShaderCookResult::Ok );
	REQUIRE( uv.bValid && !uv.bDiscontinuous && uv.nComponents == 2 );
	REQUIRE( testNear( uv.szValue[0], 0.25 ) && testNear( uv.szValue[1], 0.5 ) );
	REQUIRE( testNear( uv.szDdx[0], 0.25 ) && testNear( uv.szDdx[1], 0.0 ) );
	REQUIRE( testNear( uv.szDdy[0], 0.0 ) && testNear( uv.szDdy[1], 0.25 ) );
	const SIRMaterialTextureFootprint texture = { 1024, 1024, 10, 0 };
	SIRMaterialSamplePlan plan = {};
	REQUIRE( sirMaterialPlanTextureSample( uv, texture, &plan ) == SIRShaderCookResult::Ok );
	REQUIRE( plan.eMode == SIRMaterialSampleMode::Gradient && plan.bDerivativeValid );
	REQUIRE( testNear( plan.fMajorAxis, 256.0 ) && testNear( plan.fMinorAxis, 256.0 ) );
	REQUIRE( testNear( plan.fMipLevel, 8.0 ) && testNear( plan.fAnisotropy, 1.0 ) );
	input.vertices[1].fU = -1.0;
	REQUIRE( sirMaterialTriangleUVGradients( input, &uv ) == SIRShaderCookResult::Ok );
	REQUIRE( testNear( uv.szDdx[0], -0.25 ) );
	input.vertices[1].fU = 1.0;
	input.vertices[1].fU = 8.0;
	REQUIRE( sirMaterialTriangleUVGradients( input, &uv ) == SIRShaderCookResult::Ok );
	REQUIRE( sirMaterialPlanTextureSample( uv, texture, &plan ) == SIRShaderCookResult::Ok );
	REQUIRE( testNear( plan.fMajorAxis, 2048.0 ) && testNear( plan.fMinorAxis, 256.0 ) );
	REQUIRE( testNear( plan.fAnisotropy, 8.0 ) && testNear( plan.fMipLevel, 10.0 ) );
	// A sheared Jacobian has ellipse axes equal to its singular values,
	// not the lengths of its two column vectors.
	uv.szDdx[0] = 1.0 / 1024.0;
	uv.szDdx[1] = 0.0;
	uv.szDdy[0] = 1.0 / 1024.0;
	uv.szDdy[1] = 1.0 / 1024.0;
	REQUIRE( sirMaterialPlanTextureSample( uv, texture, &plan ) == SIRShaderCookResult::Ok );
	const double fGoldenRatio = ( 1.0 + std::sqrt( 5.0 ) ) * 0.5;
	REQUIRE( testNear( plan.fMajorAxis, fGoldenRatio ) );
	REQUIRE( testNear( plan.fMinorAxis, 1.0 / fGoldenRatio ) );
	REQUIRE( testNear( plan.fAnisotropy, fGoldenRatio * fGoldenRatio ) );

	uv.bValid = false;
	REQUIRE( sirMaterialPlanTextureSample( uv, texture, &plan ) == SIRShaderCookResult::Ok );
	REQUIRE( plan.eMode == SIRMaterialSampleMode::ExplicitLod && !plan.bDerivativeValid );
	REQUIRE( testNear( plan.fMipLevel, 0.0 ) );
	REQUIRE( sirMaterialPlanTextureSample( uv, { 0, 1024, 10, 0 }, &plan ) == SIRShaderCookResult::InvalidArgument );
}

static double testPerspectiveU( const SIRMaterialTriangleSample& input, double fX, double fY ) noexcept
{
	const double fL1 = fX * 0.25;
	const double fL2 = fY * 0.25;
	const double szL[3] = { 1.0 - fL1 - fL2, fL1, fL2 };
	double fQ = 0.0;
	double fNumerator = 0.0;
	for ( uint32_t i = 0; i < 3; ++i ) {
		fQ += szL[i] * input.vertices[i].fReciprocalW;
		fNumerator += szL[i] * input.vertices[i].fReciprocalW * input.vertices[i].fU;
	}
	return fNumerator / fQ;
}

static void testPerspectiveFiniteDifference( void ) noexcept
{
	SIRMaterialTriangleSample input = testTriangle();
	input.fScreenX = 1.1;
	input.fScreenY = 0.8;
	input.vertices[1].fReciprocalW = 0.5;
	input.vertices[2].fReciprocalW = 2.0;
	input.vertices[0].fU = 0.875;
	input.vertices[2].fU = -0.25;
	SIRMaterialGradient uv = {};
	REQUIRE( sirMaterialTriangleUVGradients( input, &uv ) == SIRShaderCookResult::Ok );
	const double fEpsilon = 1e-4;
	const double fDX = ( testPerspectiveU( input, input.fScreenX + fEpsilon, input.fScreenY ) -
	                     testPerspectiveU( input, input.fScreenX - fEpsilon, input.fScreenY ) ) /
	                   ( 2.0 * fEpsilon );
	const double fDY = ( testPerspectiveU( input, input.fScreenX, input.fScreenY + fEpsilon ) -
	                     testPerspectiveU( input, input.fScreenX, input.fScreenY - fEpsilon ) ) /
	                   ( 2.0 * fEpsilon );
	REQUIRE( testNear( uv.szDdx[0], fDX, 1e-8 ) && testNear( uv.szDdy[0], fDY, 1e-8 ) );
	// Mirroring and unwrapped island coordinates are triangle-local; no
	// raster-quad derivatives from adjacent triangles can contaminate them.
	input.vertices[0].fU = 9.0;
	input.vertices[1].fU = 10.0;
	input.vertices[2].fU = 8.0;
	REQUIRE( sirMaterialTriangleUVGradients( input, &uv ) == SIRShaderCookResult::Ok );
	REQUIRE( testNear( uv.szDdx[0],
	                   ( testPerspectiveU( input, input.fScreenX + fEpsilon, input.fScreenY ) -
	                     testPerspectiveU( input, input.fScreenX - fEpsilon, input.fScreenY ) ) /
	                       ( 2.0 * fEpsilon ),
	                   1e-8 ) );
}

static void testReciprocalWScaleInvariance( void ) noexcept
{
	SIRMaterialTriangleSample input = testTriangle();
	input.vertices[0].fReciprocalW = 1.0;
	input.vertices[1].fReciprocalW = 0.5;
	input.vertices[2].fReciprocalW = 2.0;
	SIRMaterialGradient reference = {};
	REQUIRE( sirMaterialTriangleUVGradients( input, &reference ) == SIRShaderCookResult::Ok );
	const double szBaseReciprocalW[3] = { 1.0, 0.5, 2.0 };
	const double szScales[2] = { 1e-20, 1e20 };
	for ( const double fScale : szScales ) {
		for ( uint32_t iVertex = 0; iVertex < 3; ++iVertex ) {
			input.vertices[iVertex].fReciprocalW = szBaseReciprocalW[iVertex] * fScale;
		}
		SIRMaterialGradient result = {};
		REQUIRE( sirMaterialTriangleUVGradients( input, &result ) == SIRShaderCookResult::Ok );
		for ( uint32_t iAxis = 0; iAxis < 2; ++iAxis ) {
			REQUIRE( testNear( result.szValue[iAxis], reference.szValue[iAxis] ) );
			REQUIRE( testNear( result.szDdx[iAxis], reference.szDdx[iAxis] ) );
			REQUIRE( testNear( result.szDdy[iAxis], reference.szDdy[iAxis] ) );
		}
	}
}

static void testDegenerateReject( void ) noexcept
{
	SIRMaterialTriangleSample input = testTriangle();
	SIRMaterialGradient uv = {};
	input.vertices[2].fScreenX = 2.0;
	input.vertices[2].fScreenY = 0.0;
	REQUIRE( sirMaterialTriangleUVGradients( input, &uv ) == SIRShaderCookResult::Unsupported );
	REQUIRE( !uv.bValid );
	input = testTriangle();
	input.vertices[1].fReciprocalW = 0.0;
	REQUIRE( sirMaterialTriangleUVGradients( input, &uv ) == SIRShaderCookResult::InvalidArgument );
	input.vertices[1].fReciprocalW = 1.0;
	input.vertices[0].fU = NAN;
	REQUIRE( sirMaterialTriangleUVGradients( input, &uv ) == SIRShaderCookResult::InvalidArgument );
	input = testTriangle();
	input.fScreenX = NAN;
	REQUIRE( sirMaterialTriangleUVGradients( input, &uv ) == SIRShaderCookResult::InvalidArgument );
	REQUIRE( sirMaterialTriangleUVGradients( input, nullptr ) == SIRShaderCookResult::InvalidArgument );
}

static SIRMaterialGradient testScalar( double fValue, double fDx, double fDy ) noexcept
{
	SIRMaterialGradient gradient = {};
	gradient.nComponents = 1;
	gradient.szValue[0] = fValue;
	gradient.szDdx[0] = fDx;
	gradient.szDdy[0] = fDy;
	gradient.bValid = true;
	return gradient;
}

static void testChainRuleAndBranches( void ) noexcept
{
	SIRMaterialGradient szPrior[3] = { testScalar( 2.0, 1.0, 2.0 ), testScalar( 3.0, 4.0, 5.0 ), testScalar( 1.0, 0.0, 0.0 ) };
	SIRMaterialIRNode node = {};
	node.eOp = SIRMaterialIROp::Multiply;
	node.eType = SIRMaterialIRType::Float;
	node.iA = 0;
	node.iB = 1;
	node.iC = SIR_MATERIAL_IR_NO_INPUT;
	SIRMaterialGradientEval eval = { &node, szPrior, 3, 0 };
	SIRMaterialGradient output = {};
	REQUIRE( sirMaterialPropagateGradients( eval, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( output.bValid && testNear( output.szValue[0], 6.0 ) );
	REQUIRE( testNear( output.szDdx[0], 11.0 ) && testNear( output.szDdy[0], 16.0 ) );
	node.eOp = SIRMaterialIROp::Add;
	REQUIRE( sirMaterialPropagateGradients( eval, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( testNear( output.szValue[0], 5.0 ) && testNear( output.szDdx[0], 5.0 ) && testNear( output.szDdy[0], 7.0 ) );
	node.eOp = SIRMaterialIROp::StaticSwitch;
	node.nSwitchBit = 4;
	eval.nEnabledSwitches = 4;
	REQUIRE( sirMaterialPropagateGradients( eval, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( testNear( output.szValue[0], 2.0 ) );
	eval.nEnabledSwitches = 0;
	REQUIRE( sirMaterialPropagateGradients( eval, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( testNear( output.szValue[0], 3.0 ) );
	node.eOp = SIRMaterialIROp::Select;
	node.iA = 2;
	node.iB = 0;
	node.iC = 1;
	REQUIRE( sirMaterialPropagateGradients( eval, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( output.bValid && testNear( output.szValue[0], 2.0 ) );
	szPrior[2].szDdx[0] = 0.5;
	REQUIRE( sirMaterialPropagateGradients( eval, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( !output.bValid && output.bDiscontinuous );
	node.eOp = SIRMaterialIROp::Output;
	node.iA = 0;
	REQUIRE( sirMaterialPropagateGradients( eval, &output ) == SIRShaderCookResult::Ok );
	REQUIRE( output.bValid );
	node.eOp = ( SIRMaterialIROp )99;
	REQUIRE( sirMaterialPropagateGradients( eval, &output ) == SIRShaderCookResult::Unsupported );
	node.eOp = SIRMaterialIROp::Add;
	node.iB = 9;
	REQUIRE( sirMaterialPropagateGradients( eval, &output ) == SIRShaderCookResult::InvalidArgument );
}

static void testTriplanarAndSamplingEmission( void ) noexcept
{
	SIRMaterialGradient world = {};
	world.nComponents = 3;
	world.bValid = true;
	world.szValue[0] = 2.0;
	world.szValue[1] = 3.0;
	world.szValue[2] = 4.0;
	world.szDdx[0] = 0.125;
	world.szDdx[1] = 0.5;
	world.szDdx[2] = 1.0;
	world.szDdy[0] = -0.25;
	world.szDdy[1] = 0.25;
	world.szDdy[2] = 0.75;
	SIRMaterialTriplanarGradients result = {};
	REQUIRE( sirMaterialTriplanarGradients( world, &result ) == SIRShaderCookResult::Ok );
	REQUIRE( testNear( result.xy.szDdx[1], 0.5 ) );
	REQUIRE( testNear( result.xz.szDdx[1], 1.0 ) );
	REQUIRE( testNear( result.yz.szDdy[0], 0.25 ) && testNear( result.yz.szDdy[1], 0.75 ) );
	world.bDiscontinuous = true;
	REQUIRE( sirMaterialTriplanarGradients( world, &result ) == SIRShaderCookResult::Ok );
	REQUIRE( result.xy.bDiscontinuous && result.xz.bDiscontinuous && result.yz.bDiscontinuous );
	char szHLSL[180] = {};
	uint32_t nRequired = 0;
	SIRMaterialSampleHLSL sample = { "AlbedoTex", "AnisoSampler", "uv", "uvDx", "uvDy", SIRMaterialSampleMode::Gradient };
	REQUIRE( sirMaterialEmitSampleHLSL( sample, nullptr, 0, &nRequired ) == SIRShaderCookResult::CapacityExceeded );
	REQUIRE( nRequired > 25 );
	REQUIRE( sirMaterialEmitSampleHLSL( sample, szHLSL, nRequired - 1, &nRequired ) == SIRShaderCookResult::CapacityExceeded );
	REQUIRE( sirMaterialEmitSampleHLSL( sample, szHLSL, sizeof( szHLSL ), &nRequired ) == SIRShaderCookResult::Ok );
	REQUIRE( strcmp( szHLSL, "AlbedoTex.SampleGrad( AnisoSampler, uv, uvDx, uvDy )" ) == 0 );
	sample.eMode = SIRMaterialSampleMode::ExplicitLod;
	REQUIRE( sirMaterialEmitSampleHLSL( sample, szHLSL, sizeof( szHLSL ), &nRequired ) == SIRShaderCookResult::Ok );
	REQUIRE( strcmp( szHLSL, "AlbedoTex.SampleLevel( AnisoSampler, uv, 0.0 )" ) == 0 );
	sample.pszTexture = "Bad.Name";
	REQUIRE( sirMaterialEmitSampleHLSL( sample, szHLSL, sizeof( szHLSL ), &nRequired ) == SIRShaderCookResult::InvalidArgument );
	sample.pszTexture = "AlbedoTex";
	sample.eMode = ( SIRMaterialSampleMode )3;
	REQUIRE( sirMaterialEmitSampleHLSL( sample, szHLSL, sizeof( szHLSL ), &nRequired ) == SIRShaderCookResult::InvalidArgument );
}

int main( void )
{
	testTriangleGradientAndFootprint();
	testPerspectiveFiniteDifference();
	testReciprocalWScaleInvariance();
	testDegenerateReject();
	testChainRuleAndBranches();
	testTriplanarAndSamplingEmission();
	return 0;
}
