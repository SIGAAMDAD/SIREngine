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

#include <Core/VFS/SIRProjectPaths.h>

#include <stdio.h>
#include <chrono>
#include <atomic>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>

static SIRVFSResult pathFileResult( SIRFileResult eResult ) noexcept
{
	switch ( eResult ) {
	case SIRFileResult::FileOk:
		return SIRVFSResult::VfsOk;
	case SIRFileResult::FileNotFound:
		return SIRVFSResult::VfsNotFound;
	case SIRFileResult::FileAccessDenied:
		return SIRVFSResult::VfsForbidden;
	case SIRFileResult::FileNoSpace:
		return SIRVFSResult::VfsNoCapacity;
	case SIRFileResult::FileAlreadyExists:
		return SIRVFSResult::VfsBusy;
	case SIRFileResult::FileInvalidArgument:
		return SIRVFSResult::VfsInvalidArgument;
	default:
		return SIRVFSResult::VfsIoError;
	}
}

// Only used on an owned or authenticated abandoned session under the registry
// lock. Never descend into links.
struct SIRSessionCleanup
{
	const SIRPlatformRootDirectory *pRoot;
	SIRVFSPath Path;
	SIRFileResult eResult;
	uint32_t nDepth;
};

static bool cleanupSessionEntry( SIRStringView name, const SIRFileInfo *pInfo, void *pContext ) noexcept
{
	SIRSessionCleanup& rContext = *static_cast<SIRSessionCleanup *>( pContext );
	SIRVFSPath path = rContext.Path;
	if ( path.tryAppend( name ) != SIRVFSPathResult::Ok ) {
		rContext.eResult = SIRFileResult::FileInvalidArgument;
		return false;
	}
	if ( pInfo->bDirectory ) {
		if ( rContext.nDepth == 64 ) {
			rContext.eResult = SIRFileResult::FileOutOfRange;
			return false;
		}
		SIRSessionCleanup child{ rContext.pRoot, path, SIRFileResult::FileOk, rContext.nDepth + 1 };
		const SIRFileResult eEnumerate = rContext.pRoot->enumerate( path.getRelativePath(), cleanupSessionEntry, &child );
		if ( eEnumerate != SIRFileResult::FileOk || child.eResult != SIRFileResult::FileOk ) {
			rContext.eResult = eEnumerate != SIRFileResult::FileOk ? eEnumerate : child.eResult;
			return false;
		}
	}
	rContext.eResult = rContext.pRoot->remove( path.getRelativePath() );
	return rContext.eResult == SIRFileResult::FileOk;
}

static SIRFileResult cleanupSession( const SIRPlatformRootDirectory& rRoot, SIRStringView session ) noexcept
{
	SIRSessionCleanup context{ &rRoot, {}, SIRFileResult::FileOk, 0 };
	if ( context.Path.tryAssignRoot( "temp" ) != SIRVFSPathResult::Ok || context.Path.tryAppend( session ) != SIRVFSPathResult::Ok ) {
		return SIRFileResult::FileInvalidArgument;
	}
	const SIRFileResult eEnumerate = rRoot.enumerate( session, cleanupSessionEntry, &context );
	if ( eEnumerate == SIRFileResult::FileNotFound ) {
		return SIRFileResult::FileOk;
	}
	if ( eEnumerate != SIRFileResult::FileOk || context.eResult != SIRFileResult::FileOk ) {
		return eEnumerate != SIRFileResult::FileOk ? eEnumerate : context.eResult;
	}
	return rRoot.remove( session );
}

static bool isSessionName( SIRStringView name ) noexcept
{
	if ( name.size() != 41 || !name.starts_with( "session-" ) || name[24] != '-' ) {
		return false;
	}
	for ( uint32_t i = 8; i < name.size(); ++i ) {
		if ( i == 24 ) {
			continue;
		}
		const char ch = name[i];
		if ( !( ch >= '0' && ch <= '9' ) && !( ch >= 'a' && ch <= 'f' ) ) {
			return false;
		}
	}
	return true;
}

struct SIRSessionRecovery
{
	const SIRPlatformRootDirectory *pRoot;
	uint32_t nRemaining;
};

