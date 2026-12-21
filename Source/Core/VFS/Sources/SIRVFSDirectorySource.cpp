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

#include <Core/VFS/Sources/SIRVFSDirectorySource.h>
#include <Core/VFS/Files/SIRVFSNativeFile.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <new>
#include <atomic>
#include <Core/Platform/Shared/Files/SIRFileLock.h>

static std::atomic<uint64_t> s_nNextDirectorySourceLifetimeId{ 1 };

SIRVFSDirectorySource::SIRVFSDirectorySource( void ) noexcept
	: m_pMountTable( nullptr ),
	  m_MountLease{},
	  m_Descriptor{},
	  m_nLifetimeId( s_nNextDirectorySourceLifetimeId.fetch_add( 1, std::memory_order_relaxed ) ),
	  m_bReady( false ),
	  m_bRetired( false )
{
}

SIRVFSDirectorySource::~SIRVFSDirectorySource( void ) noexcept
{
	static_cast<void>( close() );
}

bool SIRVFSDirectorySource::isOpen( void ) const noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	return m_bReady;
}

SIRVFSResult SIRVFSDirectorySource::fileResult( SIRFileResult eResult ) noexcept
{
	switch ( eResult ) {
	case SIRFileResult::FileOk:
		return SIRVFSResult::VfsOk;
	case SIRFileResult::FileNotFound:
		return SIRVFSResult::VfsNotFound;
	case SIRFileResult::FileAccessDenied:
		return SIRVFSResult::VfsForbidden;
	case SIRFileResult::FileInvalidArgument:
		return SIRVFSResult::VfsInvalidArgument;
	case SIRFileResult::FileClosed:
		return SIRVFSResult::VfsStopped;
	case SIRFileResult::FileAlreadyExists:
		return SIRVFSResult::VfsBusy;
	case SIRFileResult::FileUnsupported:
		return SIRVFSResult::VfsUnsupported;
	case SIRFileResult::FileNoSpace:
		return SIRVFSResult::VfsNoCapacity;
	default:
		return SIRVFSResult::VfsIoError;
	}
}

SIRVFSResult SIRVFSDirectorySource::bind( SIRVFSMountTable& table,
	SIRVFSMountLease lease,
	SIRStringView rootPath,
	const SIRPlatformRootDirectory *pParent ) noexcept
{
	if ( rootPath.isEmpty() && !pParent ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( m_bRetired || m_bReady ) {
		return SIRVFSResult::VfsStopped;
	}
	// Authenticate the mount slot and generation against the live lease pool.
	// This source owns a separate mount pin until terminal close.
	SIRVFSMountCandidate retained{};
	const SIRVFSResult eRetain = table.retain( lease, &retained );
	if ( eRetain != SIRVFSResult::VfsOk ) {
		return eRetain;
	}
	if ( retained.descriptor.eKind != SIRVFSBackendKind::VfsBackendDirectory ||
		 ( retained.descriptor.nAllowedOps & static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ) ) == 0 ) {
		static_cast<void>( table.release( retained.lease ) );
		return SIRVFSResult::VfsForbidden;
	}
	const SIRVFSResult eOpen = fileResult( pParent ? pParent->openDirectory( rootPath, false, &m_Root ) : m_Root.openRoot( rootPath ) );
	if ( eOpen != SIRVFSResult::VfsOk ) {
		static_cast<void>( table.release( retained.lease ) );
		return eOpen;
	}
	m_pMountTable = &table;
	m_MountLease = retained.lease;
	m_Descriptor = retained.descriptor;
	m_bReady = true;
	return SIRVFSResult::VfsOk;
}

