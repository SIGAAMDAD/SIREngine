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
