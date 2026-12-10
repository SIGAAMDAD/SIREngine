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

#ifndef __SIR_VIRTUAL_FILE_SYSTEM_H__
#define __SIR_VIRTUAL_FILE_SYSTEM_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Files/SIRPlatformFileSystem.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <Core/VFS/Files/SIRVFSFile.h>
#include <Core/VFS/Files/SIRVFSFileHandleTable.h>
#include <Core/VFS/Sources/SIRVFSFileSource.h>
#include <Core/VFS/Mounts/SIRVFSMountTable.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/IO/SIRIOTypes.h>
#include <Core/IO/SIRAsyncIOService.h>

// All backing is supplied by the runtime memory profile at bootstrap.
// Pools are dedicated to the VFS, initialized, empty and remain alive until
// the VFS instance is destroyed. The allocator descriptor must also outlive
// it. Reset pools before reuse. File slots must fit every registered backend.
struct SIRVFSConfig
{
	const SIRContainerAllocator *pMetadataAllocator;
	SIRPoolAllocator *pFilePool;
	SIRPoolAllocator *pDirectoryPool;
	uint32_t nFileCapacity;
	uint32_t nBorrowCapacity;
	uint32_t nMountCapacity;
	uint32_t nSourceCapacity;

	// Optional async read service configuration
	SIRAsyncIOService *pAsyncReadService = nullptr;
	SIRStoragePolicy readPolicy{};
};

// Globally accessible virtual filesystem singleton. All filesystem consumers
// route through this instance. Mounts are owned by the mount table; sources
// resolve within their authenticated mount generation. Pack mutation is
// excluded from runtime builds by the editor/runtime build guard.
class SIRVirtualFileSystem final
{
public:
	SIRVirtualFileSystem( void ) noexcept;
	SIRVirtualFileSystem( const SIRVirtualFileSystem& ) = delete;
	SIRVirtualFileSystem& operator=( const SIRVirtualFileSystem& ) = delete;
	~SIRVirtualFileSystem( void ) noexcept;

	[[nodiscard]] static SIRVirtualFileSystem *getSingleton( void ) noexcept;
	static SIRVFSResult destroySingleton( void ) noexcept;

	// Bootstrap and teardown must be externally serialized against consumers.
	// Each instance has one initialization lifetime; destroy before reinitializing.
	[[nodiscard]] SIRVFSResult initialize( const SIRVFSConfig& rConfig ) noexcept;
	[[nodiscard]] SIRVFSResult shutdown( void ) noexcept;

	// Bootstrap supplies the native project/user/cache directory; the VFS owns
	// the opened directory source until unmountDirectory or shutdown.
	[[nodiscard]] SIRVFSResult mountDirectory( const SIRVFSMountDescriptor& descriptor, SIRStringView nativeRoot, SIRVFSMountHandle *pHandle ) noexcept;
	[[nodiscard]] SIRVFSResult unmountDirectory( SIRVFSMountHandle handle ) noexcept;

	// Register a source for an authenticated mount. Called by mount owners
	// (directory service, pack mount service) after bind(). External owners must
	// unregister successfully before closing or destroying the source.
	[[nodiscard]] SIRVFSResult registerSource( uint32_t nMountSlot, uint32_t nMountGeneration, SIRVFSFileSource *pSource ) noexcept;
	[[nodiscard]] SIRVFSResult unregisterSource( uint32_t nMountSlot, uint32_t nMountGeneration ) noexcept;

	// Open one logical entry at the canonical path with granted ops. The
	// returned pointer is borrowed from the VFS pool until close(). The output
	// must be null on entry. Never delete or retain a pointer after close().
	[[nodiscard]] SIRFileResult open( const SIRVFSPath& canonical, uint32_t nGrantedFlags, SIRVFSFile **ppFile ) noexcept;
	[[nodiscard]] SIRVFSResult close( SIRVFSFile **ppFile ) noexcept;

	// Read metadata using the same visible-source selection as open.
	[[nodiscard]] SIRFileResult query( const SIRVFSPath& canonical, SIRVFSFileInfo *pInfo ) noexcept;

