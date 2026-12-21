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

#ifndef __SIR_RENDER_SCENE_TYPES_H__
#define __SIR_RENDER_SCENE_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Math/Vectors/SIRVec3.h>
#include <Core/Math/Vectors/SIRIntegerVectors.h>
#include <Core/Math/SIRQuaternion.h>

enum class SIRLight3DFlags : uint8_t
{
	Static,
	Dynamic
};

struct SIRRenderLight3DStorage
{
	/**
	 * Linear RGB emission color of the light.
	 */
	SIRVec3 *pColor;

	/**
	 * Physical light output.
	 */
	float *pIntensity;

	/**
	 * Color temperature in kelvin.
	 */
	float *pTemperature;

	/**
	 * Depth comparison offset.
	 */
	float *pShadowBias;

	/**
	 * Normal-based shadow offset.
	 */
	float *pNormalBias;

	/**
	 * Diffuse lighting contribution multiplier.
	 */
	float *pDiffuseScale;

	/**
	 * Specular lighting contribution multiplier.
	 */
	float *pSpecularScale;

	/**
	 * Indirect lighting contribution multiplier.
	 */
	float *pIndirectScale;

	/**
	 * Volumetric lightign contribution multiplier.
	 */
	float *pVolumetricScale;

	/**
	 * Objects or layers affected by the light.
	 */
	uint32_t *pLightMask;

	/**
	 * Objects eligible to cast shadows from the light.
	 */
	uint32_t *pShadowMask;

	/**
	 * Whether the light is rendered.
	 */
	bool *pEnabled;

	/**
	 * Whether the light produces shadows.
	 */
	bool *pCastShadows;

	/**
	 * Additional properties of the light.
	 */
	SIRLight3DFlags *pFlags;
};

struct SIRRenderDirectionalLight3DStorage
{
	SIRVec3 *pDirection;
	float *pAngularDiameter;
	float *pIlluminance;
};

struct SIRRenderPointLight3DStorage
{
	/**
	 * Location, in the world, of the light.
	 */
	SIRVec3 *pPosition;

	float *pAttenuationRadius;
	float *pSourceRadius;
	float *pIntensity;
};

// Should this just inherit from SIRRenderPointLight3DStorage?
struct SIRRenderSpotLight3DStorage
{
	SIRVec3 *pPosition;
	SIRVec3 *pDirection;

	float *pAttenuationRadius;
	float *pSourceRadius;
	float *pIntensity;
	float *pInnerConeAngle;
	float *pOuterConeAngle;
};

struct SIRRenderRectAreaLight3DStorage
{
	SIRVec3 *pPosition;
	SIRQuaternion *pOrientation;

	float *pWidth;
	float *pHeight;
	float *pAttenuationRadius;

	float *pLuminance;

	bool *pTwoSided;
};

#endif // __SIR_RENDER_SCENE_TYPES_H__