SIRVFSResult SIRVFSDirectorySource::openRead( SIRVFSFileHandleTable& files, SIRVFSFileBorrow ticket, SIRPlatformFile *pFile ) noexcept
{
	if ( pFile == nullptr || pFile->isOpen() ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRVFSResult::VfsStopped;
	}
	SIRVFSFileView retained{};
	const SIRVFSResult eRetain = files.retainBorrow( ticket, &retained );
	if ( eRetain != SIRVFSResult::VfsOk ) {
		return eRetain;
	}
	const SIRVFSMountDescriptor& source = retained.descriptor;
	const bool bMatch = files.usesMountTable( *m_pMountTable ) && retained.sourceMount.nSlot == m_MountLease.nSlot &&
						retained.sourceMount.nGeneration == m_MountLease.nGeneration && source.eKind == SIRVFSBackendKind::VfsBackendDirectory &&
						( source.nAllowedOps & static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ) ) != 0 && source.nSourceId == m_Descriptor.nSourceId &&
						source.nSourceRevision == m_Descriptor.nSourceRevision && source.nOwnerScope == m_Descriptor.nOwnerScope &&
						source.bTrusted == m_Descriptor.bTrusted && source.Name.getView().equals( m_Descriptor.Name.getView() ) &&
						retained.path.getNamespace().equals( m_Descriptor.Name.getView() ) && retained.path.isValid() && !retained.path.isRoot();
	SIRVFSResult eResult = SIRVFSResult::VfsForbidden;
	if ( bMatch ) {
		eResult = fileResult( m_Root.openRead( retained.path.getRelativePath(), pFile ) );
	}
	const SIRVFSResult eRelease = files.releaseBorrow( retained.borrow );
	if ( eRelease != SIRVFSResult::VfsOk ) {
		static_cast<void>( pFile->close() );
		return eRelease;
	}
	return eResult;
}

SIRVFSResult SIRVFSDirectorySource::close( void ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( m_bRetired ) {
		return SIRVFSResult::VfsStopped;
	}
	m_bRetired = true;
	m_bReady = false;
	const SIRVFSResult eClose = fileResult( m_Root.close() );
	if ( m_pMountTable != nullptr ) {
		const SIRVFSResult eRelease = m_pMountTable->release( m_MountLease );
		m_pMountTable = nullptr;
		m_MountLease = {};
		if ( eRelease != SIRVFSResult::VfsOk ) {
			return eRelease;
		}
	}
	return eClose;
}

bool SIRVFSDirectorySource::permits( const SIRVFSPath& path, uint32_t nOperations ) const noexcept
{
	return m_bReady && path.isValid() && !isProjectPrivatePath( path ) && path.getNamespace().equals( m_Descriptor.Name.getView() ) &&
		   ( m_Descriptor.nAllowedOps & nOperations ) == nOperations;
}

bool SIRVFSDirectorySource::supportsFileStorage( const SIRPoolAllocator& rPool ) const noexcept
{
	return rPool.supportsStorage( sizeof( SIRVFSNativeFile ), alignof( SIRVFSNativeFile ) );
}

SIRFileResult SIRVFSDirectorySource::open( const SIRVFSPath& rCanonicalPath, uint32_t nGrantedFlags, SIRSpan<uint8_t> storage, SIRVFSFile **ppFile ) noexcept
{
	if ( !ppFile || *ppFile || !rCanonicalPath.isValid() || rCanonicalPath.isRoot() ) {
		return SIRFileResult::FileInvalidArgument;
	}
	if ( !fitsFileStorage<SIRVFSNativeFile>( storage ) ) {
		return SIRFileResult::FileNoSpace;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRFileResult::FileClosed;
	}
	constexpr uint32_t ACCESS = static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ) | static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite );
	if ( !( nGrantedFlags & ACCESS ) || !permits( rCanonicalPath, nGrantedFlags & ACCESS ) ) {
		return SIRFileResult::FileAccessDenied;
	}
	SIRPlatformFile native;
	const SIRFileResult eOpen = m_Root.openFile( rCanonicalPath.getRelativePath(), static_cast<SIRFileOpenFlag>( nGrantedFlags ), &native );
	if ( eOpen != SIRFileResult::FileOk ) {
		return eOpen;
	}
	SIRVFSNativeFile *pNativeFile = ::new ( static_cast<void *>( storage.data() ) ) SIRVFSNativeFile();
	const SIRFileResult eAdopt = pNativeFile->adopt( static_cast<SIRPlatformFile&&>( native ), nGrantedFlags & ACCESS );
	if ( eAdopt != SIRFileResult::FileOk ) {
		pNativeFile->~SIRVFSNativeFile();
		return eAdopt;
	}
	*ppFile = pNativeFile;
	return SIRFileResult::FileOk;
}

static SIRVFSFileInfo sirVFSRootInfo( const SIRFileInfo& rInfo ) noexcept
{
	return { rInfo.nSizeBytes, rInfo.nModifiedUnixNanoseconds, rInfo.bRegularFile, rInfo.bDirectory, rInfo.bSymlink };
}

