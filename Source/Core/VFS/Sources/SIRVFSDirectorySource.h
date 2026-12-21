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

#ifndef __SIR_VFSDIRECTORYSOURCE_H__
#define __SIR_VFSDIRECTORYSOURCE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Files/SIRPlatformRootDirectory.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <Core/VFS/Files/SIRVFSFileHandleTable.h>
#include <Core/VFS/Sources/SIRVFSFileSource.h>

// Binds one immutable VFS source generation to one OS-anchored directory.
// Directory roots must remain alive through all intended opens from that
// generation. Native files returned from openRead own independent OS handles.
class SIRVFSDirectorySource final : public SIRVFSFileSource
{
public:
	SIRVFSDirectorySource( void ) noexcept;
	~SIRVFSDirectorySource( void ) noexcept;

	SIRVFSDirectorySource( const SIRVFSDirectorySource& ) = delete;
	SIRVFSDirectorySource& operator=( const SIRVFSDirectorySource& ) = delete;

	bool isOpen( void ) const noexcept;

	SIRVFSResult bind( SIRVFSMountTable& table, SIRVFSMountLease lease, SIRStringView rootPath, const SIRPlatformRootDirectory *pParent = nullptr ) noexcept;
	SIRVFSResult openRead( SIRVFSFileHandleTable& files, SIRVFSFileBorrow ticket, SIRPlatformFile *pFile ) noexcept;
	SIRVFSResult close( void ) noexcept;

	// SIRVFSFileSource interface.
	[[nodiscard]] bool supportsFileStorage( const SIRPoolAllocator& rPool ) const noexcept override;
	[[nodiscard]] SIRFileResult open( const SIRVFSPath& rCanonicalPath,
		uint32_t nGrantedFlags,
		SIRSpan<uint8_t> storage,
		SIRVFSFile **ppFile ) noexcept override;
	[[nodiscard]] SIRFileResult query( const SIRVFSPath& rCanonicalPath, SIRVFSFileInfo *pInfo ) noexcept override;
	[[nodiscard]] SIRFileResult enumerate( const SIRVFSPath& rCanonicalDirectory, sirVFSVisitor_t pfnVisitor, void *pContext ) noexcept override;

	[[nodiscard]] SIRVFSResult publishStaged( const SIRVFSPath& source, const SIRVFSPath& destination ) noexcept;
	[[nodiscard]] SIRVFSResult lockFile( const SIRVFSPath& path, class SIRFileLock& rLock ) noexcept;
	[[nodiscard]] SIRVFSResult createDirectory( const SIRVFSPath& path, bool bRecursive ) noexcept override;
	[[nodiscard]] SIRVFSResult remove( const SIRVFSPath& path ) noexcept override;
	[[nodiscard]] SIRVFSResult removeLink( const SIRVFSPath& path ) noexcept override;
	[[nodiscard]] SIRVFSResult createLink( const SIRVFSPath& linkPath, const SIRVFSPath& targetPath ) noexcept override;
	[[nodiscard]] SIRVFSResult resolveLink( const SIRVFSPath& logicalPath, SIRVFSLinkResolution *pResolution ) noexcept override;
	[[nodiscard]] SIRVFSResult openResolved(
		const SIRVFSLinkResolution& resolution,
		uint32_t nGrantedFlags,
		SIRSpan<uint8_t> storage,
		SIRVFSFile **ppFile
	) noexcept override;
	[[nodiscard]] SIRVFSResult enumerateResolved(
		const SIRVFSLinkResolution& resolution,
		sirVFSVisitor_t pfnVisitor,
		void *pContext
	) noexcept override;
	[[nodiscard]] SIRVFSResult rename( const SIRVFSPath& source, const SIRVFSPath& destination ) noexcept override;
	[[nodiscard]] SIRVFSResult writeAtomically( const SIRVFSAtomicWriteRequest& request ) noexcept override;

private:
	[[nodiscard]] bool permits( const SIRVFSPath& path, uint32_t nOperations ) const noexcept;
	static SIRVFSResult fileResult( SIRFileResult eResult ) noexcept;

	mutable SIRMutex m_Mutex;
	SIRPlatformRootDirectory m_Root;
	SIRVFSMountTable *m_pMountTable;
	SIRVFSMountLease m_MountLease;
	SIRVFSMountDescriptor m_Descriptor;
	uint64_t m_nLifetimeId;
	bool m_bReady;
	bool m_bRetired;
};

#endif // __SIR_VFSDIRECTORYSOURCE_H__
