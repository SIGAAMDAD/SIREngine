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

#ifndef __SIR_SHADER_MATERIAL_H__
#define __SIR_SHADER_MATERIAL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <slang.h>
#include <Core/Containers/Sequences/SIRArray.h>
#include <Renderer/RHI/SIRRenderTexture.h>
#include <Resources/SIRResourcePtr.h>

// The material wire format is independent of graphics ABI v1. All multibyte
// wire fields are explicitly little-endian, not in-memory C++ structs.
constexpr uint32_t SIR_SHADER_MATERIAL_MAGIC = 0x31544d53U;
constexpr uint16_t SIR_SHADER_MATERIAL_SCHEMA = 1;
constexpr uint32_t SIR_SHADER_MATERIAL_HEADER_BYTES = 48;
constexpr uint32_t SIR_SHADER_MATERIAL_PASS_BYTES = 32;
constexpr uint32_t SIR_SHADER_MATERIAL_MAX_PASSES = 16;
constexpr uint32_t SIR_SHADER_MATERIAL_MAX_DEPENDENCIES = 64;
constexpr uint32_t SIR_SHADER_MATERIAL_NO_SHADER = UINT32_MAX;

struct SIRShaderMaterialHeader
{
	uint32_t nMagic;
	uint16_t nSchema;
	uint16_t nHeaderBytes;
	uint32_t nTotalBytes;
	uint32_t nDependencyCount;
	uint32_t nPassCount;
	uint64_t nAssetId;
	uint64_t nSourceRevision;
	uint64_t nManifestHash;
	uint32_t nReserved;
};

struct SIRShaderMaterialPassRecord
{
	uint32_t nPass;
	uint32_t iShaderDependency;
	uint64_t nRequiredFeatures;
	uint64_t nPermutationKey;
	uint64_t nRenderStateHash;
};

static_assert( sizeof( SIRShaderMaterialHeader ) == 56, "Material header memory layout changed; wire header remains 48 bytes" );
static_assert( sizeof( SIRShaderMaterialPassRecord ) == 32, "Material pass memory layout changed" );

// NOTE: these are experimental capabilities that have yet to be implemented, some of these values may not make it into
// the final cut.
enum class SIRShaderMaterialCapability : uint64_t
{
	TwoSidedShading = 1ULL << 0U,
	VertexLighting = 1ULL << 1U,
	FlatShading = 1ULL << 2U,
	DetailShading = 1ULL << 3U,
	DepthTesting = 1ULL << 4U,
	DepthWriting = 1ULL << 5U,
	AlphaTesting = 1ULL << 6U,
	AlphaToCoverage = 1ULL << 7U,
	DitheredTransparency = 1ULL << 8U,
	ConservativeRasterization = 1ULL << 9U,
	StencilTesting = 1ULL << 10U,

	NormalMapping = 1ULL << 11U,
	DetailMapping = 1ULL << 12U,
	TriplanarMapping = 1ULL << 13U,
	VirtualTexturing = 1ULL << 14U,
	TextureAnimation = 1ULL << 15U,
	TextureAtlasUsage = 1ULL << 16U,

	ComparisonSampling = 1ULL << 17U,

	VertexDisplacement = 1ULL << 18U,
	Tessellation = 1ULL << 19U,
	WindDeformation = 1ULL << 20U,
	DistanceFading = 1ULL << 21U,
	ProximityFading = 1ULL << 22U,
	VertexSnapping = 1ULL << 23U,
	DitheredLODTransition = 1ULL << 24U,
	PixelDepthOffset = 1ULL << 25U,

	DepthPrepass = 1ULL << 26U,
	ShadowCaster = 1ULL << 27U,
	ForwardSHading = 1ULL << 28U,
	DeferredGBuffer = 1ULL << 29U,
	MotionVectors = 1ULL << 30U,
	ReflectionCapture = 1ULL << 31U,
	GICapture = 1ULL << 32U,
	CustomDepth = 1ULL << 33U,
};

enum class SIRShaderMaterialLightingCapability : uint32_t
{
	ReceiveLighting,
	ReceiveShadows,
	CastShadows,
	TwoSidedShadows,
	AmbientLighting,
	DiffuseLighting,
	SpecularLighting,
	GlobalIlluminationContribution,
	ReceiveGlobalIllumination,
	ReflectionProbes,
	LightmapUsage,
	AmbientOcclusion,
	ScreenSpaceReflections,
	SubsurfaceScattering,
	ClearCoat,
	AnisotropicReflections,
	Transmission,
	Refraction,
	RimLighting,
	Emission,
};

enum class SIRShaderMaterialLightingType : uint8_t
{
	BlinnPhong,
	SpecularGGX,
};

enum class SIRShaderMaterialTexture : uint8_t
{
	Albedo,
	Normal,

	AmbientOcclusion,
	Roughness,
	Metallic,

	Displacement,
	Emissive,

	//
	// Specialized textures
	//

	Orm,

	Count
};

class SIRShaderMaterial
{
public:
	explicit SIRShaderMaterial() noexcept;
	~SIRShaderMaterial();

	const SIRResourcePtr<SIRRenderTexture>& getTexture( SIRShaderMaterialTexture eTexture ) const noexcept;
	SIRShaderMaterialCapability getCapabilities( void ) const noexcept;

	void setCapability( SIRShaderMaterialCapability eCapability, bool bEnabled ) noexcept;
	bool getCapability( SIRShaderMaterialCapability eCapability ) const noexcept;

protected:
	SIRArray<SIRResourcePtr<SIRRenderTexture>, SIRShaderMaterialTexture::Count> m_Textures;

	SIRShaderMaterialCapability m_eCapabilities;
};

#endif // __SIR_SHADER_MATERIAL_H__
