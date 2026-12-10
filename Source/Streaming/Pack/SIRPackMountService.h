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

#ifndef __SIR_PACK_MOUNT_SERVICE_H__
#define __SIR_PACK_MOUNT_SERVICE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Streaming/Pack/SIRPack.h>
#include <Streaming/Pack/SIRCompressionRegistry.h>
#include <Core/VFS/SIRVFSMountTable.h>

class SIRPackMountService;

class SIRPackSourceLease final
{
public:
	SIRPackSourceLease( void ) noexcept;
	~SIRPackSourceLease( void ) noexcept;
	SIRPackSourceLease( const SIRPackSourceLease& ) = delete;
	SIRPackSourceLease& operator=( const SIRPackSourceLease& ) = delete;
	SIRPackSourceLease( SIRPackSourceLease&& other ) noexcept;
	SIRPackSourceLease& operator=( SIRPackSourceLease&& other ) noexcept;

	bool isValid( void ) const noexcept;
	bool hasChunk( void ) const noexcept;
	const SIRPack *getPack( void ) const noexcept;
	const SIRPackChunkSource& getSource( void ) const noexcept;
	void reset( void ) noexcept;

private:
	friend class SIRPackMountService;
	SIRPackMountService *m_pOwner;
	SIRPack *m_pPack;
	SIRVFSMountLease m_Lease;
	SIRVFSPathData m_NameSpace;
	SIRPackChunkSource m_Source;
	bool m_bHasChunk;
};

struct SIRPackMountConfig
{
	SIRVFSMountTable *pVfs;
	SIRPack *pPackageStorage;
	const SIRCompressionRegistry *pCodecRegistry;
	uint32_t nPackageCapacity;
	void *pRecordStorage;
	uint64_t nRecordStorageBytes;
};

struct SIRPackMountDesc
{
	SIRVFSMountDescriptor vfs;
	SIRPack *pPackage;
	SIRPackOpenDesc package;
};

class SIRPackMountService final
{
public:
	friend class SIRPackSourceLease;
	SIRPackMountService( void ) noexcept;
	~SIRPackMountService( void ) noexcept;
	SIRPackMountService( const SIRPackMountService& ) = delete;
	SIRPackMountService& operator=( const SIRPackMountService& ) = delete;
	static uint64_t requiredBytes( uint32_t nPackageCapacity ) noexcept;

	SIRPackRuntimeResult initialize( const SIRPackMountConfig& config ) noexcept;
	SIRPackRuntimeResult mount( const SIRPackMountDesc& desc, SIRVFSMountHandle *pHandle ) noexcept;
	SIRPackRuntimeResult unmount( SIRVFSMountHandle handle ) noexcept;
	SIRPackRuntimeResult resolveResource( const SIRPackLookup& lookup, SIRPackResource *pResource, SIRPackSourceLease *pLease ) noexcept;
	SIRPackRuntimeResult resolveChunk( const SIRPackLookup& lookup, uint32_t nChunkId, SIRPackSourceLease *pLease ) noexcept;
	bool isCurrent( const SIRPackSourceLease& lease ) const noexcept;
	uint32_t collectRetired( uint32_t nMaximum ) noexcept;
	SIRPackRuntimeResult shutdown( void ) noexcept;

private:
	void releaseLease( SIRPackSourceLease& lease ) noexcept;

public:
	struct SIRMountRecord;

private:
	SIRVFSMountTable *m_pVfs;
	const SIRCompressionRegistry *m_pCodecRegistry;
	SIRMountRecord *m_pRecords;
	uint32_t m_nCapacity;
	bool m_bInitialized;
};

#endif // __SIR_PACK_MOUNT_SERVICE_H__