static bool recoverSession( SIRStringView name, const SIRFileInfo *pInfo, void *pContext ) noexcept
{
	SIRSessionRecovery& rContext = *static_cast<SIRSessionRecovery *>( pContext );
	if ( !pInfo->bDirectory || !isSessionName( name ) ) {
		return true;
	}
	if ( !rContext.nRemaining ) {
		return false;
	}
	--rContext.nRemaining;
	SIRPlatformRootDirectory session;
	if ( rContext.pRoot->openDirectory( name, false, &session ) != SIRFileResult::FileOk ) {
		return true;
	}
	SIRFileInfo info{};
	if ( session.query( ".owner.lock", &info ) != SIRFileResult::FileOk || !info.bRegularFile ) {
		return true;
	}
	SIRFileLock ownership;
	if ( ownership.tryLock( session, ".owner.lock" ) == SIRFileResult::FileOk ) {
		// All session lock acquisition is serialized by the persistent registry lock.
		// It is now safe to release and remove this abandoned session's lock file.
		ownership.unlock();
		static_cast<void>( session.close() );
		static_cast<void>( cleanupSession( *rContext.pRoot, name ) );
	}
	return true;
}

SIRProjectPaths::~SIRProjectPaths( void ) noexcept
{
	const SIRVFSResult eResult = shutdown();
	SIR_CHECK( eResult == SIRVFSResult::VfsOk );
}

