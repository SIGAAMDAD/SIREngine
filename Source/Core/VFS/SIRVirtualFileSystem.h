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

#ifndef __SIR_VIRTUALFILESYSTEM_H__
#define __SIR_VIRTUALFILESYSTEM_H__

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
	bool bEditor = false;
};

/**
 * @brief A request to read data from a virtual file.
 */
struct SIRVFSReadRequest
{
	SIRVFSFile *pFile;
	SIRIOBytes destination;
	uint64_t nOffset;
	uint64_t nDeadlineTick;
	uint8_t nPriority;
};

/**
 * @brief A virtualized filesystem that abstracts the underlying physical filesystem and
 * provides a unified interface for accessing files and directories. It supports mounting
 * directories, registering file sources, and performing file operations such as opening,
 * closing, reading, and writing files. The virtual filesystem is designed to be thread-safe
 * and can handle concurrent access from multiple threads.
 */
class SIRVirtualFileSystem final
{
public:
	SIRVirtualFileSystem( void ) noexcept;
	SIRVirtualFileSystem( const SIRVirtualFileSystem& ) = delete;
	SIRVirtualFileSystem( SIRVirtualFileSystem&& ) = delete;
	~SIRVirtualFileSystem( void ) noexcept;

	SIRVirtualFileSystem& operator=( const SIRVirtualFileSystem& ) = delete;
	SIRVirtualFileSystem& operator=( SIRVirtualFileSystem&& ) = delete;

	/**
	 * @brief Get the singleton instance of the virtual filesystem.
	 * @return A pointer to the singleton instance, or nullptr if it doesn't exist.
	 */
	[[nodiscard]] static SIRVirtualFileSystem *getSingleton( void ) noexcept;

	/**
	 * @brief Destroy the singleton instance of the virtual filesystem.
	 * @return A result indicating the success or failure of the operation.
	 */
	static SIRVFSResult destroySingleton( void ) noexcept;

	/**
	 * @brief Initialize the virtual filesystem with the given configuration.
	 * @param rConfig The configuration to use for initialization.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRVFSResult initialize( const SIRVFSConfig& rConfig ) noexcept;

	/**
	 * @brief Shutdown the virtual filesystem.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRVFSResult shutdown( void ) noexcept;

	/**
	 * @brief Mount a directory.
	 * @param descriptor The mount descriptor.
	 * @param nativeRoot The native root path of the directory to mount.
	 * @param pHandle A pointer to the mount handle to be filled in.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRVFSResult mountDirectory( const SIRVFSMountDescriptor& descriptor, SIRStringView nativeRoot, SIRVFSMountHandle *pHandle ) noexcept;

	/**
	 * @brief Mount a directory with a rooted path.
	 * @param descriptor The mount descriptor.
	 * @param relative The relative path of the directory to mount.
	 * @param pHandle A pointer to the mount handle to be filled in.
	 * @param pParent The parent directory, if applicable.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRVFSResult mountRootedDirectory(
		const SIRVFSMountDescriptor& descriptor,
		SIRStringView relative,
		SIRVFSMountHandle *pHandle,
		const SIRPlatformRootDirectory *pParent
	) noexcept;

	/**
	 * @brief Check if the virtual filesystem is running in editor mode.
	 * @return true if the virtual filesystem is running in editor mode, false otherwise.
	 */
	[[nodiscard]] bool isEditor( void ) const noexcept
	{
		return m_bEditor;
	}

