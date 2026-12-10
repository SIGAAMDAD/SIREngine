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

#ifndef __SIR_PACK_H__
#define __SIR_PACK_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Files/SIRPlatformFileMapping.h>
#include <Core/Platform/Shared/Files/SIRPlatformRootDirectory.h>
#include <Streaming/Pack/SIRPackCatalog.h>
#include <Streaming/Pack/SIRPackFormat.h>
#include <Core/Containers/PageTables/SIRSparsePageTable.h>
#include <Core/Diagnostics/Logging/SIRLogCategory.h>

struct SIRPackOpenDesc
{
	SIRPlatformRootDirectory *pRoot;
	const char *pszCatalogPath;
	const char *const *ppszShardPaths;
	uint32_t nShardCount;
	SIRPackShard *pShardStorage;
	uint32_t nShardCapacity;
	void *pCatalogStorage;
	uint64_t nCatalogStorageBytes;
	void *pValidationScratch;
	uint64_t nValidationScratchBytes;
};

class SIRPack final
{
public:
	SIRPack( const SIRVFSPath& path, const SIRContainerAllocator *pAllocator ) noexcept;
	SIRPack( const SIRPack& ) noexcept = delete;
	SIRPack( SIRPack&& ) noexcept = delete;
	~SIRPack() noexcept;

	SIRPack& operator=( const SIRPack& ) noexcept = delete;
	SIRPack& operator=( SIRPack&& ) noexcept = delete;

	bool isOpen( void ) const noexcept;
	uint64_t getPackageId( void ) const noexcept;
	uint64_t getGeneration( void ) const noexcept;
	const SIRPackCatalog& getCatalog( void ) const noexcept;

	SIRPackResult open( const SIRPackOpenDesc& desc ) noexcept;
	SIRPackResult close( void ) noexcept;
	SIRPackResult findResource( const SIRResourceKey& key, SIRPackResource *pResource ) const noexcept;
	SIRPackResult resolveChunk( const SIRResourceKey& key, uint32_t nChunkId, SIRPackChunkSource *pSource ) const noexcept;
	SIRPackResult readAt( uint32_t iShard, uint64_t nOffset, SIRResourceMutableBytes bytes, uint64_t *pTransferred ) const noexcept;

private:
	SIRPlatformFile m_CatalogFile;
	SIRPlatformFileMapping m_CatalogMapping;
	SIRSparsePageTable<> m_SparseShardMapping;

	std::atomic<uint64_t> m_nGeneration;
};

SIR_DECLARE_LOG_CATEGORY_CLASS( LogPack, Debug, Debug );

#endif // __SIR_PACK_H__
