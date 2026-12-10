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

#ifndef __SIR_BVHBOUNDS_H__
#define __SIR_BVHBOUNDS_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <stdint.h>
#include <stddef.h>

constexpr uint32_t SIR_BVH_INVALID_REF=0xffffffffu;
constexpr uint32_t SIR_BVH_LEAF_BIT=0x80000000u;
struct alignas(16) SIRBVH2Bounds
{
 float szCenterX[2],szCenterY[2],szCenterZ[2];
 float szExtentX[2],szExtentY[2],szExtentZ[2];
};
struct SIRBVH2Node
{
 static constexpr uint32_t WIDTH=2;
 SIRBVH2Bounds bounds;
 uint32_t szChildIndices[2];
};
static_assert(sizeof(SIRBVH2Node)==64,"BVH node layout");
static_assert(offsetof(SIRBVH2Node,szChildIndices)==48,"BVH ref offset");
struct alignas(16) SIRBVH4Bounds
{
 float szCenterX[4],szCenterY[4],szCenterZ[4];
 float szExtentX[4],szExtentY[4],szExtentZ[4];
};
struct SIRBVH4Node
{
 static constexpr uint32_t WIDTH=4;
 SIRBVH4Bounds bounds;
 uint32_t szChildIndices[4];
};
static_assert(sizeof(SIRBVH4Node)==112,"BVH node layout");
static_assert(offsetof(SIRBVH4Node,szChildIndices)==96,"BVH ref offset");
struct alignas(32) SIRBVH8Bounds
{
 float szCenterX[8],szCenterY[8],szCenterZ[8];
 float szExtentX[8],szExtentY[8],szExtentZ[8];
};
struct SIRBVH8Node
{
 static constexpr uint32_t WIDTH=8;
 SIRBVH8Bounds bounds;
 uint32_t szChildIndices[8];
};
static_assert(sizeof(SIRBVH8Node)==224,"BVH node layout");
static_assert(offsetof(SIRBVH8Node,szChildIndices)==192,"BVH ref offset");

#endif
