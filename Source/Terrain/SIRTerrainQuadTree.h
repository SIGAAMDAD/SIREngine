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

#ifndef __SIR_TERRAIN_QUADTREE_H__
#define __SIR_TERRAIN_QUADTREE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRTerrainTypes.h"
#include <Core/Containers/Sequences/SIRVector.h>

/*
===============================================================================
Terrain QuadTree

Each node represents a square portion of a terrain region. Internal nodes
contain four children covering the quadrants of their parent's area.

              Parent
        +---------------+
        |   0   |   1   |
        |-------+-------|
        |   2   |   3   |
        +---------------+

Child coordinates are reconstructed as:

    Child X = Parent X * 2 + ( Quadrant & 1 )
    Child Z = Parent Z * 2 + ( Quadrant >> 1 )

A complete quadtree stored in breadth-first order requires no child pointers:

    First Child = Parent Index * 4 + 1
    Parent      = ( Child Index - 1 ) / 4
    Node Count  = ( 4^( MaxDepth + 1 ) - 1 ) / 3

Each node describes:

    - Minimum and maximum elevation for conservative visibility bounds.
    - Geometric error relative to the source terrain surface.
    - Logical heightmap tile representing its spatial extent.

Internal nodes retain their own elevation representations so that they can
be rendered independently of their descendants.

The selected nodes form a non-overlapping representation of the region.
Adjacent selected nodes must satisfy the 2:1 resolution restriction before
their stitching configurations are determined.
===============================================================================
*/
class SIRTerrainQuadTree
{
public:
	void Build( const SIRTerrainLayout& layout, const SIRTerrainHeightfield& heightfield )
	{
		m_layout = layout;
		m_nodes.clear();

		const size_t nNodeCount = ( ( uint64_t( 1 ) << ( 2 * ( layout.m_maxDepth + 1 ) ) ) - 1 ) / 3;

		m_nodes.reserve( nNodeCount );
		m_nodes.push_back( SIRTerrainQuadTreeNode{} );

		// Build breadth-first.
		for ( size_t i = 0; i < m_nodes.size(); ++i ) {
			const SIRTerrainQuadTreeNode parent = m_nodes[i];

			if ( parent.m_depth == layout.m_maxDepth ) {
				heightfield.ComputeHeightBounds( m_nodes[i] );
				continue;
			}

			m_nodes[i].m_firstChild = uint32_t( m_nodes.size() );

			for ( uint32_t quadrant = 0; quadrant < 4; ++quadrant ) {
				SIRTerrainQuadTreeNode child{};

				child.m_x = uint16_t( parent.m_x * 2 + ( quadrant & 1 ) );

				child.m_z = uint16_t( parent.m_z * 2 + ( quadrant >> 1 ) );

				child.m_depth = parent.m_depth + 1;

				m_nodes.push_back( child );
			}
		}

		// Propagate conservative height bounds upwards.
		for ( size_t i = m_nodes.size(); i-- > 0; ) {
			SIRTerrainQuadTreeNode& node = m_nodes[i];

			if ( node.IsLeaf() ) {
				continue;
			}

			const uint32_t first = node.m_firstChild;

			node.m_minHeight = m_nodes[first].m_minHeight;
			node.m_maxHeight = m_nodes[first].m_maxHeight;

			for ( uint32_t j = 1; j < 4; ++j ) {
				const SIRTerrainQuadTreeNode& child = m_nodes[first + j];

				node.m_minHeight = std::min( node.m_minHeight, child.m_minHeight );

				node.m_maxHeight = std::max( node.m_maxHeight, child.m_maxHeight );
			}
		}
	}

	float GetPatchSize( uint32_t depth ) const noexcept
	{
		return m_layout.m_regionSize / ( 1u << depth );
	}

	float GetCellSize( uint32_t depth ) const noexcept
	{
		return GetPatchSize( depth ) / m_layout.m_cellsPerPatch;
	}

	uint32_t FindNode( uint32_t x, uint32_t z, uint32_t depth ) const noexcept
	{
		if ( depth > m_layout.m_maxDepth ) {
			return SIRTerrainQuadTreeNode::InvalidChild;
		}

		const uint32_t nSide = 1u << depth;

		if ( x >= nSide || z >= nSide || m_nodes.empty() ) {
			return SIRTerrainQuadTreeNode::InvalidChild;
		}

		uint32_t index = 0;

		for ( uint32_t level = depth; level > 0; --level ) {
			const uint32_t bit = level - 1;

			const uint32_t quadrant = ( ( x >> bit ) & 1u ) | ( ( ( z >> bit ) & 1u ) << 1 );

			index = m_nodes[index].m_firstChild + quadrant;
		}

		return index;
	}

	const SIRTerrainQuadTreeNode& GetNode( uint32_t index ) const noexcept
	{
		return m_nodes[index];
	}

	const SIRTerrainLayout& GetLayout() const noexcept
	{
		return m_layout;
	}

	const std::vector<SIRTerrainQuadTreeNode>& GetNodes() const noexcept
	{
		return m_nodes;
	}

private:
	SIRTerrainLayout m_layout{};
	std::vector<SIRTerrainQuadTreeNode> m_nodes;
};

#endif // __SIR_TERRAIN_QUADTREE_H__
