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

#include <Tools/ShaderCooker/Archive/SIRShaderArchive.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE( condition )                                                                                                               \
	do {                                                                                                                                   \
		if ( !( condition ) ) {                                                                                                            \
			fprintf( stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition );                                                              \
			abort();                                                                                                                       \
		}                                                                                                                                  \
	} while ( false )

static void testArchiveDedupAndRoundTrip( void ) noexcept
{
	const uint8_t szSpirv[8] = { 3, 2, 35, 7, 1, 2, 3, 4 };
	const uint8_t szSpirvOther[8] = { 3, 2, 35, 7, 5, 6, 7, 8 };
	SIRShaderArchiveStageInput szInputs[4] = {};
	szInputs[0] = { SIR_GRAPHICS_SHADER_SPIRV, SIR_GRAPHICS_STAGE_VERTEX, 15, szSpirv, sizeof( szSpirv ) };
	szInputs[1] = { SIR_GRAPHICS_SHADER_SPIRV, SIR_GRAPHICS_STAGE_FRAGMENT, 16, szSpirv, sizeof( szSpirv ) };
	szInputs[2] = { SIR_GRAPHICS_SHADER_SPIRV, SIR_GRAPHICS_STAGE_VERTEX, 17, szSpirvOther, sizeof( szSpirvOther ) };
	szInputs[3] = { SIR_GRAPHICS_SHADER_SPIRV, SIR_GRAPHICS_STAGE_VERTEX, 15, szSpirv, sizeof( szSpirv ) };
	const SIRShaderArchiveBuildDesc desc = { 400, SIR_SHADER_ARCHIVE_TARGET_ABI_V1, szInputs, 4 };
	SIRShaderArchiveBuildResult result = {};
	uint8_t szArchive[512] = {};
	REQUIRE( sirShaderArchiveBuild( desc, nullptr, 0, &result ) == SIRShaderCookResult::CapacityExceeded );
	REQUIRE( result.nUniqueCount == 2 );
	REQUIRE( result.nRequiredBytes == SIR_SHADER_ARCHIVE_HEADER_BYTES + 4 * 32 + 2 * 24 + 16 );
	uint8_t szBefore[512] = {};
	memcpy( szBefore, szArchive, sizeof( szArchive ) );
	REQUIRE( sirShaderArchiveBuild( desc, szArchive, result.nRequiredBytes - 1, &result ) == SIRShaderCookResult::CapacityExceeded );
	REQUIRE( memcmp( szBefore, szArchive, sizeof( szArchive ) ) == 0 );
	REQUIRE( sirShaderArchiveBuild( desc, szArchive, sizeof( szArchive ), &result ) == SIRShaderCookResult::Ok );
	REQUIRE( result.nManifestHash != 0 );
	REQUIRE( sirShaderArchiveValidate( szArchive, result.nRequiredBytes ) == SIRShaderCookResult::Ok );

	SIRShaderArchiveStageView first = {};
	SIRShaderArchiveStageView second = {};
	SIRShaderArchiveStageView third = {};
	SIRShaderArchiveStageView fourth = {};
	REQUIRE( sirShaderArchiveResolve( szArchive, result.nRequiredBytes, 0, &first ) == SIRShaderCookResult::Ok );
	REQUIRE( sirShaderArchiveResolve( szArchive, result.nRequiredBytes, 1, &second ) == SIRShaderCookResult::Ok );
	REQUIRE( sirShaderArchiveResolve( szArchive, result.nRequiredBytes, 2, &third ) == SIRShaderCookResult::Ok );
	REQUIRE( sirShaderArchiveResolve( szArchive, result.nRequiredBytes, 3, &fourth ) == SIRShaderCookResult::Ok );
	REQUIRE( first.pBytes == second.pBytes && first.pBytes == fourth.pBytes );
	REQUIRE( third.pBytes != first.pBytes );
	REQUIRE( first.nEntryPointHash == 15 && second.nEntryPointHash == 16 );
	REQUIRE( third.nByteCount == 8 && memcmp( third.pBytes, szSpirvOther, 8 ) == 0 );
	REQUIRE( sirShaderArchiveResolve( szArchive, result.nRequiredBytes, 4, &first ) == SIRShaderCookResult::InvalidArgument );
	const uint64_t nFirstManifest = result.nManifestHash;
	uint8_t szRepeat[512] = {};
	REQUIRE( sirShaderArchiveBuild( desc, szRepeat, sizeof( szRepeat ), &result ) == SIRShaderCookResult::Ok );
	REQUIRE( result.nManifestHash == nFirstManifest && memcmp( szRepeat, szArchive, ( size_t )result.nRequiredBytes ) == 0 );

	// Both the envelope checksum and per-blob hash are verified.
	szRepeat[result.nRequiredBytes - 1] ^= 1;
	REQUIRE( sirShaderArchiveValidate( szRepeat, result.nRequiredBytes ) == SIRShaderCookResult::InvalidArgument );
	szRepeat[result.nRequiredBytes - 1] ^= 1;
	szRepeat[28] ^= 1;
	REQUIRE( sirShaderArchiveValidate( szRepeat, result.nRequiredBytes ) == SIRShaderCookResult::InvalidArgument );
	szRepeat[28] ^= 1;
	szRepeat[52] = 2;
	REQUIRE( sirShaderArchiveValidate( szRepeat, result.nRequiredBytes ) == SIRShaderCookResult::InvalidArgument );
	szRepeat[52] = 1;
	szRepeat[64 + 16] = 255;
	REQUIRE( sirShaderArchiveValidate( szRepeat, result.nRequiredBytes ) == SIRShaderCookResult::InvalidArgument );
}

