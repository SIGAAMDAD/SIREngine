/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================*/

#include <Core/Diagnostics/Debugging/SIRDiagnosticBreadcrumbs.h>
#include <Core/VFS/SIRVirtualFileSystem.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <Core/VFS/SIRVFSPath.h>
#include <Core/VFS/Sources/SIRVFSDirectorySource.h>
#include <Core/VFS/Files/SIRVFSNativeFile.h>
#include <new>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>

SIRVirtualFileSystem *SIRVirtualFileSystem::s_pSingleton = nullptr;
SIRMutex SIRVirtualFileSystem::m_SingletonMutex;
alignas( SIRVirtualFileSystem ) static uint8_t s_VFSSingletonStorage[sizeof( SIRVirtualFileSystem )];

SIRVirtualFileSystem::SIRVirtualFileSystem( void ) noexcept
	: m_MountSlots( nullptr ),
	  m_LeaseSlots( nullptr ),
	  m_FileSlots( nullptr ),
	  m_BorrowSlots( nullptr ),
	  m_LiveFiles( nullptr ),
	  m_pFilePool( nullptr ),
	  m_pDirectoryPool( nullptr ),
	  m_MountTable(),
	  m_FileTable( m_MountTable ),
	  m_szSources( nullptr ),
	  m_ResolveCandidates( nullptr ),
	  m_ResolveOrder( nullptr ),
	  m_bInitialized( false )
{
}

SIRVirtualFileSystem::~SIRVirtualFileSystem( void ) noexcept
{
	if ( m_bInitialized && shutdown() != SIRVFSResult::VfsOk ) {
		// External sources and live file tokens must be released before destruction.
		SIR_CHECK( false );
	}
}

SIRVirtualFileSystem *SIRVirtualFileSystem::getSingleton( void ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_SingletonMutex );
	if ( s_pSingleton == nullptr ) {
		s_pSingleton = ::new ( static_cast<void *>( s_VFSSingletonStorage ) ) SIRVirtualFileSystem();
	}
	return s_pSingleton;
}

SIRVFSResult SIRVirtualFileSystem::destroySingleton( void ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_SingletonMutex );
	if ( s_pSingleton == nullptr ) {
		return SIRVFSResult::VfsStopped;
	}
	const SIRVFSResult eShutdown = s_pSingleton->shutdown();
	if ( eShutdown != SIRVFSResult::VfsOk && eShutdown != SIRVFSResult::VfsStopped ) {
		return eShutdown;
	}
	s_pSingleton->~SIRVirtualFileSystem();
	s_pSingleton = nullptr;
	return SIRVFSResult::VfsOk;
}

