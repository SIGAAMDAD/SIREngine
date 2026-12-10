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

#include <Terrain/Data/SIRTerrainHeightfieldCodec.h>

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#define CHECK( expression )                                                                                                                \
	do {                                                                                                                                   \
		if ( !( expression ) ) {                                                                                                           \
			fprintf( stderr, "Terrain codec assertion failed: %s at line %d\n", #expression, __LINE__ );                                   \
			return 1;                                                                                                                      \
		}                                                                                                                                  \
	} while ( false )

int main( void )
{
	SIRTerrainRegionDescriptor descriptor = { -8, 13, 2, -100.0f, 900.0f, 42 };
	float szHeights[4] = { -100.0f, 0.0f, 900.0f, 1200.0f };
	const size_t nBytes = SIRTerrainHeightfieldCodec::getEncodedByteCount( 2 );
	CHECK( nBytes == 72 );
	CHECK( SIRTerrainHeightfieldCodec::getEncodedByteCount( 0 ) == 0 );
	CHECK( SIRTerrainHeightfieldCodec::getEncodedByteCount( 4097 ) == 0 );
	std::vector<uint8_t> output( nBytes, 0 );
	SIRTerrainMutableByteSpan writable = { output.data(), output.size() };
	SIRTerrainConstHeightSpan heights = { szHeights, 4 };
	CHECK( SIRTerrainHeightfieldCodec::encode( descriptor, heights, writable ) == TerrainCodecSuccess );
	CHECK( output[0] == 'S' && output[1] == 'T' && output[2] == 'H' && output[3] == 'F' );
	CHECK( output[12] == 248 && output[13] == 255 );
	CHECK( output[64] == 0 && output[65] == 0 && output[68] == 255 && output[69] == 255 );
	std::vector<uint8_t> identical( nBytes, 0 );
	SIRTerrainMutableByteSpan secondOutput = { identical.data(), identical.size() };
	CHECK( SIRTerrainHeightfieldCodec::encode( descriptor, heights, secondOutput ) == TerrainCodecSuccess );
	CHECK( output == identical );

	SIRTerrainRegionDescriptor readDescriptor = {};
	SIRTerrainConstByteSpan encoded = { output.data(), output.size() };
	CHECK( SIRTerrainHeightfieldCodec::inspect( encoded, readDescriptor, 42 ) == TerrainCodecSuccess );
	CHECK( readDescriptor.iRegionX == -8 && readDescriptor.iRegionZ == 13 );
	CHECK( readDescriptor.nRevision == 42 && readDescriptor.nResolution == 2 );
	float szDecoded[4] = {};
	SIRTerrainMutableHeightSpan decoded = { szDecoded, 4 };
	CHECK( SIRTerrainHeightfieldCodec::decode( encoded, readDescriptor, decoded, 42 ) == TerrainCodecSuccess );
	CHECK( szDecoded[0] == -100.0f && szDecoded[2] == 900.0f && szDecoded[3] == 900.0f );
	CHECK( fabsf( szDecoded[1] ) < 0.01f );

	readDescriptor.iRegionX = 1234;
	CHECK( SIRTerrainHeightfieldCodec::inspect( encoded, readDescriptor, 43 ) == TerrainCodecStaleRevision );
	CHECK( readDescriptor.iRegionX == 1234 );
	SIRTerrainMutableHeightSpan shortHeights = { szDecoded, 3 };
	CHECK( SIRTerrainHeightfieldCodec::decode( encoded, readDescriptor, shortHeights ) == TerrainCodecBufferTooSmall );
	CHECK( readDescriptor.iRegionX == 1234 );
	SIRTerrainMutableByteSpan shortOutput = { output.data(), nBytes - 1 };
	CHECK( SIRTerrainHeightfieldCodec::encode( descriptor, heights, shortOutput ) == TerrainCodecBufferTooSmall );
	SIRTerrainConstByteSpan truncated = { output.data(), nBytes - 1 };
	CHECK( SIRTerrainHeightfieldCodec::inspect( truncated, readDescriptor ) == TerrainCodecBufferTooSmall );
	SIRTerrainConstHeightSpan shortSource = { szHeights, 3 };
	CHECK( SIRTerrainHeightfieldCodec::encode( descriptor, shortSource, writable ) == TerrainCodecBufferTooSmall );
	float fNaN = NAN;
	szHeights[1] = fNaN;
	CHECK( SIRTerrainHeightfieldCodec::encode( descriptor, heights, writable ) == TerrainCodecNonfiniteHeight );
	szHeights[1] = 0.0f;
	descriptor.fMinHeight = NAN;
	CHECK( SIRTerrainHeightfieldCodec::encode( descriptor, heights, writable ) == TerrainCodecInvalidArgument );
	descriptor.fMinHeight = -100.0f;

	// Reject buffer aliases before mutating the encoded source, decoded output or descriptor.
	alignas( SIRTerrainRegionDescriptor ) uint8_t szAliased[128] = {};
	memcpy( szAliased, szHeights, sizeof( szHeights ) );
	CHECK( SIRTerrainHeightfieldCodec::encode( descriptor, { ( const float * )szAliased, 4 }, { szAliased, nBytes } ) ==
	       TerrainCodecInvalidArgument );
	CHECK( memcmp( szAliased, szHeights, sizeof( szHeights ) ) == 0 );
	memcpy( szAliased, output.data(), nBytes );
	CHECK( SIRTerrainHeightfieldCodec::decode( { szAliased, nBytes }, readDescriptor, { ( float * )( szAliased + 64 ), 4 } ) ==
	       TerrainCodecInvalidArgument );
	CHECK( memcmp( szAliased, output.data(), nBytes ) == 0 );
	CHECK( SIRTerrainHeightfieldCodec::inspect( { szAliased, nBytes }, *( SIRTerrainRegionDescriptor * )szAliased ) ==
	       TerrainCodecInvalidArgument );
	CHECK( memcmp( szAliased, output.data(), nBytes ) == 0 );
	CHECK( SIRTerrainHeightfieldCodec::decode( { szAliased, nBytes }, *( SIRTerrainRegionDescriptor * )szAliased, { szDecoded, 4 } ) ==
	       TerrainCodecInvalidArgument );
	CHECK( memcmp( szAliased, output.data(), nBytes ) == 0 );
	memcpy( szAliased, &descriptor, sizeof( descriptor ) );
	CHECK( SIRTerrainHeightfieldCodec::encode( *( const SIRTerrainRegionDescriptor * )szAliased, heights, { szAliased, nBytes } ) ==
	       TerrainCodecInvalidArgument );
	CHECK( memcmp( szAliased, &descriptor, sizeof( descriptor ) ) == 0 );
	CHECK( SIRTerrainHeightfieldCodec::decode( encoded, *( SIRTerrainRegionDescriptor * )szAliased, { ( float * )szAliased, 4 } ) ==
	       TerrainCodecInvalidArgument );

	// Exercise every short-circuit validation and non-mutating codec failure path.
	SIRTerrainRegionDescriptor invalidDescriptor = descriptor;
	invalidDescriptor.nRevision = 0;
	CHECK( !SIRTerrainHeightfieldCodec::isValidDescriptor( invalidDescriptor ) );
	invalidDescriptor = descriptor;
	invalidDescriptor.nResolution = 0;
	CHECK( !SIRTerrainHeightfieldCodec::isValidDescriptor( invalidDescriptor ) );
	invalidDescriptor = descriptor;
	invalidDescriptor.fMaxHeight = INFINITY;
	CHECK( !SIRTerrainHeightfieldCodec::isValidDescriptor( invalidDescriptor ) );
	invalidDescriptor = descriptor;
	invalidDescriptor.fMaxHeight = descriptor.fMinHeight;
	CHECK( !SIRTerrainHeightfieldCodec::isValidDescriptor( invalidDescriptor ) );
	invalidDescriptor = descriptor;
	invalidDescriptor.fMinHeight = -FLT_MAX;
	invalidDescriptor.fMaxHeight = FLT_MAX;
	CHECK( !SIRTerrainHeightfieldCodec::isValidDescriptor( invalidDescriptor ) );
	CHECK( SIRTerrainHeightfieldCodec::encode( descriptor, { nullptr, 4 }, writable ) == TerrainCodecInvalidArgument );
	CHECK( SIRTerrainHeightfieldCodec::encode( descriptor, heights, { nullptr, nBytes } ) == TerrainCodecInvalidArgument );
	CHECK( SIRTerrainHeightfieldCodec::inspect( { nullptr, nBytes }, readDescriptor ) == TerrainCodecInvalidArgument );
	CHECK( SIRTerrainHeightfieldCodec::inspect( { output.data(), 63 }, readDescriptor ) == TerrainCodecBufferTooSmall );
	CHECK( SIRTerrainHeightfieldCodec::decode( encoded, readDescriptor, { nullptr, 4 } ) == TerrainCodecInvalidArgument );

	std::vector<uint8_t> malformed = output;
	malformed[6] = 0;
	CHECK( SIRTerrainHeightfieldCodec::inspect( { malformed.data(), malformed.size() }, readDescriptor ) ==
	       TerrainCodecInvalidFormat );
	malformed = output;
	malformed[8] = 0;
	CHECK( SIRTerrainHeightfieldCodec::inspect( { malformed.data(), malformed.size() }, readDescriptor ) ==
	       TerrainCodecInvalidFormat );
	malformed = output;
	malformed[28] = 0;
	CHECK( SIRTerrainHeightfieldCodec::inspect( { malformed.data(), malformed.size() }, readDescriptor ) ==
	       TerrainCodecInvalidFormat );
	malformed = output;
	malformed[0] = '!';
	CHECK( SIRTerrainHeightfieldCodec::decode( { malformed.data(), malformed.size() }, readDescriptor, decoded ) ==
	       TerrainCodecInvalidFormat );
	malformed = output;
	malformed.push_back( 0 );
	CHECK( SIRTerrainHeightfieldCodec::inspect( { malformed.data(), malformed.size() }, readDescriptor ) ==
	       TerrainCodecInvalidFormat );
	float szLowHeight[4] = { -200.0f, 0.0f, 900.0f, 1200.0f };
	CHECK( SIRTerrainHeightfieldCodec::encode( descriptor, { szLowHeight, 4 }, secondOutput ) == TerrainCodecSuccess );
	CHECK( identical[64] == 0 && identical[65] == 0 );

	output[67] ^= 1;
	CHECK( SIRTerrainHeightfieldCodec::inspect( encoded, readDescriptor ) == TerrainCodecBadChecksum );
	output[67] ^= 1;
	output[48] = 1;
	CHECK( SIRTerrainHeightfieldCodec::inspect( encoded, readDescriptor ) == TerrainCodecInvalidFormat );
	output[48] = 0;
	output[4] = 2;
	CHECK( SIRTerrainHeightfieldCodec::inspect( encoded, readDescriptor ) == TerrainCodecUnsupportedVersion );
	output[4] = 1;
	output[36] = 7;
	CHECK( SIRTerrainHeightfieldCodec::inspect( encoded, readDescriptor ) == TerrainCodecInvalidFormat );
	output[36] = 8;
	output[12] ^= 1;
	CHECK( SIRTerrainHeightfieldCodec::inspect( encoded, readDescriptor ) == TerrainCodecBadChecksum );
	output[12] ^= 1;
	output[0] = '!';
	CHECK( SIRTerrainHeightfieldCodec::inspect( encoded, readDescriptor ) == TerrainCodecInvalidFormat );
	return 0;
}
