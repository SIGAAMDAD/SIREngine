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

#include <Terrain/Data/SIRTerrainRegionCatalog.h>

#include <stdio.h>

#define CHECK( expression )                                                                                                                \
	do {                                                                                                                                   \
		if ( !( expression ) ) {                                                                                                           \
			fprintf( stderr, "Terrain catalog assertion failed: %s at line %d\n", #expression, __LINE__ );                                 \
			return 1;                                                                                                                      \
		}                                                                                                                                  \
	} while ( false )

int main( void )
{
	SIRTerrainRegionCatalog catalog;
	SIRTerrainRegionHandle handle = {};
	SIRTerrainRegionDescriptor descriptor = { -4, 9, 2, -10.0f, 100.0f, 1 };
	CHECK( catalog.getCapacity() == 0 );
	CHECK( catalog.upsert( descriptor, handle ) == TerrainCatalogNotInitialized );
	CHECK( !catalog.initialize( nullptr, 4 ) );
	SIRTerrainRegionCatalogEntry badStorage[3] = {};
	CHECK( !catalog.initialize( badStorage, 3 ) );
	SIRTerrainRegionCatalogEntry storage[4] = {};
	CHECK( catalog.initialize( storage, 4 ) );
	CHECK( !catalog.initialize( storage, 4 ) );
	CHECK( catalog.getCount() == 0 && catalog.getCapacity() == 4 );
	CHECK( catalog.upsert( descriptor, handle ) == TerrainCatalogSuccess );
	CHECK( catalog.getCount() == 1 );
	SIRTerrainRegionDescriptor found = {};
	SIRTerrainRegionHandle foundHandle = {};
	CHECK( catalog.find( { -4, 9 }, found, foundHandle ) == TerrainCatalogSuccess );
	CHECK( found.nRevision == 1 && foundHandle.nSlot == handle.nSlot && foundHandle.nGeneration == handle.nGeneration );
	CHECK( catalog.find( handle, found ) == TerrainCatalogSuccess );
	CHECK( catalog.upsert( descriptor, foundHandle ) == TerrainCatalogSuccess );
	CHECK( foundHandle.nGeneration == handle.nGeneration );
	const SIRTerrainRegionHandle oldHandle = handle;
	descriptor.nRevision = 2;
	CHECK( catalog.upsert( descriptor, handle ) == TerrainCatalogSuccess );
	CHECK( catalog.getCount() == 1 && handle.nGeneration != oldHandle.nGeneration );
	CHECK( catalog.find( oldHandle, found ) == TerrainCatalogStaleHandle );
	CHECK( catalog.erase( oldHandle ) == TerrainCatalogStaleHandle );
	descriptor.nRevision = 1;
	CHECK( catalog.upsert( descriptor, foundHandle ) == TerrainCatalogStaleRevision );
	descriptor.nRevision = 2;
	descriptor.fMaxHeight = 101.0f;
	CHECK( catalog.upsert( descriptor, foundHandle ) == TerrainCatalogRevisionConflict );
	descriptor.fMaxHeight = 100.0f;

	SIRTerrainRegionHandle handles[4] = { handle };
	for ( int32_t iIndex = 1; iIndex < 4; ++iIndex ) {
		const SIRTerrainRegionDescriptor next = { iIndex, -iIndex, 2, 0.0f, 1.0f, 1 };
		CHECK( catalog.upsert( next, handles[iIndex] ) == TerrainCatalogSuccess );
	}
	CHECK( catalog.getCount() == 4 );
	const SIRTerrainRegionDescriptor extra = { 100, -100, 2, 0.0f, 1.0f, 1 };
	CHECK( catalog.upsert( extra, foundHandle ) == TerrainCatalogFull );
	CHECK( catalog.find( { 100, -100 }, found, foundHandle ) == TerrainCatalogNotFound );
	CHECK( catalog.erase( handles[1] ) == TerrainCatalogSuccess );
	CHECK( catalog.getCount() == 3 );
	CHECK( catalog.find( handles[1], found ) == TerrainCatalogStaleHandle );
	CHECK( catalog.upsert( extra, foundHandle ) == TerrainCatalogSuccess );
	CHECK( catalog.getCount() == 4 );
	CHECK( catalog.find( { 100, -100 }, found, foundHandle ) == TerrainCatalogSuccess );
	CHECK( catalog.find( { -4, 9 }, found, foundHandle ) == TerrainCatalogSuccess );
	CHECK( catalog.find( { 2, -2 }, found, foundHandle ) == TerrainCatalogSuccess );
	CHECK( catalog.find( { 3, -3 }, found, foundHandle ) == TerrainCatalogSuccess );
	const SIRTerrainRegionHandle beforeReset = handle;
	catalog.reset();
	CHECK( catalog.getCount() == 0 );
	CHECK( catalog.find( beforeReset, found ) == TerrainCatalogStaleHandle );
	CHECK( catalog.find( { -4, 9 }, found, foundHandle ) == TerrainCatalogNotFound );
	descriptor.nRevision = 0;
	CHECK( catalog.upsert( descriptor, foundHandle ) == TerrainCatalogInvalidArgument );
	return 0;
}
