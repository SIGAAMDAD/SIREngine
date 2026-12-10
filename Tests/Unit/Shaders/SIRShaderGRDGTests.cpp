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

#include <Renderer/Shaders/SIRShaderGRDG.h>
#include <Renderer/Shaders/SIRShaderLibrary.h>

#include <atomic>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <malloc.h>
#endif

#define REQUIRE( condition )                                                                                                               \
	do {                                                                                                                                   \
		if ( !( condition ) ) {                                                                                                            \
			fprintf( stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition );                                                              \
			abort();                                                                                                                       \
		}                                                                                                                                  \
	} while ( false )

struct SIRShaderGRDGTestAllocator
{
	std::atomic<uint32_t> nOutstanding;
};
static void *testAllocate( void *pContext, uint64_t nBytes, uint32_t nAlignment, uint32_t nDomain ) noexcept
{
	( void )nDomain;
	if ( nBytes == 0 || nBytes > SIZE_MAX ) {
		return nullptr;
	}
	void *pMemory = nullptr;
#ifdef _WIN32
	pMemory = _aligned_malloc( ( size_t )nBytes, nAlignment );
#else
	const size_t nActual = nAlignment < sizeof( void * ) ? sizeof( void * ) : nAlignment;
	if ( posix_memalign( &pMemory, nActual, ( size_t )nBytes ) != 0 ) {
		return nullptr;
	}
#endif
	if ( pMemory != nullptr ) {
		( ( SIRShaderGRDGTestAllocator * )pContext )->nOutstanding.fetch_add( 1 );
	}
	return pMemory;
}

static void testFree( void *pContext, void *pData, uint64_t nBytes, uint32_t nAlignment, uint32_t nDomain ) noexcept
{
	( void )nBytes;
	( void )nAlignment;
	( void )nDomain;
	( ( SIRShaderGRDGTestAllocator * )pContext )->nOutstanding.fetch_sub( 1 );
#ifdef _WIN32
	_aligned_free( pData );
#else
	free( pData );
#endif
}

static uint64_t testHash( const uint8_t *pBytes, uint32_t nCount ) noexcept
{
	uint64_t nHash = 14695981039346656037ULL;
	for ( uint32_t iByte = 0; iByte < nCount; ++iByte ) {
		nHash ^= pBytes[iByte];
		nHash *= 1099511628211ULL;
	}
	return nHash;
}

static bool testCookShader( uint8_t *pBytes, uint32_t nCount, uint64_t nAssetId, uint64_t nSourceRevision ) noexcept
{
	if ( nCount < 120 ) {
		return false;
	}
	memset( pBytes, 0, nCount );
	for ( uint32_t iByte = 112; iByte < 120; ++iByte ) {
		pBytes[iByte] = ( uint8_t )( iByte + 11 );
	}
	SIRShaderStageRecord stage = {};
	stage.nStageMask = SIR_GRAPHICS_STAGE_VERTEX;
	stage.ePass = ShaderPassColor;
	stage.eFormat = SIR_GRAPHICS_SHADER_SPIRV;
	stage.nRequiredFeatures = SIR_GRAPHICS_FEATURE_GRAPHICS;
	stage.nBinaryHash = testHash( pBytes + 112, 8 );
	stage.nEntryPointHash = 17;
	stage.nPayloadOffset = 112;
	stage.nPayloadBytes = 8;
	if ( sirShaderBuildBindingSignature( pBytes + 112, 0, &stage.nBindingSignature ) != SIR_GRAPHICS_SUCCESS ||
	     sirShaderEncodeStage( stage, pBytes + 64, 48 ) != SIR_GRAPHICS_SUCCESS ) {
		return false;
	}
	SIRShaderPackageHeader header = {};
	header.nMagic = SIR_SHADER_PACKAGE_MAGIC;
	header.nSchema = SIR_SHADER_PACKAGE_SCHEMA;
	header.nHeaderBytes = 64;
	header.nTotalBytes = 120;
	header.nStageCount = 1;
	header.nBindingCount = 0;
	header.nStageOffset = 64;
	header.nBindingOffset = 112;
	header.nPayloadOffset = 112;
	header.nPayloadBytes = 8;
	header.nAssetId = nAssetId;
	header.nSourceRevision = nSourceRevision;
	header.nTargetFingerprint = 19;
	if ( sirShaderBuildManifestHash( header, pBytes + 64, 48, &header.nManifestHash ) != SIR_GRAPHICS_SUCCESS ) {
		return false;
	}
	return sirShaderEncodePackageHeader( header, pBytes, 64 ) == SIR_GRAPHICS_SUCCESS;
}

