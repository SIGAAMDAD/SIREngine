#include "SIRTerrainCooker.h"
#include "Terrain/SIRTerrainCooker.h"

void SIRTerrainCooker::bakeGeometry( uint32_t nCells ) noexcept
{
	if ( nCells < 2 || nCells > 254 || ( nCells & 1 ) ) {
		return false;
	}

	const uint32_t nStride = nCells + 1;

	SIRVector<SIRTerrainVertex> vertices;
	SIRVector<uint16_t> indices;

	SIRTerrainGeometryHeader header{};

	header.m_magic = TERRAIN_GEOMETRY_MAGIC;
	header.m_version = TERRAIN_GEOMETRY_VERSION;
	header.m_cellsPerPatch = nCells;

	vertices.Reserve( nStride * nStride );

	indices.Reserve( 96 * nCells * nCells - 48 * nCells );

	// Generate the reusable flat grid.
	for ( uint32_t z = 0; z < nStride; ++z ) {
		for ( uint32_t x = 0; x < nStride; ++x ) {
			vertices.PushBack( SIRTerrainVertex{ uint16_t( x ), uint16_t( z ) } );
		}
	}

	// Generate every stitching permutation.
	for ( uint32_t mask = 0; mask < TERRAIN_STITCH_VARIANT_COUNT; ++mask ) {
		SIRTerrainIndexRange& range = header.m_stitchRanges[mask];

		range.m_firstIndex = indices.Size();

		for ( uint32_t z = 0; z < nCells; z += 2 ) {
			for ( uint32_t x = 0; x < nCells; x += 2 ) {
				const uint32_t base = z * nStride + x;
				const uint32_t center = base + nStride + 1;

				const uint32_t perimeter[8] = {
					base, base + 1, base + 2, base + nStride + 2, base + nStride * 2 + 2, base + nStride * 2 + 1, base + nStride * 2, base + nStride };

				uint32_t edgeMask = 0;

				if ( z == 0 ) {
					edgeMask |= TerrainStitch_North;
				}

				if ( x + 2 == nCells ) {
					edgeMask |= TerrainStitch_East;
				}

				if ( z + 2 == nCells ) {
					edgeMask |= TerrainStitch_South;
				}

				if ( x == 0 ) {
					edgeMask |= TerrainStitch_West;
				}

				edgeMask &= mask;

				uint16_t ring[8];
				uint32_t nRingCount = 0;

				// Collapse intermediate boundary vertices.
				for ( uint32_t i = 0; i < 8; ++i ) {
					if ( i & 1 ) {
						if ( edgeMask & ( 1u << ( i >> 1 ) ) ) {
							continue;
						}
					}

					ring[nRingCount++] = uint16_t( perimeter[i] );
				}

				// Generate stitched triangle fan.
				for ( uint32_t i = 0; i < nRingCount; ++i ) {
					indices.PushBack( uint16_t( center ) );
					indices.PushBack( ring[( i + 1 ) % nRingCount] );
					indices.PushBack( ring[i] );
				}
			}
		}

		range.m_indexCount = indices.Size() - range.m_firstIndex;
	}

	header.m_vertexCount = vertices.Size();
	header.m_indexCount = indices.Size();

	/*
    // Serialize the geometry resource.
    file.Write( &header, sizeof( header ) );

    file.Write(
        vertices.Data(),
        vertices.Size() * sizeof( SIRTerrainVertex )
    );

    file.Write(
        indices.Data(),
        indices.Size() * sizeof( uint16_t )
    );
	*/

	return true;
}