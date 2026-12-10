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

#include <Core/Platform/Shared/Files/SIRPlatformFile.h>
#include <Core/Serialization/SIRBinaryReader.h>
#include <Streaming/Pack/SIRPack.h>
#include <Streaming/Pack/SIRPackShard.h>
#include <Core/VFS/SIRVFSFile.h>
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/Diagnostics/Logging/SIRLogCategory.h>
#include <Core/Diagnostics/Logging/SIRLogMacros.h>

SIRPack::SIRPack( const SIRVFSPath& path, const SIRContainerAllocator *pAllocator ) noexcept
	: m_SparseShardMapping( pAllocator ),
	  m_nGeneration( 0 )
{
	SIRVFSFile *pFile = nullptr;
	SIRFileResult eResult = SIRFileResult::FileOk;

	SIR_LOG_INFO( LogPack, "Loading SIRPack {}...", path );

	eResult = SIRVirtualFileSystem::getSingleton()->open( path, 0, &pFile );
	if ( eResult != SIRFileResult::FileOk ) {
		SIR_LOG_ERROR( LogPack, "Couldn't open .sirm file {}, {}", path, eResult );
		return;
	}

	SIRPackCatalogHeader catalogHeader{};
	eResult = pFile->read( &catalogHeader, sizeof( catalogHeader ), nullptr );
	if ( eResult != SIRFileResult::FileOk ) {
		SIR_LOG_ERROR( LogPack, "Error reading catalog header from {}, {}", path, eResult );
		return;
	}

	if ( catalogHeader.nMagic ) {
	}
}

SIRPack::~SIRPack( void ) noexcept
{
	close();
}

bool SIRPack::isOpen( void ) const noexcept
{
	return m_SparseShardMapping.getSize() > 0;
}

uint64_t SIRPack::getGeneration( void ) const noexcept
{
	return m_nGeneration.load( std::memory_order_acquire );
}

const SIRPackCatalog& SIRPack::getCatalog( void ) const noexcept
{
	return m_Catalog;
}

SIRPackResult SIRPack::open( const SIRPackOpenDesc& desc ) noexcept
{
	if ( m_bOpen ) {
		return SIRPackResult::PackBusy;
	}
	if ( desc.pRoot == nullptr || desc.pszCatalogPath == nullptr || desc.pShardStorage == nullptr || desc.pCatalogStorage == nullptr || desc.nShardCount == 0 ||
		 desc.nShardCount > desc.nShardCapacity || desc.ppszShardPaths == nullptr ) {
		return SIRPackResult::PackInvalidArgument;
	}
	if ( desc.pRoot->openRead( desc.pszCatalogPath, &m_CatalogFile ) != SIRFileResult::FileOk ) {
		return SIRPackResult::PackNotFound;
	}
	uint64_t nCatalogBytes = 0;
	if ( m_CatalogFile.getSize( &nCatalogBytes ) != SIRFileResult::FileOk || nCatalogBytes > desc.nCatalogStorageBytes ) {
		m_CatalogFile.close();
		return SIRPackResult::PackOutOfCapacity;
	}
	uint64_t nRead = 0;
	if ( m_CatalogFile.readAt( 0, desc.pCatalogStorage, nCatalogBytes, &nRead ) != SIRFileResult::FileOk || nRead != nCatalogBytes ) {
		m_CatalogFile.close();
		return SIRPackResult::PackTruncated;
	}
	SIRPackResult result = m_Catalog.open( desc.pCatalogStorage, nCatalogBytes, desc.pValidationScratch, desc.nValidationScratchBytes );
	if ( result != SIRPackResult::PackOk ) {
		m_CatalogFile.close();
		m_Catalog.reset();
		return result;
	}
	if ( m_Catalog.getShardCount() != desc.nShardCount ) {
		m_CatalogFile.close();
		m_Catalog.reset();
		return SIRPackResult::PackInvalidFormat;
	}
	m_pShards = desc.pShardStorage;
	m_nShardCount = desc.nShardCount;
	m_nPackageId = m_Catalog.getPackageId();
	m_nGeneration = m_Catalog.getGeneration();
	for ( uint32_t iShard = 0; iShard < m_nShardCount; ++iShard ) {
		SIRPackShardDescriptor expected{};
		m_Catalog.shardAt( iShard, &expected );
		SIRPackShardOpenDesc shardDesc{};
		shardDesc.pRoot = desc.pRoot;
		shardDesc.pszPath = desc.ppszShardPaths[iShard];
		shardDesc.expected = expected;
		shardDesc.nPackageId = m_nPackageId;
		shardDesc.nGeneration = m_nGeneration;
		if ( m_pShards[iShard].open( shardDesc ) != SIRPackResult::PackOk ) {
			close();
			return SIRPackResult::PackIoError;
		}
	}
	m_bOpen = true;
	return SIRPackResult::PackOk;
}

SIRPackResult SIRPack::close( void ) noexcept
{
	if ( m_pShards != nullptr ) {
		for ( uint32_t i = 0; i < m_nShardCount; ++i ) {
			m_pShards[i].close();
		}
	}

	m_pShards = nullptr;
	m_nShardCount = 0;
	m_Catalog.reset();
	m_CatalogFile.close();
	m_nPackageId = 0;
	m_nGeneration = 0;
	m_bOpen = false;

	return SIRPackResult::PackOk;
}

SIRPackResult SIRPack::findResource( const SIRResourceKey& key, SIRPackResource *pResource ) const noexcept
{
	return m_bOpen ? m_Catalog.findResource( key, pResource ) : SIRPackResult::PackInvalidArgument;
}

SIRPackResult SIRPack::resolveChunk( const SIRResourceKey& key, uint32_t nChunkId, SIRPackChunkSource *pSource ) const noexcept
{
	if ( !m_bOpen || pSource == nullptr ) {
		return SIRPackResult::PackInvalidArgument;
	}

	SIRPackResource resource{};
	SIRPackResult result = m_Catalog.findResource( key, &resource );
	if ( result != SIRPackResult::PackOk ) {
		return result;
	}

	for ( uint32_t i = 0; i < resource.nChunkCount; ++i ) {
		const uint32_t iCatalogChunk = resource.nFirstChunk + i;
		SIRPackChunk chunk{};
		m_Catalog.chunkAt( iCatalogChunk, &chunk );
		if ( chunk.nChunkId == nChunkId ) {
			SIRPackChunkSource source{};
			source.source.nPackageId = m_nPackageId;
			source.source.nPackageGeneration = m_nGeneration;
			source.source.nSourceRevision = resource.nRevision;
			source.key = key;
			source.nCookedRevision = resource.nRevision;
			source.iCatalogChunk = iCatalogChunk;
			source.chunk = chunk;
			source.nFormatId = resource.nFormatId;
			source.nSchemaVersion = resource.nSchemaVersion;
			source.nKind = resource.nKind;
			*pSource = source;
			return SIRPackResult::PackOk;
		}
	}

	return SIRPackResult::PackNotFound;
}

SIRPackResult SIRPack::readAt( uint32_t iShard, uint64_t nOffset, SIRResourceMutableBytes bytes, uint64_t *pTransferred ) const noexcept
{
	if ( !m_bOpen || m_pShards == nullptr || iShard >= m_nShardCount || bytes.m_pData == nullptr || pTransferred == nullptr ) {
		return SIRPackResult::PackInvalidArgument;
	}
	return m_pShards[iShard].readAt( nOffset, bytes.m_pData, bytes.m_nSize, pTransferred );
}
