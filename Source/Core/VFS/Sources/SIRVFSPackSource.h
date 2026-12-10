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

#ifndef __SIR_VFS_PACK_SOURCE_H__
#define __SIR_VFS_PACK_SOURCE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Files/SIRPlatformRootDirectory.h>
#include <Core/VFS/Files/SIRVFSFileHandleTable.h>
#include <Core/VFS/Sources/SIRVFSFileSource.h>
#include <Streaming/Pack/SIRPack.h>

// Adapts one SIRPack archive as a read-only VFS source. Pack entries are
// exposed through SIRVFSPackFile handles; writes are always rejected at the
// file level, and pack mutation is excluded from runtime builds by the
// editor/runtime build guard.
class SIRVFSPackSource final : public SIRVFSFileSource
{
public:
	SIRVFSPackSource( void ) noexcept;
	~SIRVFSPackSource( void ) noexcept;

	SIRVFSPackSource( const SIRVFSPackSource& ) = delete;
	SIRVFSPackSource& operator=( const SIRVFSPackSource& ) = delete;

	bool isOpen( void ) const noexcept;

	SIRVFSResult bind( SIRVFSMountTable& table, SIRVFSMountLease lease, const SIRPackOpenDesc& packDesc ) noexcept;
	SIRVFSResult close( void ) noexcept;

	[[nodiscard]] bool supportsFileStorage( const SIRPoolAllocator& rPool ) const noexcept override;
	[[nodiscard]] SIRFileResult open(
		const SIRVFSPath& rCanonicalPath,
		uint32_t nGrantedFlags,
		SIRSpan<uint8_t> storage,
		SIRVFSFile **ppFile
	) noexcept override;
	[[nodiscard]] SIRFileResult query( const SIRVFSPath& rCanonicalPath, SIRVFSFileInfo *pInfo ) noexcept override;
	[[nodiscard]] SIRFileResult enumerate( const SIRVFSPath& rCanonicalDirectory, sirVFSVisitor_t pfnVisitor, void *pContext ) noexcept override;

protected:
private:
	static SIRVFSResult fileResult( SIRFileResult eResult ) noexcept;
	static SIRVFSResult packResult( SIRPackResult eResult ) noexcept;

	mutable SIRMutex m_Mutex;
	SIRPack m_Pack;
	SIRVFSMountTable *m_pMountTable;
	SIRVFSMountLease m_MountLease;
	SIRVFSMountDescriptor m_Descriptor;
	bool m_bReady;
	bool m_bRetired;
};

#endif // __SIR_VFS_PACK_SOURCE_H__
