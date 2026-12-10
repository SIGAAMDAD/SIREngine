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

#ifndef __SIR_TERRAIN_GEOMETRY_H__
#define __SIR_TERRAIN_GEOMETRY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRTerrainTypes.h"
#include <Core/Containers/Sequences/SIRArray.h>
#include <Renderer/RHI/SIRRenderForwardDeclarations.h>
#include <Resources/SIRResourcePtr.h>

/*
===============================================================================
Shared Terrain Geometry

Terrain patches share a regular vertex grid containing integer X/Z coordinates.
The vertex shader reconstructs the physical position of each vertex:

    World X = Patch Origin X + Grid X * Cell Size
    World Z = Patch Origin Z + Grid Z * Cell Size
    World Y = Heightmap[Sample Coordinate]

For N geometry cells per axis:

    Vertex Count   = ( N + 1 )^2
    Triangle Count = 2 * N^2
    Index Count    = 6 * N^2

Stitching
---------

Adjacent patches differing by one quadtree level have a 2:1 difference in
boundary vertex density. Every second boundary vertex of the finer patch
must be omitted from its index topology to match the coarser patch.

The geometry grid is triangulated in blocks of 2 x 2 cells, each containing
eight perimeter vertices surrounding a central vertex:

    Default Topology        North Stitched

    0-----1-----2           0-----------2
    | \   |   / |           | \       / |
    |   \ | /   |           |   \   /   |
    7-----C-----3           7-----C-----3
    |   / | \   |           |   / | \   |
    | /   |   \ |           | /   |   \ |
    6-----5-----4           6-----5-----4

Each consecutive pair of perimeter vertices forms a triangle with C.
Omitting vertex 1 replaces its two adjacent triangles with a single triangle
connecting vertices 0, C and 2.

The same operation applies independently to all four boundaries:

    Bit 0 = North
    Bit 1 = East
    Bit 2 = South
    Bit 3 = West

Four independently stitchable edges produce sixteen possible topologies.

Index Ranges
------------

All topologies are concatenated into a single shared index buffer. Each
topology has a range describing its first index and index count.

    +---------+---------+---------+-------------------+
    | Default | North   | East    | North-East ...    |
    +---------+---------+---------+-------------------+

    Index Count = 6 * N^2 - 3 * ( N / 2 ) * Stitched Edges

Ranges are measured in index elements, not bytes. They are used exclusively
for draw submission and do not participate in stitching generation.

For a 16 x 16 grid, all sixteen topologies occupy 47,616 bytes using 16-bit
indices. The vertex grid and index topologies are independent of physical
patch dimensions, elevation data and regional ownership.
===============================================================================
*/
class SIRTerrainGeometry
{
public:
private:
	SIRResourcePtr<SIRRenderStorageBuffer> m_pGeometryBuffer;
	SIRArray<SIRTerrainIndexRange, 16> m_szStitchRanges;

	uint32_t m_nCellsPerPatch;
};

#endif // __SIR_TERRAIN_GEOMETRY_H__