static bool testCookMaterial( uint8_t *pBytes, uint32_t nCount, uint64_t nAssetId, uint32_t iShaderDependency ) noexcept
{
	if ( nCount < 80 ) {
		return false;
	}
	memset( pBytes, 0, nCount );
	SIRShaderMaterialPassRecord pass = {};
	pass.nPass = ShaderPassColor;
	pass.iShaderDependency = iShaderDependency;
	pass.nRequiredFeatures =
	    iShaderDependency == SIR_SHADER_MATERIAL_NO_SHADER ? SIR_GRAPHICS_FEATURE_FIXED_FUNCTION : SIR_GRAPHICS_FEATURE_GRAPHICS;
	pass.nPermutationKey = 53;
	pass.nRenderStateHash = 29;
	if ( sirShaderEncodeMaterialPass( pass, pBytes + 48, 32 ) != SIR_GRAPHICS_SUCCESS ) {
		return false;
	}
	SIRShaderMaterialHeader header = {};
	header.nMagic = SIR_SHADER_MATERIAL_MAGIC;
	header.nSchema = SIR_SHADER_MATERIAL_SCHEMA;
	header.nHeaderBytes = 48;
	header.nTotalBytes = 80;
	header.nDependencyCount = iShaderDependency == SIR_SHADER_MATERIAL_NO_SHADER ? 0 : 2;
	header.nPassCount = 1;
	header.nAssetId = nAssetId;
	header.nSourceRevision = 9;
	if ( sirShaderBuildMaterialHash( header, pBytes + 48, 32, &header.nManifestHash ) != SIR_GRAPHICS_SUCCESS ) {
		return false;
	}
	return sirShaderEncodeMaterialHeader( header, pBytes, 48 ) == SIR_GRAPHICS_SUCCESS;
}

static void testSchemas( void ) noexcept
{
	uint8_t szMaterial[80] = {};
	REQUIRE( testCookMaterial( szMaterial, sizeof( szMaterial ), 66, 0 ) );
	REQUIRE( sirShaderValidateMaterial( szMaterial, sizeof( szMaterial ) ) == SIR_GRAPHICS_SUCCESS );
	SIRShaderMaterialHeader header = {};
	REQUIRE( sirShaderDecodeMaterialHeader( szMaterial, sizeof( szMaterial ), &header ) == SIR_GRAPHICS_SUCCESS );
	REQUIRE( header.nSourceRevision == 9 && header.nAssetId == 66 && header.nDependencyCount == 2 );
	SIRShaderMaterialPassRecord pass = {};
	REQUIRE( sirShaderDecodeMaterialPass( szMaterial + 48, 32, &pass ) == SIR_GRAPHICS_SUCCESS );
	REQUIRE( pass.iShaderDependency == 0 && pass.nRenderStateHash == 29 );
	szMaterial[78] ^= 1;
	REQUIRE( sirShaderValidateMaterial( szMaterial, sizeof( szMaterial ) ) == SIR_GRAPHICS_INVALID_ARGUMENT );
	szMaterial[78] ^= 1;
	REQUIRE( sirShaderValidateMaterial( szMaterial, 79 ) == SIR_GRAPHICS_INVALID_ARGUMENT );
	REQUIRE( sirShaderDecodeMaterialHeader( nullptr, 80, &header ) == SIR_GRAPHICS_INVALID_ARGUMENT );
	REQUIRE(
	    sirShaderEncodeMaterialPass( { ShaderPassCompute, SIR_SHADER_MATERIAL_NO_SHADER, SIR_GRAPHICS_FEATURE_FIXED_FUNCTION, 0, 0 },
		                             szMaterial, 32 ) == SIR_GRAPHICS_INVALID_ARGUMENT );
	REQUIRE( testCookMaterial( szMaterial, sizeof( szMaterial ), 66, SIR_SHADER_MATERIAL_NO_SHADER ) );
	REQUIRE( sirShaderValidateMaterial( szMaterial, sizeof( szMaterial ) ) == SIR_GRAPHICS_SUCCESS );
}