SIRVFSResult SIRProjectPaths::mount( SIRStringView name, const SIRPlatformRootDirectory& rRoot, SIRStringView relative, uint64_t nId ) noexcept
{
	SIRVFSMountDescriptor descriptor{};
	if ( !descriptor.Name.tryAssign( name ) ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	descriptor.nSourceId = nId;
	descriptor.nSourceRevision = 1;
	descriptor.nAllowedOps = 7;
	descriptor.eKind = SIRVFSBackendKind::VfsBackendDirectory;
	descriptor.bTrusted = true;
	const SIRVFSResult eResult = m_pVFS->mountRootedDirectory( descriptor, relative, &m_szMounts[m_nMounts], &rRoot );
	if ( eResult == SIRVFSResult::VfsOk ) {
		static_cast<void>( m_szNames[m_nMounts].tryAssign( name ) );
		++m_nMounts;
	}
	return eResult;
}

static bool isAbsoluteRoot( SIRStringView path ) noexcept
{
#if SIR_PLATFORM_WIN32
	if ( path.size() >= 3 && path[1] == ':' ) {
		const char ch = path[0];
		return ( ( ch >= 'A' && ch <= 'Z' ) || ( ch >= 'a' && ch <= 'z' ) ) && ( path[2] == '/' || path[2] == '\\' );
	}
	return path.size() >= 3 && path[0] == '\\' && path[1] == '\\';
#else
	return !path.empty() && path[0] == '/';
#endif
}

SIRVFSResult SIRProjectPaths::initialize( SIRVirtualFileSystem& rVFS, const SIRProjectPathsConfig& rConfig ) noexcept
{
	if ( m_pVFS || rConfig.nFirstSourceId == 0 || rConfig.nFirstSourceId > UINT64_MAX - 7 ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	if ( !isAbsoluteRoot( rConfig.User ) ||
		 ( rVFS.isEditor() ? !isAbsoluteRoot( rConfig.Project ) : ( !isAbsoluteRoot( rConfig.Cache ) || !isAbsoluteRoot( rConfig.Temp ) ) ) ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	SIRPlatformRootDirectory project;
	SIRPlatformRootDirectory user;
	SIRPlatformRootDirectory cache;
	SIRFileResult eFile = user.openRoot( rConfig.User );
	if ( eFile != SIRFileResult::FileOk ) {
		return pathFileResult( eFile );
	}
	if ( rVFS.isEditor() ) {
		eFile = project.openRoot( rConfig.Project );
		if ( eFile == SIRFileResult::FileOk ) {
			eFile = project.openDirectory( ".sir/temp", true, &m_TempParent );
		}
	} else {
		eFile = cache.openRoot( rConfig.Cache );
		if ( eFile == SIRFileResult::FileOk ) {
			eFile = m_TempParent.openRoot( rConfig.Temp );
		}
	}
	if ( eFile != SIRFileResult::FileOk ) {
		static_cast<void>( m_TempParent.close() );
		return pathFileResult( eFile );
	}
	SIRFileLock registry;
	eFile = registry.tryLock( m_TempParent, ".sessions.lock" );
	if ( eFile != SIRFileResult::FileOk ) {
		static_cast<void>( m_TempParent.close() );
		return pathFileResult( eFile );
	}
	SIRSessionRecovery recovery{ &m_TempParent, 128 };
	static_cast<void>( m_TempParent.enumerate( {}, recoverSession, &recovery ) );
	m_pVFS = &rVFS;
	static std::atomic<uint64_t> s_nSequence{ 0 };
	const uint64_t nTime = static_cast<uint64_t>( std::chrono::steady_clock::now().time_since_epoch().count() );
	for ( uint32_t i = 0; i < 128; ++i ) {
		char szSession[64];
		const uint64_t nSequence = s_nSequence.fetch_add( 1, std::memory_order_relaxed );
		const int nLength = snprintf( szSession, sizeof( szSession ), "session-%016llx-%016llx", ( unsigned long long )nTime, ( unsigned long long )nSequence );
		if ( nLength <= 0 || nLength >= ( int )sizeof( szSession ) ) {
			eFile = SIRFileResult::FileInvalidArgument;
			break;
		}
		eFile = m_TempParent.createDirectory( { szSession, ( uint32_t )nLength }, false );
		if ( eFile == SIRFileResult::FileOk ) {
			static_cast<void>( m_Session.tryAssign( SIRStringView( szSession, ( uint32_t )nLength ) ) );
			SIRPlatformRootDirectory session;
			eFile = m_TempParent.openDirectory( m_Session.getView(), false, &session );
			if ( eFile == SIRFileResult::FileOk ) {
				eFile = m_SessionLock.tryLock( session, ".owner.lock" );
			}
			break;
		}
		if ( eFile != SIRFileResult::FileAlreadyExists ) {
			break;
		}
	}
	registry.unlock();
	SIRVFSResult eResult = pathFileResult( eFile );
	uint64_t nId = rConfig.nFirstSourceId;
	if ( eResult == SIRVFSResult::VfsOk ) {
		eResult = mount( "user", user, {}, nId++ );
	}
	if ( eResult == SIRVFSResult::VfsOk ) {
		eResult = mount( "temp", m_TempParent, m_Session.getView(), nId++ );
	}
	if ( eResult == SIRVFSResult::VfsOk && rVFS.isEditor() ) {
		eResult = mount( "res", project, {}, nId++ );
		const char *szNames[] = { "cache", "imported", "exported", "editor" };
		const char *szDirectories[] = { ".sir/cache", ".sir/imported", ".sir/exported", ".sir/editor" };
		for ( uint32_t i = 0; i < 4 && eResult == SIRVFSResult::VfsOk; ++i ) {
			const SIRStringView relative = SIRStringView::fromCString( szDirectories[i] );
			eResult = pathFileResult( project.createDirectory( relative, true ) );
			if ( eResult == SIRVFSResult::VfsOk ) {
				eResult = mount( SIRStringView::fromCString( szNames[i] ), project, relative, nId++ );
			}
		}
	} else if ( eResult == SIRVFSResult::VfsOk ) {
		eResult = mount( "cache", cache, {}, nId++ );
	}
	if ( eResult != SIRVFSResult::VfsOk ) {
		static_cast<void>( shutdown() );
	}
	return eResult;
}

SIRVFSResult SIRProjectPaths::shutdown( void ) noexcept
{
	if ( !m_pVFS ) {
		return SIRVFSResult::VfsOk;
	}
	// Bootstrap/teardown is externally serialized. Do not partially unmount a
	// live project if any owned directory still has a file or cache lease.
	{
		const SIRScopedLock<SIRMutex> guard( m_pVFS->m_Mutex );
		for ( uint32_t i = 0; i < m_nMounts; ++i ) {
			SIRVFSFileSource *pSource = m_pVFS->findSource( m_szMounts[i].nSlot, m_szMounts[i].nGeneration );
			if ( pSource && m_pVFS->hasLiveFiles( pSource ) ) {
				return SIRVFSResult::VfsBusy;
			}
		}
	}
	while ( m_nMounts ) {
		const SIRVFSResult eResult = m_pVFS->unmountDirectory( m_szMounts[m_nMounts - 1] );
		if ( eResult != SIRVFSResult::VfsOk ) {
			return eResult;
		}
		--m_nMounts;
	}
	if ( !m_Session.getView().empty() ) {
		SIRFileLock registry;
		const SIRFileResult eLock = registry.tryLock( m_TempParent, ".sessions.lock" );
		if ( eLock != SIRFileResult::FileOk ) {
			return pathFileResult( eLock );
		}
		m_SessionLock.unlock();
		const SIRFileResult eCleanup = cleanupSession( m_TempParent, m_Session.getView() );
		if ( eCleanup != SIRFileResult::FileOk ) {
			return pathFileResult( eCleanup );
		}
		m_Session.clear();
	}
	static_cast<void>( m_TempParent.close() );
	m_pVFS = nullptr;
	return SIRVFSResult::VfsOk;
}

SIRVFSPathResult SIRProjectPaths::getRoot( SIRStringView name, SIRVFSPath& rPath ) const noexcept
{
	for ( uint32_t i = 0; i < m_nMounts; ++i ) {
		if ( m_szNames[i].getView().equals( name ) ) {
			return rPath.tryAssignRoot( name );
		}
	}
	return SIRVFSPathResult::InvalidNamespace;
}