static void testArchiveRehash( uint8_t *pBytes, uint64_t nCount ) noexcept
{
	uint64_t nHash = 14695981039346656037ULL;
	for ( uint64_t iByte = 0; iByte < nCount; ++iByte ) {
		const uint8_t nByte = iByte >= 44 && iByte < 52 ? 0 : pBytes[iByte];
		nHash ^= nByte;
		nHash *= 1099511628211ULL;
	}
	for ( uint32_t iByte = 0; iByte < 8; ++iByte ) {
		pBytes[44 + iByte] = ( uint8_t )( nHash >> ( iByte * 8 ) );
	}
}

static void testArchiveOrphanedUnique( void ) noexcept
{
	const uint8_t szFirst[4] = { 1, 2, 3, 4 };
	const uint8_t szSecond[4] = { 5, 6, 7, 8 };
	const SIRShaderArchiveStageInput szInputs[2] = {
	    { SIR_GRAPHICS_SHADER_SPIRV, SIR_GRAPHICS_STAGE_VERTEX, 10, szFirst, sizeof( szFirst ) },
	    { SIR_GRAPHICS_SHADER_SPIRV, SIR_GRAPHICS_STAGE_FRAGMENT, 11, szSecond, sizeof( szSecond ) } };
	const SIRShaderArchiveBuildDesc desc = { 101, SIR_SHADER_ARCHIVE_TARGET_ABI_V1, szInputs, 2 };
	uint8_t szArchive[256] = {};
	SIRShaderArchiveBuildResult result = {};
	REQUIRE( sirShaderArchiveBuild( desc, szArchive, sizeof( szArchive ), &result ) == SIRShaderCookResult::Ok );
	REQUIRE( sirShaderArchiveValidate( szArchive, result.nRequiredBytes ) == SIRShaderCookResult::Ok );

	// Forge a self-consistent manifest where the second payload is orphaned.
	const uint32_t nSecondEntry = SIR_SHADER_ARCHIVE_HEADER_BYTES + SIR_SHADER_ARCHIVE_ENTRY_BYTES;
	memset( szArchive + nSecondEntry + 16, 0, 4 );
	memcpy( szArchive + nSecondEntry + 24, szArchive + SIR_SHADER_ARCHIVE_HEADER_BYTES + 24, 8 );
	testArchiveRehash( szArchive, result.nRequiredBytes );
	REQUIRE( sirShaderArchiveValidate( szArchive, result.nRequiredBytes ) == SIRShaderCookResult::InvalidArgument );
}