	/**
	 * @brief Unmount a directory.
	 * @param handle The handle of the directory to unmount.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRVFSResult unmountDirectory( SIRVFSMountHandle handle ) noexcept;

	/**
	 * @brief Register a source for an authenticated mount.
	 * @param nMountSlot The slot of the mount.
	 * @param nMountGeneration The generation of the mount.
	 * @param pSource The source to register.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRVFSResult registerSource( uint32_t nMountSlot, uint32_t nMountGeneration, SIRVFSFileSource *pSource ) noexcept;

	/**
	 * @brief Unregister a source for an authenticated mount.
	 * @param nMountSlot The slot of the mount.
	 * @param nMountGeneration The generation of the mount.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRVFSResult unregisterSource( uint32_t nMountSlot, uint32_t nMountGeneration ) noexcept;

	/**
	 * @brief Open a file or directory.
	 * @param canonical The canonical path of the file or directory to open.
	 * @param nGrantedFlags The flags granting access to the file or directory.
	 * @param ppFile A pointer to the file handle to be filled in.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRFileResult open( const SIRVFSPath& canonical, uint32_t nGrantedFlags, SIRVFSFile **ppFile ) noexcept;

	/**
	 * @brief Close a file or directory.
	 * @param ppFile A pointer to the file handle to be closed.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRVFSResult close( SIRVFSFile **ppFile ) noexcept;

	/**
	 * @brief Query the metadata of a file or directory.
	 * @param canonical The canonical path of the file or directory to query.
	 * @param pInfo A pointer to the info structure to be filled in.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRFileResult query( const SIRVFSPath& canonical, SIRVFSFileInfo *pInfo ) noexcept;

	/**
	 * @brief Enumerate the contents of a directory.
	 * @param canonical The canonical path of the directory to enumerate.
	 * @param pfnVisitor The visitor function to call for each entry.
	 * @param pContext The context to pass to the visitor function.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRFileResult enumerate( const SIRVFSPath& canonical, sirVFSVisitor_t pfnVisitor, void *pContext ) noexcept;

	/**
	 * @brief Create a new directory.
	 * @param canonical The canonical path of the directory to create.
	 * @param bRecursive Whether to create the directory recursively.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRVFSResult createDirectory( const SIRVFSPath& canonical, bool bRecursive ) noexcept;

	/**
	 * @brief Remove a file or directory.
	 * @param canonical The canonical path of the file or directory to remove.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRVFSResult remove( const SIRVFSPath& canonical ) noexcept;
	[[nodiscard]] SIRVFSResult removeLink( const SIRVFSPath& canonical ) noexcept;
	// Target traversal is intentionally not exposed until bounded rooted
	// resolution and identity revalidation are implemented for the platform.
	[[nodiscard]] SIRVFSResult createLink( const SIRVFSPath& linkPath, const SIRVFSPath& targetPath ) noexcept;
	[[nodiscard]] SIRVFSResult resolveLink( const SIRVFSPath& logicalPath, SIRVFSLinkResolution *pResolution ) noexcept;
	[[nodiscard]] SIRVFSResult openResolved( const SIRVFSLinkResolution& resolution, uint32_t nGrantedFlags, SIRVFSFile **ppFile ) noexcept;
	[[nodiscard]] SIRFileResult enumerateResolved(
		const SIRVFSLinkResolution& resolution,
		sirVFSVisitor_t pfnVisitor,
		void *pContext
	) noexcept;

	/**
	 * @brief Rename a file or directory.
	 * @param canonicalSource The canonical path of the file or directory to rename.
	 * @param canonicalDest The canonical path of the new location of the file or directory.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRVFSResult rename( const SIRVFSPath& canonicalSource, const SIRVFSPath& canonicalDest ) noexcept;

	/**
	 * @brief Check if a path is currently open.
	 * @param path The path to check.
	 * @return true if the path is open, false otherwise.
	 */
	[[nodiscard]] bool isPathOpen( const SIRVFSPath& path ) noexcept;

	/**
	 * @brief Remove a closed file or directory.
	 * @param path The path of the file or directory to remove.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRVFSResult removeClosed( const SIRVFSPath& path ) noexcept;

	/**
	 * @brief Lock a directory file.
	 * @param path The path of the directory file to lock.
	 * @param rLock The lock to be acquired.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRVFSResult lockDirectoryFile( const SIRVFSPath& path, class SIRFileLock& rLock ) noexcept;

	/**
	 * @brief Finish a temporary file.
	 * @param path The path of the temporary file.
	 * @param pDestination The destination path, if applicable.
	 * @param ppFile A pointer to the file handle to be filled in.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRVFSResult finishTemporary( const SIRVFSPath& path, const SIRVFSPath *pDestination, SIRVFSFile **ppFile ) noexcept;

	// Atomic save: stage a sibling temp file then replace the destination.
	/**
	 * @brief Write to a file atomically.
	 * @param rRequest The request containing the details of the atomic write.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRVFSResult writeAtomically( const SIRVFSAtomicWriteRequest& rRequest ) noexcept;

	/**
	 * @brief Submit a read request.
	 * @param rRequest The read request.
	 * @param pHandle A pointer to the handle to be filled in.
	 * @return A result indicating the success or failure of the operation.
	 */
	[[nodiscard]] SIRIOResult submitRead( const SIRVFSReadRequest& rRequest, SIRIOHandle *pHandle ) noexcept;
	[[nodiscard]] SIRIOResult cancelRead( SIRIOHandle handle ) noexcept;
	[[nodiscard]] uint32_t collectReads( SIRIOCompletion *pCompletions, uint32_t nCapacity ) noexcept;

private:
	friend class SIRProjectPaths;

	[[nodiscard]] bool isPathOpenLocked( const SIRVFSPath& path, const SIRVFSFile *pExcept = nullptr ) const noexcept;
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
		SIRVFSPath Path;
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
	bool m_bEditor = false;

	// Async read service
	SIRAsyncIOService *m_pAsyncReadService = nullptr;
	SIRStoragePolicy m_ReadPolicy{};

	[[nodiscard]] bool hasLiveFiles( const SIRVFSFileSource *pSource ) const noexcept;
	[[nodiscard]] SIRVFSFileSource *findSource( uint32_t nMountSlot, uint32_t nMountGeneration ) noexcept;
	[[nodiscard]] SIRVFSResult resolveSource( const SIRVFSPath& rCanonicalPath, uint32_t nOperation, SIRVFSFileSource **ppSource ) noexcept;
	[[nodiscard]] SIRIOResult submitReadInternal(
		SIRVFSFile *pFile,
		uint64_t nOffset,
		void *pDestination,
		uint64_t nBytes,
		uint64_t nDeadlineTick,
		uint8_t nPriority,
		SIRIOHandle *pHandle
	) noexcept;
};

#endif // __SIR_VIRTUALFILESYSTEM_H__