SIRVFSResult SIRVirtualFileSystem::initialize( const SIRVFSConfig& rConfig ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( m_bInitialized ) {
		return SIRVFSResult::VfsBusy;
	}
	if ( !m_FileSlots.empty() ) {
		return SIRVFSResult::VfsStopped;
	}
	if ( !SIRRawStorage::isValidAllocator( rConfig.pMetadataAllocator ) || !rConfig.pFilePool || !rConfig.pDirectoryPool ||
		 rConfig.pFilePool == rConfig.pDirectoryPool || rConfig.nFileCapacity == 0 || rConfig.nBorrowCapacity == 0 || rConfig.nMountCapacity == 0 ||
		 rConfig.nSourceCapacity == 0 ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	if ( rConfig.pFilePool->getLiveSlots() != 0 || rConfig.pDirectoryPool->getLiveSlots() != 0 || rConfig.pFilePool->getFreshSlots() != 0 ||
		 rConfig.pDirectoryPool->getFreshSlots() != 0 ) {
		return SIRVFSResult::VfsBusy;
	}
	if ( !rConfig.pFilePool->supportsStorage( sizeof( SIRVFSNativeFile ), alignof( SIRVFSNativeFile ) ) ||
		 !rConfig.pDirectoryPool->supportsStorage( sizeof( SIRVFSDirectorySource ), alignof( SIRVFSDirectorySource ) ) ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const uint32_t nDirectoryCapacity = ( std::min )( rConfig.pDirectoryPool->getCapacitySlots(), rConfig.nSourceCapacity );
	// Every source may retain a mount, every logical file retains a lease,
	// plus one serialized resolution and its transient acquisition/retain.
	const uint64_t nRequiredLeases = uint64_t( rConfig.nFileCapacity ) + rConfig.nSourceCapacity + rConfig.nMountCapacity + 2;
	if ( nRequiredLeases > UINT32_MAX ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	const uint32_t nLeaseCapacity = static_cast<uint32_t>( nRequiredLeases );
	if ( rConfig.nFileCapacity > rConfig.pFilePool->getCapacitySlots() || nDirectoryCapacity == 0 ) {
		return SIRVFSResult::VfsNoCapacity;
	}

	// Build metadata transactionally; no table sees storage until all allocations succeed.
	SIRVector<SIRVFSMountSlot> mounts( rConfig.pMetadataAllocator );
	SIRVector<SIRSourceEntry> sources( rConfig.pMetadataAllocator );
	SIRVector<SIRVFSMountCandidate> candidates( rConfig.pMetadataAllocator );
	SIRVector<uint32_t> order( rConfig.pMetadataAllocator );
	SIRVector<SIRVFSLeaseSlot> leases( rConfig.pMetadataAllocator );
	SIRVector<SIRVFSFileSlot> files( rConfig.pMetadataAllocator );
	SIRVector<SIRVFSFileBorrowSlot> borrows( rConfig.pMetadataAllocator );
	SIRVector<SIRLiveFile> live( rConfig.pMetadataAllocator );
	if ( mounts.reserve( rConfig.nMountCapacity ) != true || mounts.resize( rConfig.nMountCapacity ) != true ||
		 sources.reserve( rConfig.nSourceCapacity ) != true || sources.resize( rConfig.nSourceCapacity ) != true ||
		 candidates.reserve( rConfig.nMountCapacity ) != true || candidates.resize( rConfig.nMountCapacity ) != true ||
		 order.reserve( rConfig.nMountCapacity ) != true || order.resize( rConfig.nMountCapacity ) != true || leases.reserve( nLeaseCapacity ) != true ||
		 leases.resize( nLeaseCapacity ) != true || files.reserve( rConfig.nFileCapacity ) != true || files.resize( rConfig.nFileCapacity ) != true ||
		 borrows.reserve( rConfig.nBorrowCapacity ) != true || borrows.resize( rConfig.nBorrowCapacity ) != true ||
		 live.reserve( rConfig.nFileCapacity ) != true || live.resize( rConfig.nFileCapacity ) != true ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	if ( !rConfig.pFilePool->precommitSlots( rConfig.nFileCapacity ) || !rConfig.pDirectoryPool->precommitSlots( nDirectoryCapacity ) ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	for ( SIRLiveFile& entry : live ) {
		entry = {};
	}
	for ( SIRSourceEntry& rSource : sources ) {
		rSource = {};
	}
	m_MountSlots = static_cast<SIRVector<SIRVFSMountSlot>&&>( mounts );
	m_szSources = static_cast<SIRVector<SIRSourceEntry>&&>( sources );
	m_ResolveCandidates = static_cast<SIRVector<SIRVFSMountCandidate>&&>( candidates );
	m_ResolveOrder = static_cast<SIRVector<uint32_t>&&>( order );
	m_LeaseSlots = static_cast<SIRVector<SIRVFSLeaseSlot>&&>( leases );
	m_FileSlots = static_cast<SIRVector<SIRVFSFileSlot>&&>( files );
	m_BorrowSlots = static_cast<SIRVector<SIRVFSFileBorrowSlot>&&>( borrows );
	m_LiveFiles = static_cast<SIRVector<SIRLiveFile>&&>( live );
	// The private, previously uninitialized tables receive valid nonempty spans.
	const SIRVFSResult eMount = m_MountTable.initialize(
		SIRSpan<SIRVFSMountSlot>( m_MountSlots.data(), m_MountSlots.size() ), SIRSpan<SIRVFSLeaseSlot>( m_LeaseSlots.data(), m_LeaseSlots.size() )
	);
	const SIRVFSResult eFiles = m_FileTable.initialize(
		SIRSpan<SIRVFSFileSlot>( m_FileSlots.data(), m_FileSlots.size() ), SIRSpan<SIRVFSFileBorrowSlot>( m_BorrowSlots.data(), m_BorrowSlots.size() )
	);
	if ( eMount != SIRVFSResult::VfsOk || eFiles != SIRVFSResult::VfsOk ) {
		return SIRVFSResult::VfsIoError;
	}
	m_pFilePool = rConfig.pFilePool;
	m_pDirectoryPool = rConfig.pDirectoryPool;
	m_pAsyncReadService = rConfig.pAsyncReadService;
	m_ReadPolicy = rConfig.readPolicy;
	m_bInitialized = true;
	SIR_BREADCRUMB( "VFS.Initialize" );
	return SIRVFSResult::VfsOk;
}

bool SIRVirtualFileSystem::hasLiveFiles( const SIRVFSFileSource *pSource ) const noexcept
{
	for ( const SIRLiveFile& entry : m_LiveFiles ) {
		if ( entry.pFile && ( pSource == nullptr || entry.pSource == pSource ) ) {
			return true;
		}
	}
	return false;
}

SIRVFSResult SIRVirtualFileSystem::shutdown( void ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bInitialized ) {
		return SIRVFSResult::VfsStopped;
	}
	if ( hasLiveFiles( nullptr ) ) {
		return SIRVFSResult::VfsBusy;
	}
	for ( const SIRSourceEntry& entry : m_szSources ) {
		if ( entry.bActive && !entry.bOwnedDirectory ) {
			return SIRVFSResult::VfsBusy;
		}
	}
	const SIRVFSResult eFiles = m_FileTable.shutdown();
	if ( eFiles == SIRVFSResult::VfsBusy ) {
		return eFiles;
	}

	// Shutdown async read service
	if ( m_pAsyncReadService != nullptr ) {
		const SIRIOResult eShutdown = m_pAsyncReadService->shutdown();
		if ( eShutdown != SIRIOResult::Ok && eShutdown != SIRIOResult::Busy ) {
			return SIRVFSResult::VfsIoError;
		}
		if ( eShutdown == SIRIOResult::Busy ) {
			return SIRVFSResult::VfsBusy;
		}
		m_pAsyncReadService = nullptr;
	}

	for ( SIRSourceEntry& entry : m_szSources ) {
		if ( entry.bOwnedDirectory ) {
			const SIRVFSResult eUnmount = m_MountTable.unmount( { entry.nMountSlot, entry.nMountGeneration } );
			if ( eUnmount != SIRVFSResult::VfsOk ) {
				return eUnmount;
			}
			SIRVFSDirectorySource *pDirectory = static_cast<SIRVFSDirectorySource *>( entry.pSource );
			pDirectory->~SIRVFSDirectorySource();
			static_cast<void>( m_pDirectoryPool->free( pDirectory ) );
		}
		entry = {};
	}
	m_bInitialized = false;
	return SIRVFSResult::VfsOk;
}

SIRVFSResult SIRVirtualFileSystem::mountDirectory( const SIRVFSMountDescriptor& descriptor, SIRStringView nativeRoot, SIRVFSMountHandle *pHandle ) noexcept
{
	if ( !pHandle || nativeRoot.isEmpty() || descriptor.eKind != SIRVFSBackendKind::VfsBackendDirectory ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bInitialized ) {
		return SIRVFSResult::VfsStopped;
	}
	uint32_t nIndex = 0;
	while ( nIndex < m_szSources.size() && m_szSources[nIndex].bActive ) {
		++nIndex;
	}
	if ( nIndex == m_szSources.size() ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	SIRVFSPath root;
	if ( root.tryAssignRoot( descriptor.Name.getView() ) != SIRVFSPathResult::VfsPathOk ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	void *pStorage = m_pDirectoryPool->allocCommitted();
	if ( !pStorage ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	SIRVFSDirectorySource *pSource = ::new ( pStorage ) SIRVFSDirectorySource();
	SIRVFSMountHandle handle{};
	SIRVFSResult eResult = m_MountTable.mount( descriptor, &handle );
	if ( eResult == SIRVFSResult::VfsOk ) {
		SIRVFSMountCandidate candidate{};
		eResult = m_MountTable.acquireMount( root, handle, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ), &candidate );
		if ( eResult == SIRVFSResult::VfsOk ) {
			eResult = pSource->bind( m_MountTable, candidate.lease, nativeRoot );
			static_cast<void>( m_MountTable.release( candidate.lease ) );
		}
		if ( eResult != SIRVFSResult::VfsOk ) {
			static_cast<void>( m_MountTable.unmount( handle ) );
		}
	}
	if ( eResult != SIRVFSResult::VfsOk ) {
		pSource->~SIRVFSDirectorySource();
		static_cast<void>( m_pDirectoryPool->free( pStorage ) );
		return eResult;
	}
	m_szSources[nIndex] = { handle.nSlot, handle.nGeneration, pSource, true, true };
	*pHandle = handle;
	SIR_BREADCRUMB_VALUE( "VFS.MountDirectory", handle.nSlot );
	return SIRVFSResult::VfsOk;
}

SIRVFSResult SIRVirtualFileSystem::unmountDirectory( SIRVFSMountHandle handle ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bInitialized ) {
		return SIRVFSResult::VfsStopped;
	}
	for ( uint32_t i = 0; i < m_szSources.size(); ++i ) {
		SIRSourceEntry& entry = m_szSources[i];
		if ( !entry.bOwnedDirectory || entry.nMountSlot != handle.nSlot || entry.nMountGeneration != handle.nGeneration ) {
			continue;
		}
		if ( hasLiveFiles( entry.pSource ) ) {
			return SIRVFSResult::VfsBusy;
		}
		const SIRVFSResult eUnmount = m_MountTable.unmount( handle );
		if ( eUnmount != SIRVFSResult::VfsOk ) {
			return eUnmount;
		}
		SIRVFSDirectorySource *pDirectory = static_cast<SIRVFSDirectorySource *>( entry.pSource );
		pDirectory->~SIRVFSDirectorySource();
		static_cast<void>( m_pDirectoryPool->free( pDirectory ) );
		entry = {};
		return SIRVFSResult::VfsOk;
	}
	return SIRVFSResult::VfsNotFound;
}

SIRVFSFileSource *SIRVirtualFileSystem::findSource( uint32_t nMountSlot, uint32_t nMountGeneration ) noexcept
{
	for ( uint32_t i = 0; i < m_szSources.size(); ++i ) {
		if ( m_szSources[i].bActive && m_szSources[i].nMountSlot == nMountSlot && m_szSources[i].nMountGeneration == nMountGeneration ) {
			return m_szSources[i].pSource;
		}
	}
	return nullptr;
}

SIRVFSResult SIRVirtualFileSystem::registerSource( uint32_t nMountSlot, uint32_t nMountGeneration, SIRVFSFileSource *pSource ) noexcept
{
	if ( pSource == nullptr ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bInitialized ) {
		return SIRVFSResult::VfsStopped;
	}
	if ( !pSource->supportsFileStorage( *m_pFilePool ) ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	if ( findSource( nMountSlot, nMountGeneration ) != nullptr ) {
		return SIRVFSResult::VfsBusy;
	}
	for ( uint32_t i = 0; i < m_szSources.size(); ++i ) {
		if ( !m_szSources[i].bActive ) {
			m_szSources[i].nMountSlot = nMountSlot;
			m_szSources[i].nMountGeneration = nMountGeneration;
			m_szSources[i].pSource = pSource;
			m_szSources[i].bActive = true;
			return SIRVFSResult::VfsOk;
		}
	}
	return SIRVFSResult::VfsNoCapacity;
}

SIRVFSResult SIRVirtualFileSystem::unregisterSource( uint32_t nMountSlot, uint32_t nMountGeneration ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	for ( uint32_t i = 0; i < m_szSources.size(); ++i ) {
		if ( m_szSources[i].bActive && m_szSources[i].nMountSlot == nMountSlot && m_szSources[i].nMountGeneration == nMountGeneration ) {
			if ( m_szSources[i].bOwnedDirectory ) {
				return SIRVFSResult::VfsForbidden;
			}
			if ( hasLiveFiles( m_szSources[i].pSource ) ) {
				return SIRVFSResult::VfsBusy;
			}
			m_szSources[i] = {};
			return SIRVFSResult::VfsOk;
		}
	}
	return SIRVFSResult::VfsNotFound;
}

SIRVFSResult SIRVirtualFileSystem::resolveSource( const SIRVFSPath& rCanonicalPath, uint32_t nOperation, SIRVFSFileSource **ppSource ) noexcept
{
	if ( ppSource == nullptr ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	SIRVFSCandidateList candidates{ 0,
		0,
		SIRSpan<SIRVFSMountCandidate>( m_ResolveCandidates.data(), m_ResolveCandidates.size() ),
		SIRSpan<uint32_t>( m_ResolveOrder.data(), m_ResolveOrder.size() ) };
	const SIRVFSResult eCandidates = m_MountTable.acquireCandidates( rCanonicalPath, nOperation, &candidates );
	if ( eCandidates != SIRVFSResult::VfsOk ) {
		return eCandidates;
	}
	if ( candidates.nCount == 0 ) {
		return SIRVFSResult::VfsNotFound;
	}
	// Take the highest-priority candidate and release the rest.
	SIRVFSMountCandidate winner = candidates.szCandidates[0];
	for ( uint32_t i = 1; i < candidates.nCount; ++i ) {
		m_MountTable.release( candidates.szCandidates[i].lease );
	}
	SIRVFSFileSource *pSource = findSource( winner.lease.nSlot, winner.lease.nGeneration );
	m_MountTable.release( winner.lease );
	if ( pSource == nullptr ) {
		return SIRVFSResult::VfsNotFound;
	}
	*ppSource = pSource;
	return SIRVFSResult::VfsOk;
}

SIRFileResult SIRVirtualFileSystem::open( const SIRVFSPath& canonical, uint32_t nGrantedFlags, SIRVFSFile **ppFile ) noexcept
{
	if ( ppFile == nullptr || *ppFile != nullptr || !canonical.isValid() || canonical.isRoot() ) {
		return SIRFileResult::FileInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bInitialized ) {
		return SIRFileResult::FileClosed;
	}

	SIRVFSFileSource *pSource = nullptr;
	constexpr uint32_t ACCESS = static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ) | static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite );
	const uint32_t nAccess = nGrantedFlags & ACCESS;
	if ( !nAccess || ( nGrantedFlags & ~63u ) || ( ( nGrantedFlags & ~ACCESS ) && !( nAccess & static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite ) ) ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	if ( ( nAccess & static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite ) ) && !canonical.getNamespace().equals( "user" ) &&
		 !canonical.getNamespace().equals( "cache" ) ) {
		return SIRFileResult::FileAccessDenied;
	}
	const SIRVFSResult eResolve = resolveSource( canonical, nAccess, &pSource );
	if ( eResolve != SIRVFSResult::VfsOk ) {
		return SIRFileResult::FileNotFound;
	}
	// Reserve before any create/truncate operation can modify the filesystem.
	SIRLiveFile *pEntry = nullptr;
	for ( SIRLiveFile& entry : m_LiveFiles ) {
		if ( !entry.pFile ) {
			pEntry = &entry;
			break;
		}
	}
	if ( !pEntry ) {
		return SIRFileResult::FileNoSpace;
	}
	void *pStorage = m_pFilePool->allocCommitted();
	if ( !pStorage ) {
		return SIRFileResult::FileNoSpace;
	}
	SIRVFSFile *pFile = nullptr;
	const SIRFileResult eOpen =
		pSource->open( canonical, nGrantedFlags, SIRSpan<uint8_t>( static_cast<uint8_t *>( pStorage ), m_pFilePool->getObjectBytes() ), &pFile );
	if ( eOpen != SIRFileResult::FileOk ) {
		static_cast<void>( m_pFilePool->free( pStorage ) );
		return eOpen;
	}
	*pEntry = { pFile, pSource, pStorage };
	*ppFile = pFile;
	return SIRFileResult::FileOk;
}

SIRVFSResult SIRVirtualFileSystem::close( SIRVFSFile **ppFile ) noexcept
{
	if ( ppFile == nullptr || *ppFile == nullptr ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bInitialized ) {
		return SIRVFSResult::VfsStopped;
	}
	for ( SIRLiveFile& entry : m_LiveFiles ) {
		if ( entry.pFile == *ppFile ) {
			entry.pFile->~SIRVFSFile();
			const bool bFreed = m_pFilePool->free( entry.pStorage );
			entry = {};
			*ppFile = nullptr;
			return bFreed ? SIRVFSResult::VfsOk : SIRVFSResult::VfsIoError;
		}
	}
	return SIRVFSResult::VfsStaleHandle;
}

SIRFileResult SIRVirtualFileSystem::query( const SIRVFSPath& canonical, SIRVFSFileInfo *pInfo ) noexcept
{
	if ( pInfo == nullptr || !canonical.isValid() ) {
		return SIRFileResult::FileInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bInitialized ) {
		return SIRFileResult::FileClosed;
	}

	SIRVFSFileSource *pSource = nullptr;
	const SIRVFSResult eResolve = resolveSource( canonical, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ), &pSource );
	if ( eResolve != SIRVFSResult::VfsOk ) {
		return SIRFileResult::FileNotFound;
	}
	return pSource->query( canonical, pInfo );
}

SIRFileResult SIRVirtualFileSystem::enumerate( const SIRVFSPath& canonical, sirVFSVisitor_t pfnVisitor, void *pContext ) noexcept
{
	if ( pfnVisitor == nullptr || !canonical.isValid() ) {
		return SIRFileResult::FileInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bInitialized ) {
		return SIRFileResult::FileClosed;
	}

	SIRVFSFileSource *pSource = nullptr;
	const SIRVFSResult eResolve = resolveSource( canonical, static_cast<uint32_t>( SIRVFSAccess::VfsAccessEnumerate ), &pSource );
	if ( eResolve != SIRVFSResult::VfsOk ) {
		return SIRFileResult::FileNotFound;
	}
	return pSource->enumerate( canonical, pfnVisitor, pContext );
}

static bool sirVFSWritable( const SIRVFSPath& path ) noexcept
{
	return path.getNamespace().equals( "user" ) || path.getNamespace().equals( "cache" );
}

SIRVFSResult SIRVirtualFileSystem::createDirectory( const SIRVFSPath& path, bool bRecursive ) noexcept
{
	if ( !path.isValid() || path.isRoot() ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	if ( !sirVFSWritable( path ) ) {
		return SIRVFSResult::VfsForbidden;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bInitialized ) {
		return SIRVFSResult::VfsStopped;
	}
	SIRVFSFileSource *pSource = nullptr;
	const SIRVFSResult eResolve = resolveSource( path, static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite ), &pSource );
	return eResolve == SIRVFSResult::VfsOk ? pSource->createDirectory( path, bRecursive ) : eResolve;
}

SIRVFSResult SIRVirtualFileSystem::remove( const SIRVFSPath& path ) noexcept
{
	if ( !path.isValid() || path.isRoot() ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	if ( !sirVFSWritable( path ) ) {
		return SIRVFSResult::VfsForbidden;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bInitialized ) {
		return SIRVFSResult::VfsStopped;
	}
	SIRVFSFileSource *pSource = nullptr;
	const SIRVFSResult eResolve = resolveSource( path, static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite ), &pSource );
	return eResolve == SIRVFSResult::VfsOk ? pSource->remove( path ) : eResolve;
}

SIRVFSResult SIRVirtualFileSystem::rename( const SIRVFSPath& source, const SIRVFSPath& destination ) noexcept
{
	if ( !source.isValid() || !destination.isValid() || source.isRoot() || destination.isRoot() ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	if ( !sirVFSWritable( source ) || !source.getNamespace().equals( destination.getNamespace() ) ) {
		return SIRVFSResult::VfsForbidden;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bInitialized ) {
		return SIRVFSResult::VfsStopped;
	}
	SIRVFSFileSource *pSource = nullptr;
	const SIRVFSResult eResolve = resolveSource( source, static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite ), &pSource );
	return eResolve == SIRVFSResult::VfsOk ? pSource->rename( source, destination ) : eResolve;
}

SIRVFSResult SIRVirtualFileSystem::writeAtomically( const SIRVFSAtomicWriteRequest& request ) noexcept
{
	if ( !request.Destination.isValid() || !request.Temporary.isValid() || request.Destination.isRoot() || request.Temporary.isRoot() ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	if ( !sirVFSWritable( request.Destination ) || !request.Destination.getNamespace().equals( request.Temporary.getNamespace() ) ) {
		return SIRVFSResult::VfsForbidden;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bInitialized ) {
		return SIRVFSResult::VfsStopped;
	}
	SIRVFSFileSource *pSource = nullptr;
	const SIRVFSResult eResolve = resolveSource( request.Destination, static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite ), &pSource );
	return eResolve == SIRVFSResult::VfsOk ? pSource->writeAtomically( request ) : eResolve;
}

SIRIOResult SIRVirtualFileSystem::submitRead( const SIRVFSReadRequest& rRequest, SIRIOHandle *pHandle ) noexcept
{
	if ( rRequest.pFile == nullptr || rRequest.destination.pData == nullptr || rRequest.destination.nSize == 0 || pHandle == nullptr ) {
		return SIRIOResult::InvalidArgument;
	}
	if ( m_pAsyncReadService == nullptr ) {
		return SIRIOResult::Failed;
	}

	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bInitialized ) {
		return SIRIOResult::Failed;
	}

	// Verify file is still live and has read access
	bool bFileValid = false;
	for ( const SIRLiveFile& entry : m_LiveFiles ) {
		if ( entry.pFile == rRequest.pFile ) {
			bFileValid = true;
			break;
		}
	}
	if ( !bFileValid ) {
		return SIRIOResult::StaleHandle;
	}

	return submitReadInternal( rRequest.pFile, rRequest.nOffset, rRequest.destination.pData, rRequest.destination.nSize, rRequest.nDeadlineTick, rRequest.nPriority, pHandle );
}

SIRIOResult SIRVirtualFileSystem::cancelRead( SIRIOHandle handle ) noexcept
{
	if ( m_pAsyncReadService == nullptr ) {
		return SIRIOResult::Failed;
	}
	return m_pAsyncReadService->cancel( handle );
}

uint32_t SIRVirtualFileSystem::collectReads( SIRIOCompletion *pCompletions, uint32_t nCapacity ) noexcept
{
	if ( m_pAsyncReadService == nullptr || pCompletions == nullptr ) {
		return 0;
	}
	return m_pAsyncReadService->collect( pCompletions, nCapacity );
}

SIRIOResult SIRVirtualFileSystem::submitReadInternal( SIRVFSFile *pFile, uint64_t nOffset, void *pDestination, uint64_t nBytes, uint64_t nDeadlineTick, uint8_t nPriority, SIRIOHandle *pHandle ) noexcept
{
	// For native files, we can use the native handle directly for async I/O
	// For pack files, we fall back to the callback-based approach
	void *pNativeHandle = pFile->getNativeHandle();
	
	SIRIORequest request{};
	if ( pNativeHandle != nullptr ) {
		// Native file - use direct platform file handle for async I/O
		request.pSource = pNativeHandle;
		request.pReadAt = nullptr; // Not used for native async I/O
	} else {
		// Pack file or other - use callback-based approach
		auto readCallback = []( void *pSource, uint64_t nOffset, SIRIOBytes destination, uint64_t *pTransferred ) noexcept -> SIRIOResult {
			SIRVFSFile *pVFSFile = static_cast<SIRVFSFile *>( pSource );
			return pVFSFile->readAt( nOffset, destination.pData, destination.nSize, pTransferred );
		};
		request.pSource = pFile;
		request.pReadAt = readCallback;
	}
	request.destination.pData = static_cast<uint8_t *>( pDestination );
	request.destination.nSize = nBytes;
	request.nOffset = nOffset;
	request.nBytes = nBytes;
	request.nDeadlineTick = nDeadlineTick;
	request.nPriority = nPriority;
	request.nSchedulingDomain = 0; // Will be filled from storage observation
	request.nFileGeneration = 0; // Will be filled from VFS file source

	return m_pAsyncReadService->submit( request, pHandle );
}