static void testArchiveDuplicateUnique( void ) noexcept
{
	const uint8_t szFirst[4] = { 1, 2, 3, 4 };
	const uint8_t szSecond[4] = { 5, 6, 7, 8 };
	const SIRShaderArchiveStageInput szInputs[2] = {
	    { SIR_GRAPHICS_SHADER_SPIRV, SIR_GRAPHICS_STAGE_VERTEX, 10, szFirst, sizeof( szFirst ) },
	    { SIR_GRAPHICS_SHADER_SPIRV, SIR_GRAPHICS_STAGE_FRAGMENT, 11, szSecond, sizeof( szSecond ) } };
	const SIRShaderArchiveBuildDesc desc = { 102, SIR_SHADER_ARCHIVE_TARGET_ABI_V1, szInputs, 2 };
	uint8_t szArchive[256] = {};
	SIRShaderArchiveBuildResult result = {};
	REQUIRE( sirShaderArchiveBuild( desc, szArchive, sizeof( szArchive ), &result ) == SIRShaderCookResult::Ok );
	REQUIRE( result.nUniqueCount == 2 );
	const uint32_t nFirstUnique = SIR_SHADER_ARCHIVE_HEADER_BYTES + 2 * SIR_SHADER_ARCHIVE_ENTRY_BYTES;
	const uint32_t nSecondUnique = nFirstUnique + SIR_SHADER_ARCHIVE_UNIQUE_BYTES;
	const uint32_t nPayload = nSecondUnique + SIR_SHADER_ARCHIVE_UNIQUE_BYTES;
	memcpy( szArchive + nPayload + sizeof( szFirst ), szArchive + nPayload, sizeof( szFirst ) );
	memcpy( szArchive + nSecondUnique + 16, szArchive + nFirstUnique + 16, 8 );
	memcpy( szArchive + SIR_SHADER_ARCHIVE_HEADER_BYTES + SIR_SHADER_ARCHIVE_ENTRY_BYTES + 24,
	        szArchive + SIR_SHADER_ARCHIVE_HEADER_BYTES + 24, 8 );
	testArchiveRehash( szArchive, result.nRequiredBytes );
	REQUIRE( sirShaderArchiveValidate( szArchive, result.nRequiredBytes ) == SIRShaderCookResult::InvalidArgument );
}

static void testArchiveBadInputs( void ) noexcept
{
	const uint8_t szBytes[4] = { 3, 2, 35, 7 };
	SIRShaderArchiveStageInput stage = { SIR_GRAPHICS_SHADER_SPIRV, SIR_GRAPHICS_STAGE_VERTEX, 13, szBytes, 4 };
	SIRShaderArchiveBuildDesc desc = { 51, SIR_SHADER_ARCHIVE_TARGET_ABI_V1, &stage, 1 };
	SIRShaderArchiveBuildResult result = {};
	uint8_t szArchive[512] = {};
	REQUIRE( sirShaderArchiveBuild( desc, szArchive, sizeof( szArchive ), nullptr ) == SIRShaderCookResult::InvalidArgument );
	desc.nArchiveId = 0;
	REQUIRE( sirShaderArchiveBuild( desc, szArchive, sizeof( szArchive ), &result ) == SIRShaderCookResult::InvalidArgument );
	desc.nArchiveId = 51;
	desc.nTargetAbiVersion = 2;
	REQUIRE( sirShaderArchiveBuild( desc, szArchive, sizeof( szArchive ), &result ) == SIRShaderCookResult::InvalidArgument );
	desc.nTargetAbiVersion = 1;
	stage.eFormat = SIR_GRAPHICS_SHADER_FIXED_FUNCTION;
	REQUIRE( sirShaderArchiveBuild( desc, szArchive, sizeof( szArchive ), &result ) == SIRShaderCookResult::InvalidArgument );
	stage.eFormat = SIR_GRAPHICS_SHADER_SPIRV;
	stage.nStageMask = 3;
	REQUIRE( sirShaderArchiveBuild( desc, szArchive, sizeof( szArchive ), &result ) == SIRShaderCookResult::InvalidArgument );
	stage.nStageMask = SIR_GRAPHICS_STAGE_VERTEX;
	stage.pBytes = nullptr;
	REQUIRE( sirShaderArchiveBuild( desc, szArchive, sizeof( szArchive ), &result ) == SIRShaderCookResult::InvalidArgument );
	stage.pBytes = szBytes;
	stage.nByteCount = 0;
	REQUIRE( sirShaderArchiveBuild( desc, szArchive, sizeof( szArchive ), &result ) == SIRShaderCookResult::InvalidArgument );
	stage.nByteCount = UINT32_MAX;
	REQUIRE( sirShaderArchiveBuild( desc, szArchive, sizeof( szArchive ), &result ) == SIRShaderCookResult::CapacityExceeded );
	stage.nByteCount = 4;
	REQUIRE( sirShaderArchiveValidate( nullptr, 0 ) == SIRShaderCookResult::InvalidArgument );
	REQUIRE( sirShaderArchiveResolve( szArchive, 0, 0, nullptr ) == SIRShaderCookResult::InvalidArgument );
	REQUIRE( sirShaderArchiveBuild( desc, szArchive, sizeof( szArchive ), &result ) == SIRShaderCookResult::Ok );
	REQUIRE( sirShaderArchiveValidate( szArchive, result.nRequiredBytes - 1 ) == SIRShaderCookResult::InvalidArgument );
}

int main( void )
{
	testArchiveDedupAndRoundTrip();
	testArchiveOrphanedUnique();
	testArchiveDuplicateUnique();
	testArchiveBadInputs();
	return 0;
}
