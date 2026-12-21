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

#ifndef __SIR_RENDER_SHADER_TYPES_H__
#define __SIR_RENDER_SHADER_TYPES_H__

#include <Core/SIRPCH.h>
#include <cstdint>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

enum class SIRRenderShaderLightingModel : uint8_t
{
	Unlit,
	BlinnPhong,
	CookTorranceGGX,

	Count
};

enum class SIRRenderShaderMaterialSurfaceType : uint8_t
{
	Opaque,
	Masked,
	Transluscent,
	Additive,
	Dithered,

	Count
};

// NOTE: these are experimental capabilities that have yet to be implemented, some of these values may not make it into
// the final cut.
enum class SIRRenderShaderMaterialCapability : uint32_t
{
	None = 0U,

	TwoSidedShading = 1U << 0U,
	FlatShading = 1U << 1U,
	NormalMapping = 1U << 2U,
	DetailMapping = 1U << 3U,
	TriplanarMapping = 1U << 4U,
	VirtualTexturing = 1U << 5U,
	TextureAnimation = 1U << 6U,
	TextureAtlas = 1U << 7U,
	Emission = 1U << 8U,
	ParallaxMapping = 1U << 9U,
	PixelDepthOffset = 1U << 10U
};

enum class SIRRenderShaderMaterialLightingFeature : uint32_t
{
	None = 0U,

	ClearCoat = 1U << 0U,
	Anisotropy = 1U << 1U,
	SubsurfaceScattering = 1U << 2U,
	Transmission = 1U << 3U,
	Refraction = 1U << 4U,
	Sheen = 1U << 5U,
	RimLighting = 1U << 6U,
	Iridescence = 1U << 7U
};

enum class SIRRenderShaderGeometryFeature : uint32_t
{
	None = 0U,

	Instancing = 1U << 0U,
	Skinning = 1U << 1U,
	VertexPulling = 1U << 2U,
	VertexColor = 1U << 3U,
	QuantizedVertices = 1U << 4U,

	VertexDisplacement = 1U << 5U,
	Tessellation = 1U << 6U,
	WindDeformation = 1U << 7U,
	VertexSnapping = 1U << 8U,
	TerrainMorphing = 1U << 9U
};

enum class SIRRenderShaderObjectFlags : uint32_t
{
	None = 0U,

	CastShadows = 1U << 0U,
	ReceiveShadows = 1U << 1U,
	TwoSidedShadows = 1U << 2U,

	ContributeGI = 1U << 3U,
	ReceiveGI = 1U << 4U,
	ReflectionCapture = 1U << 5U,
	ReflectionProbes = 1U << 6U,
	Lightmap = 1U << 7U,

	ReceiveDecals = 1U << 8U,
	MotionVectors = 1U << 9U,
	CustomDepth = 1U << 10U,

	DistanceFading = 1U << 11U,
	ProximityFading = 1U << 12U,
	DitheredLODTransition = 1U << 13U
};

enum class SIRRenderShaderPassType : uint8_t
{
	Depth,
	Shadow,
	GBuffer,
	Forward,
	Velocity,
	CustomDepth,
	ReflectionCapture,
	GICapture,

	Count
};

enum class SIRRenderShaderMaterialTextureFeatures : uint8_t
{
	Albedo = 1U << 0U,
	Normal = 1U << 1U,
	ORM = 1U << 2U,
	Emissive = 1U << 3U,
	Displacement = 1U << 4U
};

enum class SIRRenderShaderMaterialTexture : uint8_t
{
	Albedo,
	Normal,
	ORM,
	Emissive,
	Displacement,
	Opacity,

	DetailAlbedo,
	DetailNormal,

	ClearCoat,
	Trasmission,
	Subsurface,
	Anisotropy,

	Count
};

struct SIRRenderShaderMaterialConfiguration
{
	SIRRenderShaderMaterialCapability eCapabilities;
	SIRRenderShaderMaterialLightingFeature eLightingFeatures;
	SIRRenderShaderGeometryFeature eGeometryFeatures;
	SIRRenderShaderObjectFlags eObjectFlags;

	SIRRenderShaderLightingModel eLightingModel;
	SIRRenderShaderMaterialSurfaceType eSurfaceType;

	SIRRenderShaderPassType ePassType;
	SIRRenderShaderMaterialTextureFeatures eTextures;
};

#endif // __SIR_RENDER_SHADER_TYPES_H__