SIRFileResult SIRVFSDirectorySource::query( const SIRVFSPath& path, SIRVFSFileInfo *pInfo ) noexcept
{
	if ( !pInfo || !path.isValid() ) {
		return SIRFileResult::FileInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRFileResult::FileClosed;
	}
	if ( !permits( path, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ) ) ) {
		return SIRFileResult::FileAccessDenied;
	}
	SIRFileInfo info{};
	const SIRFileResult eQuery = m_Root.query( path.getRelativePath(), &info );
	if ( eQuery == SIRFileResult::FileOk ) {
		*pInfo = sirVFSRootInfo( info );
	}
	return eQuery;
}

struct SIRRootVisitorContext
{
	sirVFSVisitor_t pVisitor;
	void *pContext;
	bool bHideProject;
	bool bHideOwnerLock;
};

static bool sirVFSVisitRoot( SIRStringView name, const SIRFileInfo *pInfo, void *pContext ) noexcept
{
	SIRRootVisitorContext *pVisitor = static_cast<SIRRootVisitorContext *>( pContext );
	if ( ( pVisitor->bHideProject && sirVFSPrivateNameEquals( name, ".sir" ) ) ||
		 ( pVisitor->bHideOwnerLock && sirVFSPrivateNameEquals( name, ".owner.lock" ) ) ) {
		return true;
	}
	const SIRVFSFileInfo info = sirVFSRootInfo( *pInfo );
	return pVisitor->pVisitor( name, &info, pVisitor->pContext );
}

SIRFileResult SIRVFSDirectorySource::enumerate( const SIRVFSPath& path, sirVFSVisitor_t pVisitor, void *pContext ) noexcept
{
	if ( !pVisitor || !path.isValid() ) {
		return SIRFileResult::FileInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRFileResult::FileClosed;
	}
	if ( !permits( path, static_cast<uint32_t>( SIRVFSAccess::VfsAccessEnumerate ) ) ) {
		return SIRFileResult::FileAccessDenied;
	}
	SIRRootVisitorContext context{
		pVisitor, pContext, path.isRoot() && path.getNamespace().equals( "res" ), path.isRoot() && path.getNamespace().equals( "temp" ) };
	return m_Root.enumerate( path.getRelativePath(), sirVFSVisitRoot, &context );
}

SIRVFSResult SIRVFSDirectorySource::createDirectory( const SIRVFSPath& path, bool bRecursive ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRVFSResult::VfsStopped;
	}
	if ( !permits( path, static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite ) ) ) {
		return SIRVFSResult::VfsForbidden;
	}
	return fileResult( m_Root.createDirectory( path.getRelativePath(), bRecursive ) );
}

SIRVFSResult SIRVFSDirectorySource::remove( const SIRVFSPath& path ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRVFSResult::VfsStopped;
	}
	if ( !permits( path, static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite ) ) ) {
		return SIRVFSResult::VfsForbidden;
	}
	return fileResult( m_Root.remove( path.getRelativePath() ) );
}

SIRVFSResult SIRVFSDirectorySource::removeLink( const SIRVFSPath& path ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRVFSResult::VfsStopped;
	}
	if ( !permits( path, static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite ) ) ) {
		return SIRVFSResult::VfsForbidden;
	}
	return fileResult( m_Root.removeLink( path.getRelativePath() ) );
}

SIRVFSResult SIRVFSDirectorySource::createLink( const SIRVFSPath& linkPath, const SIRVFSPath& targetPath ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRVFSResult::VfsStopped;
	}
	if ( !permits( linkPath, static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite ) ) ||
		 !permits( targetPath, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ) ) ) {
		return SIRVFSResult::VfsForbidden;
	}
	return fileResult( m_Root.createLink( linkPath.getRelativePath(), targetPath.getRelativePath() ) );
}

