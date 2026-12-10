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

#ifndef __SIR_TERRAIN_HEIGHTFIELD_H__
#define __SIR_TERRAIN_HEIGHTFIELD_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRTerrainTypes.h"

/*
===============================================================================
Terrain Heightmap

The heightmap describes terrain elevation independently of the geometry used
to render it. Geometry cells and heightmap sampling intervals are therefore
separate resolutions.

    N = Geometry cells per patch axis
    S = Heightmap sampling intervals per geometry cell

    Geometry Vertices = ( N + 1 )^2
    Heightmap Samples = ( N * S + 1 )^2

For a 16 x 16 geometry grid with eight heightmap intervals per cell:

    Geometry Grid  = 17 x 17 vertices
    Heightmap Tile = 129 x 129 samples

Geometry vertices directly address elevation samples using:

    Sample Coordinate = Grid Coordinate * S + Border Size

Each quadtree node has an associated elevation tile. Tiles have identical
sample dimensions within a terrain configuration, but their physical coverage
decreases with quadtree depth.

This forms a spatially tiled elevation hierarchy similar to a mipmap chain,
with independently streamable tiles at every resolution.

Coincident geometry vertices must reconstruct identical elevations across
tile, LOD and region boundaries. Stitching reconciles triangle topology but
cannot compensate for inconsistent decoded elevation values.

Optional border samples support filtering and normal reconstruction.

Logical tile identifiers remain independent of physical cache locations,
allowing elevation data to be loaded, evicted and relocated without modifying
the quadtree.
===============================================================================
*/
class SIRTerrainHeightfield
{
public:
	SIRTerrainHeightfield( uint32_t nWidth, uint32_t nHeight, std::vector<float> heights )
		: m_width( nWidth ),
		  m_height( nHeight ),
		  m_heights( std::move( heights ) )
	{
	}

	bool IsValid() const noexcept
	{
		return m_width >= 2 && m_height >= 2 && m_heights.size() == size_t( m_width ) * m_height;
	}

	float Sample( double u, double v ) const noexcept
	{
		const double x = std::clamp( u, 0.0, 1.0 ) * ( m_width - 1 );

		const double z = std::clamp( v, 0.0, 1.0 ) * ( m_height - 1 );

		const uint32_t x0 = uint32_t( x );
		const uint32_t z0 = uint32_t( z );
		const uint32_t x1 = std::min( x0 + 1, m_width - 1 );
		const uint32_t z1 = std::min( z0 + 1, m_height - 1 );

		const float tx = float( x - x0 );
		const float tz = float( z - z0 );

		const float h00 = GetHeight( x0, z0 );
		const float h10 = GetHeight( x1, z0 );
		const float h01 = GetHeight( x0, z1 );
		const float h11 = GetHeight( x1, z1 );

		const float a = h00 + ( h10 - h00 ) * tx;
		const float b = h01 + ( h11 - h01 ) * tx;

		return a + ( b - a ) * tz;
	}

	float GetHeight( uint32_t x, uint32_t z ) const noexcept
	{
		return m_heights[size_t( z ) * m_width + x];
	}

	void ComputeHeightBounds( SIRTerrainQuadTreeNode& node ) const noexcept
	{
		const double scale = 1.0 / ( 1u << node.m_depth );

		const uint32_t x0 = uint32_t( std::floor( node.m_x * scale * ( m_width - 1 ) ) );

		const uint32_t z0 = uint32_t( std::floor( node.m_z * scale * ( m_height - 1 ) ) );

		const uint32_t x1 = uint32_t( std::ceil( ( node.m_x + 1 ) * scale * ( m_width - 1 ) ) );

		const uint32_t z1 = uint32_t( std::ceil( ( node.m_z + 1 ) * scale * ( m_height - 1 ) ) );

		node.m_minHeight = GetHeight( x0, z0 );
		node.m_maxHeight = node.m_minHeight;

		for ( uint32_t z = z0; z <= z1; ++z ) {
			for ( uint32_t x = x0; x <= x1; ++x ) {
				const float h = GetHeight( x, z );

				node.m_minHeight = std::min( node.m_minHeight, h );

				node.m_maxHeight = std::max( node.m_maxHeight, h );
			}
		}
	}

	void ExtractTile( const SIRTerrainQuadTreeNode& node, uint32_t nCells, std::vector<float>& tile ) const
	{
		const uint32_t nStride = nCells + 1;
		const double scale = 1.0 / ( 1u << node.m_depth );

		tile.resize( size_t( nStride ) * nStride );

		for ( uint32_t z = 0; z <= nCells; ++z ) {
			for ( uint32_t x = 0; x <= nCells; ++x ) {
				const double u = ( node.m_x + double( x ) / nCells ) * scale;

				const double v = ( node.m_z + double( z ) / nCells ) * scale;

				tile[size_t( z ) * nStride + x] = Sample( u, v );
			}
		}
	}

private:
	uint32_t m_width;
	uint32_t m_height;

	std::vector<float> m_heights;
};

#endif // __SIR_TERRAIN_HEIGHTFIELD_H__