static void testGRDGPublication( void ) noexcept
{
	SIRShaderGRDGTestAllocator allocator = {};
	{
		SIRResourceGraphConfig config = {};
		config.m_Allocator = { &allocator, testAllocate, testFree };
		config.m_nMaxResources = 16;
		config.m_nMaxStaging = 8;
		config.m_nMaxProviderPins = 8;
		config.m_nMaxCommittedBytes = 1024 * 1024;
		config.m_nMaxDependencyEdges = 32;
		config.m_nMaxInvalidationEvents = 32;
		SIRResourceGraph graph( config );
		REQUIRE( graph.isReady() );
		SIRResourceGraphWriter *pWriter = graph.getWriter();
		REQUIRE( pWriter != nullptr );
		const SIRShaderGRDGFormats formats = { 41, 42, 43, 44 };
		const SIRResourceKey shaderKey = { 18, 41, 0 };
		const SIRResourceKey materialKey = { 66, 43, 0 };
		const SIRResourceKey optionalImageKey = { 911, 32, 0 };
		const SIRShaderPackageValidation validation = { SIR_GRAPHICS_SHADER_SPIRV, SIR_GRAPHICS_FEATURE_GRAPHICS };
		SIRShaderStagePins pinnedRevision = {};

		uint8_t szShader[120] = {};
		uint8_t szMaterial[80] = {};
		REQUIRE( testCookShader( szShader, sizeof( szShader ), 18, 37 ) );
		REQUIRE( testCookMaterial( szMaterial, sizeof( szMaterial ), 66, 0 ) );
		SIRShaderPublicationRequest shaderRequest = {};
		shaderRequest.key = shaderKey;
		shaderRequest.pBytes = szShader;
		shaderRequest.nBytes = sizeof( szShader );
		shaderRequest.eShaderFormat = SIR_GRAPHICS_SHADER_SPIRV;
		shaderRequest.nAvailableFeatures = SIR_GRAPHICS_FEATURE_GRAPHICS;
		SIRResourceHandle hShader = {};
		REQUIRE( sirShaderPublishPackage( *pWriter, formats, shaderRequest, &hShader ) == ResourceResultSuccess );
		REQUIRE( hShader.m_nTypeId == formats.nShaderTypeId );
		REQUIRE( graph.getStats().m_nUniqueChunks == 1 );

		SIRResourceDependency szDeps[2] = {};
		szDeps[0].m_Target = shaderKey;
		szDeps[0].m_eKind = ResourceEdgeKindRequired;
		szDeps[1].m_Target = optionalImageKey;
		szDeps[1].m_eKind = ResourceEdgeKindOptional;
		SIRShaderPublicationRequest materialRequest = {};
		materialRequest.key = materialKey;
		materialRequest.pBytes = szMaterial;
		materialRequest.nBytes = sizeof( szMaterial );
		materialRequest.pDependencies = szDeps;
		materialRequest.nDependencyCount = 2;
		SIRResourceHandle hMaterial = {};
		REQUIRE( sirShaderPublishMaterial( *pWriter, formats, materialRequest, &hMaterial ) == ResourceResultSuccess );
		REQUIRE( graph.getStats().m_nUniqueChunks == 2 );
		{
			SIRResourceReadScope scope( graph );
			SIRResourceView shaderView;
			SIRResourceView materialView;
			REQUIRE( graph.resolve( scope, hShader, &shaderView ) == ResourceResultSuccess );
			REQUIRE( graph.resolve( scope, hMaterial, &materialView ) == ResourceResultSuccess );
			SIRShaderPackageProjection shader = {};
			SIRShaderMaterialProjection material = {};
			REQUIRE( sirShaderProjectPackage( shaderView, formats, validation, &shader ) == ResourceResultSuccess );
			REQUIRE( shader.nGraphRevision == 1 && shader.header.nSourceRevision == 37 );
			REQUIRE( sirShaderProjectMaterial( materialView, formats, &material ) == ResourceResultSuccess );
			REQUIRE( material.nGraphRevision == 1 && material.header.nSourceRevision == 9 );
			SIRShaderLibraryContext context = { &graph, &scope, formats };
			SIRShaderResolveStageRequest stageRequest = {};
			stageRequest.ePass = ShaderPassColor;
			stageRequest.nStageMask = SIR_GRAPHICS_STAGE_VERTEX;
			stageRequest.validation = validation;
			SIRShaderResolvedStage resolved = {};
			REQUIRE( sirShaderResolveMaterialStage( context, material, stageRequest, &resolved ) == ResourceResultSuccess );
			REQUIRE( !resolved.bFixedFunction && resolved.hShader.m_nSlot == hShader.m_nSlot );
			REQUIRE( resolved.binary.m_nSize == 8 && resolved.binary.m_pData == shader.bytes.m_pData + 112 );
			REQUIRE( resolved.nShaderGraphRevision == 1 && resolved.nShaderSourceRevision == 37 );
			REQUIRE( sirShaderPinResolvedStage( context, resolved, 9, &pinnedRevision ) == ResourceResultSuccess );
			REQUIRE( pinnedRevision.bMaterialPinned && pinnedRevision.bShaderPinned );

			stageRequest.nStageMask = SIR_GRAPHICS_STAGE_FRAGMENT;
			REQUIRE( sirShaderResolveMaterialStage( context, material, stageRequest, &resolved ) ==
			         ResourceResultDependencyMissing );

			SIRShaderStageProjection stage = {};
			REQUIRE( sirShaderProjectStage( shader, 0, &stage ) == ResourceResultSuccess );
			REQUIRE( stage.binary.m_nSize == 8 && stage.stage.nStageMask == SIR_GRAPHICS_STAGE_VERTEX );
			SIRShaderMaterialPassRecord pass = {};
			REQUIRE( sirShaderProjectMaterialPass( material, ShaderPassColor, &pass ) == ResourceResultSuccess );
			REQUIRE( pass.iShaderDependency == 0 );
			REQUIRE( sirShaderProjectMaterialPass( material, ShaderPassShadow, &pass ) == ResourceResultDependencyMissing );

			SIRShaderDependencyRevision szRevisions[2] = {};
			SIRShaderMaterialSnapshot snapshot = { szRevisions, 1, 0, 0, 0 };
			REQUIRE( sirShaderSnapshotMaterial( graph, scope, material, &snapshot ) == ResourceResultOutOfBudget );
			REQUIRE( snapshot.nRequiredCount == 2 && szRevisions[0].key.m_nAssetId == 0 );
			snapshot.nCapacity = 2;
			REQUIRE( sirShaderSnapshotMaterial( graph, scope, material, &snapshot ) == ResourceResultSuccess );
			REQUIRE( szRevisions[0].bResident && szRevisions[0].nGraphRevision == 1 );
			REQUIRE( !szRevisions[1].bResident && szRevisions[1].key.m_nAssetId == 911 );
			const uint64_t nBefore = snapshot.nFingerprint;
			REQUIRE( sirShaderStampMaterialInvalidation( *pWriter, materialView, &snapshot ) == ResourceResultSuccess );
			REQUIRE( snapshot.nInvalidationSequence == 0 );
			REQUIRE( sirShaderPublishPackage( *pWriter, formats, shaderRequest, &hShader ) == ResourceResultStaleRevision );
			shaderRequest.nExpectedRevision = 1;
			REQUIRE( sirShaderPublishPackage( *pWriter, formats, shaderRequest, &hShader ) == ResourceResultSuccess );
			REQUIRE( graph.getStats().m_nUniqueChunks == 2 );
			REQUIRE( shader.nGraphRevision == 1 && shader.bytes.m_pData[112] == szShader[112] );
			REQUIRE( pWriter->collectRetired( 8 ) == 0 );

			SIRResourceView currentMaterialView;
			REQUIRE( graph.resolve( scope, hMaterial, &currentMaterialView ) == ResourceResultSuccess );
			SIRShaderMaterialProjection currentMaterial = {};
			REQUIRE( sirShaderProjectMaterial( currentMaterialView, formats, &currentMaterial ) == ResourceResultSuccess );
			SIRShaderMaterialSnapshot updated = { szRevisions, 2, 0, 0, 0 };
			REQUIRE( sirShaderSnapshotMaterial( graph, scope, currentMaterial, &updated ) == ResourceResultSuccess );
			REQUIRE( updated.nFingerprint != nBefore && szRevisions[0].nGraphRevision == 2 );
			REQUIRE( sirShaderStampMaterialInvalidation( *pWriter, currentMaterialView, &updated ) == ResourceResultSuccess );
			REQUIRE( updated.nInvalidationSequence != 0 );
		}
		REQUIRE( pWriter->collectRetired( 8 ) == 0 );
		REQUIRE( sirShaderReleaseStagePins( graph, &pinnedRevision ) == ResourceResultSuccess );
		REQUIRE( !pinnedRevision.bMaterialPinned && !pinnedRevision.bShaderPinned );
		REQUIRE( sirShaderReleaseStagePins( graph, &pinnedRevision ) == ResourceResultInvalidArgument );
		REQUIRE( pWriter->collectRetired( 8 ) >= 1 );
		// An arriving optional image changes dependency fingerprints without
		// republishing the material's canonical composition bytes.
		SIRResourcePublication image = {};
		image.m_Key = optionalImageKey;
		image.m_eKind = ResourceKindImage;
		image.m_nSchemaVersion = 1;
		image.m_nFormatId = 12;
		SIRResourceHandle hImage = {};
		REQUIRE( pWriter->publish( image, &hImage ) == ResourceResultSuccess );
		{
			SIRResourceReadScope scope( graph );
			SIRResourceView materialView;
			REQUIRE( graph.resolve( scope, hMaterial, &materialView ) == ResourceResultSuccess );
			SIRShaderMaterialProjection material = {};
			REQUIRE( sirShaderProjectMaterial( materialView, formats, &material ) == ResourceResultSuccess );
			SIRShaderDependencyRevision szRevisions[2] = {};
			SIRShaderMaterialSnapshot snapshot = { szRevisions, 2, 0, 0, 0 };
			REQUIRE( sirShaderSnapshotMaterial( graph, scope, material, &snapshot ) == ResourceResultSuccess );
			REQUIRE( szRevisions[1].bResident && szRevisions[1].eKind == ResourceKindImage );
			REQUIRE( szRevisions[0].nGraphRevision == 2 && material.nGraphRevision == 1 );
		}
		materialRequest.nExpectedRevision = 0;
		REQUIRE( sirShaderPublishMaterial( *pWriter, formats, materialRequest, &hMaterial ) == ResourceResultStaleRevision );
		szMaterial[79] ^= 0x77;
		materialRequest.nExpectedRevision = 1;
		REQUIRE( sirShaderPublishMaterial( *pWriter, formats, materialRequest, &hMaterial ) == ResourceResultInvalidFormat );
		szMaterial[79] ^= 0x77;
		REQUIRE( sirShaderPublishMaterial( *pWriter, formats, materialRequest, &hMaterial ) == ResourceResultSuccess );
		REQUIRE( graph.getStats().m_nUniqueChunks == 3 || graph.getStats().m_nUniqueChunks == 2 );
		// A shaderless cooked pass is still a real material resource with
		// a provider pin, but must not manufacture a native shader module.
		uint8_t szFixedMaterial[80] = {};
		const SIRResourceKey fixedKey = { 88, 43, 0 };
		REQUIRE( testCookMaterial( szFixedMaterial, sizeof( szFixedMaterial ), 88, SIR_SHADER_MATERIAL_NO_SHADER ) );
		SIRShaderPublicationRequest fixedRequest = {};
		fixedRequest.key = fixedKey;
		fixedRequest.pBytes = szFixedMaterial;
		fixedRequest.nBytes = sizeof( szFixedMaterial );
		SIRResourceHandle hFixed = {};
		REQUIRE( sirShaderPublishMaterial( *pWriter, formats, fixedRequest, &hFixed ) == ResourceResultSuccess );
		{
			SIRResourceReadScope scope( graph );
			SIRResourceView view;
			REQUIRE( graph.resolve( scope, hFixed, &view ) == ResourceResultSuccess );
			SIRShaderMaterialProjection material = {};
			REQUIRE( sirShaderProjectMaterial( view, formats, &material ) == ResourceResultSuccess );
			SIRShaderLibraryContext context = { &graph, &scope, formats };
			SIRShaderResolveStageRequest request = {};
			request.ePass = ShaderPassColor;
			request.nStageMask = SIR_GRAPHICS_STAGE_VERTEX;
			request.validation = { SIR_GRAPHICS_SHADER_FIXED_FUNCTION, SIR_GRAPHICS_FEATURE_FIXED_FUNCTION };
			SIRShaderResolvedStage stage = {};
			REQUIRE( sirShaderResolveMaterialStage( context, material, request, &stage ) == ResourceResultSuccess );
			REQUIRE( stage.bFixedFunction && stage.binary.m_pData == nullptr && stage.material.nRenderStateHash == 29 );
			SIRShaderStagePins pins = {};
			REQUIRE( sirShaderPinResolvedStage( context, stage, 9, &pins ) == ResourceResultSuccess );
			REQUIRE( pins.bMaterialPinned && !pins.bShaderPinned );
			REQUIRE( sirShaderReleaseStagePins( graph, &pins ) == ResourceResultSuccess );
			request.validation.nAvailableFeatures = 0;
			REQUIRE( sirShaderResolveMaterialStage( context, material, request, &stage ) == ResourceResultInvalidFormat );
		}
		REQUIRE( pWriter->retire( hFixed ) == ResourceResultSuccess );
		REQUIRE( pWriter->retire( hMaterial ) == ResourceResultSuccess );
		REQUIRE( pWriter->retire( hShader ) == ResourceResultSuccess );
		REQUIRE( pWriter->retire( hImage ) == ResourceResultSuccess );
		REQUIRE( pWriter->collectRetired( 32 ) >= 1 );
	}
	REQUIRE( allocator.nOutstanding.load() == 0 );
}

int main( void )
{
	testSchemas();
	testGRDGPublication();
	return 0;
}