SIRVFSResult SIRVFSDirectorySource::resolveLink( const SIRVFSPath& logicalPath, SIRVFSLinkResolution *pResolution ) noexcept
{
	if ( !pResolution || !logicalPath.isValid() || logicalPath.isRoot() ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRVFSResult::VfsStopped;
	}
	if ( !permits( logicalPath, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ) ) ) {
		return SIRVFSResult::VfsForbidden;
	}
	char szTarget[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES]{};
	uint32_t nTargetBytes = 0;
	uint64_t nDevice = 0, nFileId = 0;
	bool bDirectory = false, bLink = false;
	const bool bHideProject = logicalPath.getNamespace().equals( "res" );
	const bool bHideOwnerLock = logicalPath.getNamespace().equals( "temp" );
	const SIRFileResult eResolve = m_Root.resolveRead(
		logicalPath.getRelativePath(), bHideProject, szTarget, sizeof( szTarget ), &nTargetBytes, &nDevice, &nFileId, &bDirectory, &bLink, bHideOwnerLock );
	if ( eResolve != SIRFileResult::FileOk ) {
		return fileResult( eResolve );
	}
	if ( !bLink ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	char szCanonical[SIR_VFS_MAX_PATH_BYTES]{};
	uint32_t nCanonicalBytes = 0;
	const SIRStringView nameSpace = logicalPath.getNamespace();
	memcpy( szCanonical, nameSpace.getData(), nameSpace.getSize() );
	nCanonicalBytes = nameSpace.getSize();
	memcpy( szCanonical + nCanonicalBytes, "://", 3 );
	nCanonicalBytes += 3;
	if ( nCanonicalBytes + nTargetBytes >= sizeof( szCanonical ) ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	memcpy( szCanonical + nCanonicalBytes, szTarget, nTargetBytes );
	nCanonicalBytes += nTargetBytes;
	SIRVFSPath resolvedPath;
	if ( resolvedPath.tryAssign( SIRStringView( szCanonical, nCanonicalBytes ) ) != SIRVFSPathResult::Ok ||
		 ( bHideProject && isProjectPrivatePath( resolvedPath ) ) ) {
		return SIRVFSResult::VfsForbidden;
	}
	SIRVFSLinkResolution resolution{};
	resolution.LogicalPath = logicalPath;
	resolution.ResolvedPath = resolvedPath;
	resolution.nSourceSlot = m_MountLease.nSlot;
	resolution.nSourceGeneration = m_MountLease.nGeneration;
	resolution.nSourceLifetimeId = m_nLifetimeId;
	resolution.nTargetDevice = nDevice;
	resolution.nTargetFileId = nFileId;
	resolution.bDirectory = bDirectory;
	resolution.bValid = true;
	*pResolution = resolution;
	return SIRVFSResult::VfsOk;
}

SIRVFSResult SIRVFSDirectorySource::openResolved(
	const SIRVFSLinkResolution& resolution,
	uint32_t nGrantedFlags,
	SIRSpan<uint8_t> storage,
	SIRVFSFile **ppFile
) noexcept
{
	if ( !ppFile || *ppFile || !resolution.bValid || resolution.bDirectory || !resolution.LogicalPath.isValid() || resolution.LogicalPath.isRoot() ||
		 !resolution.ResolvedPath.isValid() || resolution.ResolvedPath.isRoot() ||
		 !resolution.LogicalPath.getNamespace().equals( resolution.ResolvedPath.getNamespace() ) ||
		 nGrantedFlags != static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ) ||
		 !fitsFileStorage<SIRVFSNativeFile>( storage ) ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRVFSResult::VfsStopped;
	}
	if ( resolution.nSourceSlot != m_MountLease.nSlot || resolution.nSourceGeneration != m_MountLease.nGeneration ||
		 resolution.nSourceLifetimeId != m_nLifetimeId ||
		 !permits( resolution.LogicalPath, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ) ) ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	SIRPlatformFile native;
	const SIRFileResult eOpen = m_Root.openReadResolved(
		resolution.LogicalPath.getRelativePath(), resolution.ResolvedPath.getRelativePath(),
		resolution.LogicalPath.getNamespace().equals( "res" ),
		resolution.nTargetDevice, resolution.nTargetFileId, &native, resolution.LogicalPath.getNamespace().equals( "temp" ) );
	if ( eOpen != SIRFileResult::FileOk ) {
		return fileResult( eOpen );
	}
	SIRVFSNativeFile *pNativeFile = ::new ( static_cast<void *>( storage.data() ) ) SIRVFSNativeFile();
	const SIRFileResult eAdopt = pNativeFile->adopt( static_cast<SIRPlatformFile&&>( native ), nGrantedFlags );
	if ( eAdopt != SIRFileResult::FileOk ) {
		pNativeFile->~SIRVFSNativeFile();
		return fileResult( eAdopt );
	}
	*ppFile = pNativeFile;
	return SIRVFSResult::VfsOk;
}