	// Enumerate the selected logical directory. Return false to stop. The
	// synchronous visitor must not reenter this VFS or its source.
	[[nodiscard]] SIRFileResult enumerate( const SIRVFSPath& canonical, sirVFSVisitor_t pfnVisitor, void *pContext ) noexcept;

	// Filesystem mutation. Only user:// and cache:// namespaces are writable.
	[[nodiscard]] SIRVFSResult createDirectory( const SIRVFSPath& canonical, bool bRecursive ) noexcept;
	[[nodiscard]] SIRVFSResult remove( const SIRVFSPath& canonical ) noexcept;
	[[nodiscard]] SIRVFSResult rename( const SIRVFSPath& canonicalSource, const SIRVFSPath& canonicalDest ) noexcept;

	// Atomic save: stage a sibling temp file then replace the destination.
	[[nodiscard]] SIRVFSResult writeAtomically( const SIRVFSAtomicWriteRequest& rRequest ) noexcept;

	// Async read interface
	struct SIRVFSReadRequest
	{
		SIRVFSFile *pFile;
		SIRIOBytes destination;
		uint64_t nOffset;
		uint64_t nDeadlineTick;
		uint8_t nPriority;
	};

	[[nodiscard]] SIRIOResult submitRead( const SIRVFSReadRequest& rRequest, SIRIOHandle *pHandle ) noexcept;
	[[nodiscard]] SIRIOResult cancelRead( SIRIOHandle handle ) noexcept;
	[[nodiscard]] uint32_t collectReads( SIRIOCompletion *pCompletions, uint32_t nCapacity ) noexcept;

protected:
private:
	static SIRVirtualFileSystem *s_pSingleton;
	static SIRMutex m_SingletonMutex;

	struct SIRSourceEntry
	{
		uint32_t nMountSlot;
		uint32_t nMountGeneration;
		SIRVFSFileSource *pSource;
		bool bActive;
		bool bOwnedDirectory;
	};

	struct SIRLiveFile
	{
		SIRVFSFile *pFile;
		SIRVFSFileSource *pSource;
		void *pStorage;
	};

	mutable SIRMutex m_Mutex;
	// Storage precedes tables so it outlives their destruction.
	SIRVector<SIRVFSMountSlot> m_MountSlots;
	SIRVector<SIRVFSLeaseSlot> m_LeaseSlots;
	SIRVector<SIRVFSFileSlot> m_FileSlots;
	SIRVector<SIRVFSFileBorrowSlot> m_BorrowSlots;
	SIRVector<SIRLiveFile> m_LiveFiles;
	SIRPoolAllocator *m_pFilePool;
	SIRPoolAllocator *m_pDirectoryPool;
	SIRVFSMountTable m_MountTable;
	SIRVFSFileHandleTable m_FileTable;
	SIRVector<SIRSourceEntry> m_szSources;
	SIRVector<SIRVFSMountCandidate> m_ResolveCandidates;
	SIRVector<uint32_t> m_ResolveOrder;
	bool m_bInitialized;

	// Async read service
	SIRAsyncIOService *m_pAsyncReadService = nullptr;
	SIRStoragePolicy m_ReadPolicy{};

	[[nodiscard]] bool hasLiveFiles( const SIRVFSFileSource *pSource ) const noexcept;
	[[nodiscard]] SIRVFSFileSource *findSource( uint32_t nMountSlot, uint32_t nMountGeneration ) noexcept;
	[[nodiscard]] SIRVFSResult resolveSource( const SIRVFSPath& rCanonicalPath, uint32_t nOperation, SIRVFSFileSource **ppSource ) noexcept;
	[[nodiscard]] SIRIOResult submitReadInternal( SIRVFSFile *pFile, uint64_t nOffset, void *pDestination, uint64_t nBytes, uint64_t nDeadlineTick, uint8_t nPriority, SIRIOHandle *pHandle ) noexcept;
};

#endif // __SIR_VIRTUAL_FILE_SYSTEM_H__
