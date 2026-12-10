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

#ifndef __SIR_DISK_CACHE_H__
#define __SIR_DISK_CACHE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/VFS/SIRTemporaryFile.h>
#include <Core/Platform/Shared/Files/SIRFileLock.h>
#include <Core/Platform/Shared/Files/SIRPlatformStorageQuery.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <Core/Containers/Sequences/SIRVector.h>

// The cache owns only cache://artifacts. Keys are canonical caller-supplied
// descriptors (including format/tool/dependency/target versions). Hashes name
// files, but the complete key and payload digest are checked on every hit.
class SIRCacheLease final
{
public:
	SIRCacheLease( void ) noexcept = default;
	SIRCacheLease( const SIRCacheLease& ) = delete;
	~SIRCacheLease( void ) noexcept;

	SIRCacheLease& operator=( const SIRCacheLease& ) = delete;

	[[nodiscard]] const uint8_t *data( void ) const noexcept;

	[[nodiscard]] uint64_t size( void ) const noexcept
	{
		return m_nBytes;
	}

	[[nodiscard]] bool isValid( void ) const noexcept
	{
		return m_pFile != nullptr;
	}

	[[nodiscard]] SIRVFSResult release( void ) noexcept;

private:
	friend class SIRDiskCache;
	SIRVirtualFileSystem *m_pVFS = nullptr;
	SIRVFSFile *m_pFile = nullptr;
	SIRPlatformFileMapping m_Mapping;
	uint64_t m_nOffset = 0;
	uint64_t m_nBytes = 0;
};

class SIRDiskCache final
{
public:
	explicit SIRDiskCache( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Entries( pAllocator ),
		  m_Scan( pAllocator )
	{
	}

	~SIRDiskCache( void ) noexcept;
	SIRDiskCache( const SIRDiskCache& ) = delete;
	SIRDiskCache& operator=( const SIRDiskCache& ) = delete;
	// nMaximumEntries bounds metadata and maintenance work. nBudgetBytes
	// accounts for complete published artifacts and the next staged write.
	[[nodiscard]] SIRVFSResult initialize( SIRVirtualFileSystem& rVFS, uint64_t nBudgetBytes, uint32_t nMaximumEntries ) noexcept;
	[[nodiscard]] SIRVFSResult lookup( SIRStringView key, SIRCacheLease& rLease ) noexcept;
	[[nodiscard]] SIRVFSResult store( SIRStringView key, SIRSpan<const uint8_t> bytes ) noexcept;
	[[nodiscard]] SIRVFSResult invalidate( SIRStringView key ) noexcept;
	[[nodiscard]] SIRVFSResult trim( uint64_t nTargetBytes, uint32_t nMaxEntries ) noexcept;
	[[nodiscard]] SIRVFSResult shutdown( void ) noexcept;

	// Apply storage-aware hints based on access pattern and storage type
	[[nodiscard]] SIRVFSResult applyStorageHints( SIRCacheLease& rLease, SIRStorageAdvice eAdvice ) noexcept;
	[[nodiscard]] SIRPlatformStorageResult queryStorage( SIRPlatformStorageObservation& rObservation ) noexcept;

private:
	struct SIREntry
	{
		uint64_t nHash;
		uint64_t nBytes;
		uint64_t nModified;
		uint64_t nLastUse;
	};

	static bool entryLess( const SIREntry& rLeft, const SIREntry& rRight ) noexcept
	{
		return rLeft.nHash < rRight.nHash;
	}

	static bool visit( SIRStringView name, const SIRVFSFileInfo *pInfo, void *pContext ) noexcept;
	[[nodiscard]] SIRVFSResult refresh( void ) noexcept;
	[[nodiscard]] SIRVFSResult trimLocked( uint64_t nTargetBytes, uint32_t nMaxEntries, uint64_t nProtectedHash, bool bProtect ) noexcept;
	[[nodiscard]] SIRVFSResult readEntry( SIRStringView key, SIRCacheLease& rLease, bool bVerifyPayload ) noexcept;
	void touch( uint64_t nHash ) noexcept;
	SIRMutex m_Mutex;
	SIRVirtualFileSystem *m_pVFS = nullptr;
	SIRVFSPath m_Root;
	SIRFileLock m_Lock;
	SIRVFSFile *m_pRootPin = nullptr;
	SIRVector<SIREntry> m_Entries;
	SIRVector<SIREntry> m_Scan;
	uint64_t m_nBudget = 0;
	uint64_t m_nBytes = 0;
	uint64_t m_nSequence = 0;
	uint32_t m_nMaximumEntries = 0;
	bool m_bScanFailed = false;
};

#endif // __SIR_DISK_CACHE_H__