SIRVFSResult SIRVFSDirectorySource::enumerateResolved(
	const SIRVFSLinkResolution& resolution,
	sirVFSVisitor_t pfnVisitor,
	void *pContext
) noexcept
{
	if ( !pfnVisitor || !resolution.bValid || !resolution.bDirectory || !resolution.LogicalPath.isValid() || !resolution.ResolvedPath.isValid() ||
		 !resolution.LogicalPath.getNamespace().equals( resolution.ResolvedPath.getNamespace() ) ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRVFSResult::VfsStopped;
	}
	if ( resolution.nSourceSlot != m_MountLease.nSlot || resolution.nSourceGeneration != m_MountLease.nGeneration ||
		 resolution.nSourceLifetimeId != m_nLifetimeId ||
		 !permits( resolution.LogicalPath, static_cast<uint32_t>( SIRVFSAccess::VfsAccessEnumerate ) ) ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	SIRRootVisitorContext context{ pfnVisitor, pContext, false, false };
	const SIRFileResult eEnumerate = m_Root.enumerateResolved( resolution.LogicalPath.getRelativePath(), resolution.ResolvedPath.getRelativePath(),
		resolution.LogicalPath.getNamespace().equals( "res" ), resolution.nTargetDevice,
		resolution.nTargetFileId, sirVFSVisitRoot, &context, resolution.LogicalPath.getNamespace().equals( "temp" ) );
	return fileResult( eEnumerate );
}

SIRVFSResult SIRVFSDirectorySource::rename( const SIRVFSPath& source, const SIRVFSPath& destination ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRVFSResult::VfsStopped;
	}
	constexpr uint32_t WRITE = static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite );
	if ( !permits( source, WRITE ) || !permits( destination, WRITE ) ) {
		return SIRVFSResult::VfsForbidden;
	}
	return fileResult( m_Root.rename( source.getRelativePath(), destination.getRelativePath() ) );
}

SIRVFSResult SIRVFSDirectorySource::writeAtomically( const SIRVFSAtomicWriteRequest& request ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRVFSResult::VfsStopped;
	}
	constexpr uint32_t WRITE = static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite );
	if ( !permits( request.Destination, WRITE ) || !permits( request.Temporary, WRITE ) ) {
		return SIRVFSResult::VfsForbidden;
	}
	const SIRPlatformAtomicResult eResult =
		m_Root.writeAtomically( request.Destination.getRelativePath(), request.Temporary.getRelativePath(), request.Bytes, request.ExpectedBytes );
	switch ( eResult ) {
	case SIRPlatformAtomicResult::AtomicSaveOk:
		return SIRVFSResult::VfsOk;
	case SIRPlatformAtomicResult::AtomicSaveCommittedNotDurable:
		return SIRVFSResult::VfsCommittedNotDurable;
	case SIRPlatformAtomicResult::AtomicSaveInvalidArgument:
	case SIRPlatformAtomicResult::AtomicSaveInvalidPath:
		return SIRVFSResult::VfsInvalidArgument;
	case SIRPlatformAtomicResult::AtomicSaveTempExists:
	case SIRPlatformAtomicResult::AtomicSaveConflict:
		return SIRVFSResult::VfsBusy;
	case SIRPlatformAtomicResult::AtomicSaveOutOfCapacity:
		return SIRVFSResult::VfsNoCapacity;
	default:
		return SIRVFSResult::VfsIoError;
	}
}

SIRVFSResult SIRVFSDirectorySource::lockFile( const SIRVFSPath& path, SIRFileLock& rLock ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRVFSResult::VfsStopped;
	}
	if ( !permits( path, static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite ) ) ) {
		return SIRVFSResult::VfsForbidden;
	}
	return fileResult( rLock.tryLock( m_Root, path.getRelativePath() ) );
}

SIRVFSResult SIRVFSDirectorySource::publishStaged( const SIRVFSPath& source, const SIRVFSPath& destination ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRVFSResult::VfsStopped;
	}
	constexpr uint32_t WRITE = static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite );
	if ( !permits( source, WRITE ) || !permits( destination, WRITE ) ) {
		return SIRVFSResult::VfsForbidden;
	}
	const SIRPlatformAtomicResult eResult = m_Root.publishStaged( source.getRelativePath(), destination.getRelativePath() );
	if ( eResult == SIRPlatformAtomicResult::AtomicSaveOk ) {
		return SIRVFSResult::VfsOk;
	}
	if ( eResult == SIRPlatformAtomicResult::AtomicSaveCommittedNotDurable ) {
		return SIRVFSResult::VfsCommittedNotDurable;
	}
	return eResult == SIRPlatformAtomicResult::AtomicSaveInvalidPath ? SIRVFSResult::VfsInvalidArgument : SIRVFSResult::VfsIoError;
}
