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

#ifndef __SIR_EDITOR_DRAW_PACKET_H__
#define __SIR_EDITOR_DRAW_PACKET_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

enum class SIREditorPrimitiveKind : uint32_t
{
	PackedMesh = 0,
	RawMesh = 1,
	TexturedQuad = 2,
	SolidRect = 3,
	Glyph = 4,
	RoundedRect = 5,
	Line = 6
};

enum class SIREditorLayoutMode : uint32_t
{
	AoS = 0,
	SoA = 1
};

struct SIREditorPackedVertex
{
	uint16_t x;
	uint16_t y;
	uint16_t u;
	uint16_t v;
	uint32_t color;
};

struct SIREditorRawVertex
{
	float x;
	float y;
	float u;
	float v;
	uint32_t color;
};

struct SIREditorQuad
{
	uint16_t pos[4];
	uint16_t uv[4];
	uint32_t color;
	uint16_t textureIndex;
	uint16_t clipIndex;
};

struct SIREditorSolidRect
{
	uint16_t pos[4];
	uint32_t color;
	uint16_t clipIndex;
	uint16_t flags;
};

struct SIREditorMeshMetadata
{
	uint32_t textureIndex;
	uint32_t clipIndex;
};

struct SIREditorInstanceKey
{
	uint32_t kind;
	uint32_t descriptorIndex;
};

struct SIREditorIndirectArgs
{
	uint32_t indexCount;
	uint32_t instanceCount;
	uint32_t firstIndex;
	int32_t baseVertex;
	uint32_t firstInstance;
};

struct SIREditorGlyphInstance
{
	uint16_t pos[4];
	uint32_t color;
	uint16_t glyphIndex;
	uint16_t clipIndex;
};

struct SIREditorGlyphView
{
	uint16_t uv[4];
	uint32_t textureIndex;
	uint32_t reserved;
};

struct SIREditorAnalyticPrimitive
{
	uint16_t pos[4];
	float radius;
	float stroke;
	uint32_t color;
	uint32_t clipIndex;
	uint32_t flags;
	uint32_t reserved;
};

struct alignas( 16 ) SIREditorClipGPU
{
	float rect[4];
};

static_assert( sizeof( SIREditorPackedVertex ) == 12, "packed vertex ABI" );
static_assert( sizeof( SIREditorRawVertex ) == 20, "raw vertex ABI" );
static_assert( sizeof( SIREditorQuad ) == 24, "quad ABI" );
static_assert( sizeof( SIREditorSolidRect ) == 16, "solid rectangle ABI" );
static_assert( sizeof( SIREditorMeshMetadata ) == 8, "mesh metadata ABI" );
static_assert( sizeof( SIREditorInstanceKey ) == 8, "instance key ABI" );
static_assert( sizeof( SIREditorIndirectArgs ) == 20, "indirect argument ABI" );
static_assert( offsetof( SIREditorIndirectArgs, baseVertex ) == 12, "indirect base vertex offset" );
static_assert( offsetof( SIREditorIndirectArgs, firstInstance ) == 16, "indirect first instance offset" );
static_assert( sizeof( SIREditorGlyphInstance ) == 16, "glyph instance ABI" );
static_assert( sizeof( SIREditorGlyphView ) == 16, "glyph view ABI" );
static_assert( sizeof( SIREditorAnalyticPrimitive ) == 32, "analytic primitive ABI" );
static_assert( offsetof( SIREditorAnalyticPrimitive, radius ) == 8, "analytic radius offset" );
static_assert( offsetof( SIREditorAnalyticPrimitive, color ) == 16, "analytic color offset" );
static_assert( sizeof( SIREditorClipGPU ) == 16, "clip ABI" );

bool sirEditorQuantizePosition( float fFramebufferPosition, uint16_t& rOut ) noexcept;
bool sirEditorQuantizeUV( float fUV, uint16_t& rOut ) noexcept;
bool sirEditorValidateIndirectArgs(
	const SIREditorIndirectArgs *pArguments,
	uint32_t nArgumentCount,
	uint32_t nIndexCount,
	uint32_t nInstanceKeyCount
) noexcept;

#endif // __SIR_EDITOR_DRAW_PACKET_H__
