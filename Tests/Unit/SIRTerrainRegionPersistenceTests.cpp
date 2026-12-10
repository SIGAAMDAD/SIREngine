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

#include <Core/Platform/Shared/File/SIRPlatformFileSystem.h>
#include <Terrain/Integration/SIRTerrainRegionPersistence.h>

#include <stdio.h>
#include <string.h>
#include <vector>

#define CHECK( expression )                                                                                                                \
	do {                                                                                                                                   \
		if ( !( expression ) ) {                                                                                                           \
			fprintf( stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #expression );                                                     \
			return 1;                                                                                                                      \
		}                                                                                                                                  \
	} while ( false )

int main( void )
{
	static const char *pszTarget = "sir-terrain-persistence-roundtrip.bundle";
	static const char *pszStage = "sir-terrain-persistence-roundtrip.stage";
	( void )SIRPlatformFileSystem::removeFile( pszTarget );
	( void )SIRPlatformFileSystem::removeFile( pszStage );

	const float szHeights[4] = { -10.0f, 0.0f, 2.0f, 9.0f };
	SIRTerrainRegionDescriptor descriptor = { -3, 7, 2, -10.0f, 9.0f, 1 };
	std::vector<uint8_t> encoded( SIRTerrainHeightfieldCodec::getEncodedByteCount( descriptor.nResolution ) );
	CHECK( SIRTerrainHeightfieldCodec::encode( descriptor, { szHeights, 4 }, { encoded.data(), encoded.size() } ) ==
	       TerrainCodecSuccess );
	const SIRTerrainConstByteSpan region = { encoded.data(), encoded.size() };
	size_t nBytes = 0;
	CHECK( SIRTerrainRegionBundle::measure( &region, 1, nBytes ) == TerrainBundleSuccess );
	std::vector<uint8_t> bundle( nBytes );
	size_t nWritten = 0;
	CHECK( SIRTerrainRegionBundle::write( &region, 1, { bundle.data(), bundle.size() }, nWritten ) == TerrainBundleSuccess );
	CHECK( nWritten == nBytes );
	const SIRTerrainConstByteSpan packed = { bundle.data(), bundle.size() };
	std::vector<uint8_t> scratch( bundle.size() );
	SIRTerrainRegionBundleView view = {};
	size_t nLoaded = 999;

	CHECK( SIRTerrainRegionPersistence::load( pszTarget, { scratch.data(), scratch.size() }, view, nLoaded ) ==
	       TerrainPersistenceNotFound );
	CHECK( nLoaded == 999 && !view.pBytes );
	CHECK( SIRTerrainRegionPersistence::saveAtomic( nullptr, pszStage, packed ) == TerrainPersistenceInvalidArgument );
	CHECK( SIRTerrainRegionPersistence::saveAtomic( pszTarget, pszTarget, packed ) == TerrainPersistenceInvalidArgument );
	CHECK( SIRTerrainRegionPersistence::saveAtomic( pszTarget, pszStage, { bundle.data(), bundle.size() - 1 } ) ==
	       TerrainPersistenceInvalidBundle );
	CHECK( SIRTerrainRegionPersistence::saveAtomic( pszTarget, pszStage, packed ) == TerrainPersistenceSuccess );

	std::vector<uint8_t> shortScratch( bundle.size() - 1, 0xA5 );
	CHECK( SIRTerrainRegionPersistence::load( pszTarget, { shortScratch.data(), shortScratch.size() }, view, nLoaded ) ==
	       TerrainPersistenceBufferTooSmall );
	CHECK( nLoaded == 999 && !view.pBytes && shortScratch[0] == 0xA5 );
	CHECK( SIRTerrainRegionPersistence::load( pszTarget, { scratch.data(), scratch.size() }, view, nLoaded ) ==
	       TerrainPersistenceSuccess );
	CHECK( nLoaded == nBytes && view.pBytes == scratch.data() && view.nRegionCount == 1 );
	CHECK( memcmp( scratch.data(), bundle.data(), bundle.size() ) == 0 );
	SIRTerrainConstByteSpan found = {};
	CHECK( SIRTerrainRegionBundle::find( view, -3, 7, found ) == TerrainBundleSuccess );
	CHECK( found.nCapacity == encoded.size() && memcmp( found.pData, encoded.data(), encoded.size() ) == 0 );

	SIRPlatformFile existingStage;
	CHECK( existingStage.open( pszStage, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenExclusive ) ) == SIRFileResult::FileOk );
	const uint8_t nMarker = 0xBD;
	uint64_t nTransferred = 0;
	CHECK( existingStage.writeAt( 0, &nMarker, 1, &nTransferred ) == SIRFileResult::FileOk && nTransferred == 1 );
	CHECK( existingStage.close() == SIRFileResult::FileOk );
	CHECK( SIRTerrainRegionPersistence::saveAtomic( pszTarget, pszStage, packed ) == TerrainPersistenceStagingExists );
	CHECK( SIRTerrainRegionPersistence::load( pszTarget, { scratch.data(), scratch.size() }, view, nLoaded ) ==
	       TerrainPersistenceSuccess );
	SIRPlatformFile stageReader;
	CHECK( stageReader.open( pszStage, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) ) == SIRFileResult::FileOk );
	uint8_t nStageByte = 0;
	CHECK( stageReader.readAt( 0, &nStageByte, 1, &nTransferred ) == SIRFileResult::FileOk && nStageByte == nMarker );
	CHECK( stageReader.close() == SIRFileResult::FileOk );
	CHECK( SIRPlatformFileSystem::removeFile( pszStage ) == SIRFileResult::FileOk );

	std::vector<uint8_t> invalid = bundle;
	invalid[invalid.size() - 1] ^= 1;
	CHECK( SIRTerrainRegionPersistence::saveAtomic( pszTarget, pszStage, { invalid.data(), invalid.size() } ) ==
	       TerrainPersistenceInvalidBundle );
	CHECK( SIRTerrainRegionPersistence::load( pszTarget, { scratch.data(), scratch.size() }, view, nLoaded ) ==
	       TerrainPersistenceSuccess );
	CHECK( memcmp( scratch.data(), bundle.data(), bundle.size() ) == 0 );

	SIRPlatformFile corrupt;
	CHECK( corrupt.open( pszTarget, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) ) == SIRFileResult::FileOk );
	const uint8_t nCorruption = ( uint8_t )( bundle.back() ^ 1 );
	CHECK( corrupt.writeAt( bundle.size() - 1, &nCorruption, 1, &nTransferred ) == SIRFileResult::FileOk && nTransferred == 1 );
	CHECK( corrupt.close() == SIRFileResult::FileOk );
	const SIRTerrainRegionBundleView lastView = view;
	nLoaded = 999;
	CHECK( SIRTerrainRegionPersistence::load( pszTarget, { scratch.data(), scratch.size() }, view, nLoaded ) ==
	       TerrainPersistenceInvalidBundle );
	CHECK( view.pBytes == lastView.pBytes && view.nRegionCount == 1 && nLoaded == 999 );

	const float szReplacementHeights[4] = { 9.0f, 4.0f, 0.0f, -10.0f };
	descriptor.nRevision = 2;
	CHECK( SIRTerrainHeightfieldCodec::encode( descriptor, { szReplacementHeights, 4 }, { encoded.data(), encoded.size() } ) ==
	       TerrainCodecSuccess );
	CHECK( SIRTerrainRegionBundle::write( &region, 1, { bundle.data(), bundle.size() }, nWritten ) == TerrainBundleSuccess );
	CHECK( SIRTerrainRegionPersistence::saveAtomic( pszTarget, pszStage, packed ) == TerrainPersistenceSuccess );
	CHECK( SIRTerrainRegionPersistence::load( pszTarget, { scratch.data(), scratch.size() }, view, nLoaded ) ==
	       TerrainPersistenceSuccess );
	CHECK( SIRTerrainRegionBundle::find( view, -3, 7, found ) == TerrainBundleSuccess );
	SIRTerrainRegionDescriptor loadedDescriptor = {};
	CHECK( SIRTerrainHeightfieldCodec::inspect( found, loadedDescriptor ) == TerrainCodecSuccess );
	CHECK( loadedDescriptor.nRevision == 2 );
	CHECK( SIRPlatformFileSystem::getFileInfo( pszStage, nullptr ) == SIRFileResult::FileInvalidArgument );
	CHECK( SIRPlatformFileSystem::removeFile( pszTarget ) == SIRFileResult::FileOk );
	CHECK( SIRPlatformFileSystem::removeFile( pszStage ) == SIRFileResult::FileNotFound );
	return 0;
}
