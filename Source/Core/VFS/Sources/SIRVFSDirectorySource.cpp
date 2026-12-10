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

SIRVFSDirectorySource::SIRVFSDirectorySource( void ) noexcept
	: m_pMountTable( nullptr ),
	  m_MountLease{},
	  m_Descriptor{},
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
	case SIRFileResult::FileNoSpace:
		return SIRVFSResult::VfsNoCapacity;
	default:
		return SIRVFSResult::VfsIoError;
	}
}

SIRVFSResult SIRVFSDirectorySource::bind( SIRVFSMountTable& table, SIRVFSMountLease lease, SIRStringView rootPath ) noexcept
{
	if ( rootPath.isEmpty() ) {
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
	const SIRVFSResult eOpen = fileResult( m_Root.openRoot( rootPath ) );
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
	return m_bReady && path.isValid() && path.getNamespace().equals( m_Descriptor.Name.getView() ) && ( m_Descriptor.nAllowedOps & nOperations ) == nOperations;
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
	const SIRFileResult eOpen = m_Root.openFile( rCanonicalPath.getRelativePath(), nGrantedFlags, &native );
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
	return { rInfo.nSizeBytes, rInfo.nModifiedUnixNanoseconds, rInfo.bRegularFile, rInfo.bDirectory };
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
};

static bool sirVFSVisitRoot( SIRStringView name, const SIRFileInfo *pInfo, void *pContext ) noexcept
{
	SIRRootVisitorContext *pVisitor = static_cast<SIRRootVisitorContext *>( pContext );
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
	SIRRootVisitorContext context{ pVisitor, pContext };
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
