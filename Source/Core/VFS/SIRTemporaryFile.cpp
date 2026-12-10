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

#include <Core/VFS/SIRTemporaryFile.h>

#include <atomic>
#include <stdio.h>

SIRTemporaryFile::SIRTemporaryFile( SIRTemporaryFile&& rOther ) noexcept
	: m_pVFS( rOther.m_pVFS ), m_pFile( rOther.m_pFile ), m_Path( rOther.m_Path ), m_Destination( rOther.m_Destination )
{
	rOther.m_pVFS = nullptr;
	rOther.m_pFile = nullptr;
	rOther.m_Path.clear();
	rOther.m_Destination.clear();
}

SIRTemporaryFile::~SIRTemporaryFile( void ) noexcept
{
	static_cast<void>( discard() );
}

SIRVFSResult SIRTemporaryFile::create( SIRVirtualFileSystem& rVFS, const SIRVFSPath& rDirectory, SIRStringView prefix, const SIRVFSPath *pDestination ) noexcept
{
	if ( m_pFile || !rDirectory.isValid() || prefix.size() > 32 ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	for ( char ch : prefix ) {
		const bool bAlpha = ( ch >= 'a' && ch <= 'z' ) || ( ch >= 'A' && ch <= 'Z' );
		const bool bDigit = ch >= '0' && ch <= '9';
		if ( !bAlpha && !bDigit && ch != '-' ) {
			return SIRVFSResult::VfsInvalidArgument;
		}
	}
	static std::atomic<uint64_t> s_nSequence{ 0 };
	for ( uint32_t i = 0; i < 128; ++i ) {
		const uint64_t nSequence = s_nSequence.fetch_add( 1, std::memory_order_relaxed );
		char szName[96];
		const int nLength = snprintf( szName, sizeof( szName ), ".stage-%.*s-%016llx.tmp", (int)prefix.size(), prefix.empty() ? "" : prefix.data(), (unsigned long long)nSequence );
		if ( nLength <= 0 || nLength >= (int)sizeof( szName ) ) {
			return SIRVFSResult::VfsInvalidArgument;
		}
		SIRVFSPath path;
		if ( rDirectory.tryJoin( { szName, (uint32_t)nLength }, path ) != SIRVFSPathResult::VfsPathOk ) {
			return SIRVFSResult::VfsInvalidArgument;
		}
		if ( pDestination && path == *pDestination ) {
			continue;
		}
		constexpr uint32_t FLAGS = 1u | 2u | 4u | 32u;
		const SIRFileResult eOpen = rVFS.open( path, FLAGS, &m_pFile );
		if ( eOpen == SIRFileResult::FileAlreadyExists ) {
			continue;
		}
		if ( eOpen == SIRFileResult::FileOk ) {
			m_pVFS = &rVFS;
			m_Path = path;
			return SIRVFSResult::VfsOk;
		}
		if ( eOpen == SIRFileResult::FileNoSpace ) {
			return SIRVFSResult::VfsNoCapacity;
		}
		if ( eOpen == SIRFileResult::FileAccessDenied ) {
			return SIRVFSResult::VfsForbidden;
		}
		return SIRVFSResult::VfsIoError;
	}
	return SIRVFSResult::VfsBusy;
}

SIRVFSResult SIRTemporaryFile::createTemporary( SIRVirtualFileSystem& rVFS, SIRStringView prefix ) noexcept
{
	SIRVFSPath directory;
	if ( directory.tryAssignRoot( "temp" ) != SIRVFSPathResult::VfsPathOk ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRVFSResult eResult = create( rVFS, directory, prefix );
	if ( eResult == SIRVFSResult::VfsOk ) {
		m_Destination.clear();
	}
	return eResult;
}

SIRVFSResult SIRTemporaryFile::createSiblingStage( SIRVirtualFileSystem& rVFS, const SIRVFSPath& rDestination ) noexcept
{
	SIRVFSPath directory;
	if ( rDestination.isRoot() || rDestination.getParentPath( directory ) != SIRVFSPathResult::VfsPathOk || isProjectPrivatePath( rDestination ) ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRVFSResult eResult = create( rVFS, directory, "publish", &rDestination );
	if ( eResult == SIRVFSResult::VfsOk ) {
		m_Destination = rDestination;
	}
	return eResult;
}

SIRVFSResult SIRTemporaryFile::commit( void ) noexcept
{
	if ( !m_pFile || !m_Destination.isValid() ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	return m_pVFS->finishTemporary( m_Path, &m_Destination, &m_pFile );
}

SIRVFSResult SIRTemporaryFile::discard( void ) noexcept
{
	return m_pFile ? m_pVFS->finishTemporary( m_Path, nullptr, &m_pFile ) : SIRVFSResult::VfsOk;
}
