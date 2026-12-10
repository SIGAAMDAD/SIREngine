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

#ifndef __SIR_VIRTUAL_TEXTURE_CLUSTER_DECODE_H__
#define __SIR_VIRTUAL_TEXTURE_CLUSTER_DECODE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Renderer/VirtualTexturing/SIRVirtualTexturePackReader.h>

// Terrain3D Sparse V1 stores outer Zstd compression on a whole cluster,
// while payload records remain uncompressed physical GPU tile descriptors.
// No second texture package ABI, resident-cache model, or heap staging.
struct SIRVirtualTextureCodecFrame
{
	const uint8_t *pInput;
	uint32_t nInputBytes;
	uint8_t *pOutput;
	uint32_t nOutputCapacity;
};

// Same caller-provided codec model as Terrain3D's cooked pack encoder.
// The codec owner supplies a genuine Zstd implementation; this module only
// owns frozen package layout, encoded checksums and decoded tile validation.
struct SIRVirtualTextureClusterCodec
{
	void *pContext;
	bool ( *pfnDecodeZstd )( void *pContext, const SIRVirtualTextureCodecFrame& frame, uint32_t *pProducedBytes ) noexcept;
};

struct SIRVirtualTextureClusterBuffers
{
	uint8_t *pStoredBytes;
	uint32_t nStoredCapacity;
	uint8_t *pDecodedBytes;
	uint32_t nDecodedCapacity;
};

// Requires a previously validated native Sparse V1 view. Caller supplies
// the exact stored cluster bytes and bounded decoded workspace. All checks
// and output publication happen synchronously; no pointers are retained.
// Failure after a decode starts clears the expected decoded byte interval.
bool sirVTDecodePackCluster(
	const SIRVirtualTexturePackView& view,
	uint32_t nClusterId,
	const SIRVirtualTextureClusterBuffers& buffers,
	const SIRVirtualTextureClusterCodec *pCodec
) noexcept;

#endif // __SIR_VIRTUAL_TEXTURE_CLUSTER_DECODE_H__
