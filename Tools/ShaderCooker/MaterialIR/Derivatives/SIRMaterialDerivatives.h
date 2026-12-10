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

#ifndef __SIRENGINE_SIRMATERIALDERIVATIVES_H__
#define __SIRENGINE_SIRMATERIALDERIVATIVES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Tools/ShaderCooker/MaterialIR/SIRMaterialIR.h>

// Screen coordinates are post-viewport pixel coordinates. UVs are authored,
// triangle-local unwrapped coordinates; adjacent material/UV islands never
// enter this calculation. Reciprocal-W is the clip-space 1/w of each vertex.
struct SIRMaterialScreenVertex
{
	double fScreenX;
	double fScreenY;
	double fU;
	double fV;
	double fReciprocalW;
};
struct SIRMaterialTriangleSample
{
	SIRMaterialScreenVertex vertices[3];
	double fScreenX;
	double fScreenY;
};
// All component values/gradients are finite when bValid is true. A shader
// consuming an invalid gradient must select an explicit fallback, not ddx/ddy
// over a quad whose neighboring lanes can belong to another triangle.
struct SIRMaterialGradient
{
	double szValue[4];
	double szDdx[4];
	double szDdy[4];
	uint32_t nComponents;
	bool bValid;
	bool bDiscontinuous;
};
struct SIRMaterialGradientEval
{
	const SIRMaterialIRNode *pNode;
	const SIRMaterialGradient *pPrior;
	uint32_t nPriorCount;
	uint32_t nEnabledSwitches;
};
enum class SIRMaterialSampleMode : uint32_t {
	Gradient = 0,
	ExplicitLod = 1
};

struct SIRMaterialTextureFootprint
{
	uint32_t nWidth;
	uint32_t nHeight;
	uint32_t nMaximumMip;
	uint32_t nReserved;
};
struct SIRMaterialSamplePlan
{
	SIRMaterialSampleMode eMode;
	double fMipLevel;
	double fMajorAxis;
	double fMinorAxis;
	double fAnisotropy;
	bool bDerivativeValid;
};
// Identifiers are validated HLSL identifiers; the emitted text references
// existing symbols and contains no runtime shader compilation. The optional
// LOD fallback is explicit (SampleLevel with zero gradient reliance).
struct SIRMaterialSampleHLSL
{
	const char *pszTexture;
	const char *pszSampler;
	const char *pszUV;
	const char *pszDdx;
	const char *pszDdy;
	SIRMaterialSampleMode eMode;
};
struct SIRMaterialTriplanarGradients
{
	SIRMaterialGradient xy;
	SIRMaterialGradient xz;
	SIRMaterialGradient yz;
};
SIRShaderCookResult sirMaterialTriangleUVGradients( const SIRMaterialTriangleSample& input, SIRMaterialGradient *pOutput ) noexcept;
SIRShaderCookResult sirMaterialPropagateGradients( const SIRMaterialGradientEval& input, SIRMaterialGradient *pOutput ) noexcept;
SIRShaderCookResult sirMaterialTriplanarGradients( const SIRMaterialGradient& worldPosition,
                                                     SIRMaterialTriplanarGradients *pOutput ) noexcept;
SIRShaderCookResult sirMaterialPlanTextureSample( const SIRMaterialGradient& uv, const SIRMaterialTextureFootprint& texture,
                                                    SIRMaterialSamplePlan *pOutput ) noexcept;
SIRShaderCookResult sirMaterialEmitSampleHLSL( const SIRMaterialSampleHLSL& input, char *pszOutput, uint32_t nCapacity,
                                                 uint32_t *pRequiredBytes ) noexcept;

#endif // __SIRENGINE_SIRMATERIALDERIVATIVES_H__
