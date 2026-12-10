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

#include <Core/Platform/Shared/Files/SIRPlatformFileSystem.h>
#include <Core/Config/SIRConfigAtomicFile.h>
#include <string.h>

SIRConfigAtomicFile::SIRConfigAtomicFile( void ) noexcept
	: m_File(),
	  m_TargetPath{},
	  m_TempPath{},
	  m_nMaxBytes( 0 ),
	  m_nWrittenBytes( 0 ),
	  m_bOpened( false ),
	  m_bFailed( false )
{
}

SIRConfigAtomicFile::~SIRConfigAtomicFile( void ) noexcept
{
	cancel();
}

SIRConfigSink SIRConfigAtomicFile::getSink( void ) noexcept
{
	return { this, sinkWrite };
}

SIRConfigResult SIRConfigAtomicFile::open( SIRStringView targetPath, SIRStringView tempPath, uint64_t nMaxBytes ) noexcept
{
	if ( m_bOpened || targetPath.isEmpty() || tempPath.isEmpty() || nMaxBytes == 0 || targetPath.equals( tempPath ) ) {
		return SIRConfigResult::ConfigInvalidArgument;
	}
	const uint32_t nFlags = static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) |
							static_cast<uint32_t>( SIRFileOpenFlag::FileOpenExclusive );
	if ( m_File.open( tempPath, nFlags ) != SIRFileResult::FileOk ) {
		return SIRConfigResult::ConfigIoError;
	}
	m_TargetPath = targetPath;
	m_TempPath = tempPath;
	m_nMaxBytes = nMaxBytes;
	m_nWrittenBytes = 0;
	m_bOpened = true;
	m_bFailed = false;
	return SIRConfigResult::ConfigOk;
}

SIRConfigResult SIRConfigAtomicFile::sinkWrite( void *pContext, const uint8_t *pBytes, uint64_t nBytes ) noexcept
{
	SIRConfigAtomicFile *pFile = static_cast<SIRConfigAtomicFile *>( pContext );
	if ( pFile == nullptr || !pFile->m_bOpened || pFile->m_bFailed || ( nBytes != 0 && pBytes == nullptr ) ) {
		return SIRConfigResult::ConfigInvalidArgument;
	}
	if ( nBytes > pFile->m_nMaxBytes - pFile->m_nWrittenBytes ) {
		pFile->m_bFailed = true;
		return SIRConfigResult::ConfigLimitExceeded;
	}
	if ( nBytes == 0 ) {
		return SIRConfigResult::ConfigOk;
	}
	uint64_t nTransferred = 0;
	if ( pFile->m_File.write( pBytes, nBytes, &nTransferred ) != SIRFileResult::FileOk || nTransferred != nBytes ) {
		pFile->m_bFailed = true;
		return SIRConfigResult::ConfigIoError;
	}
	pFile->m_nWrittenBytes += nBytes;
	return SIRConfigResult::ConfigOk;
}

SIRConfigResult SIRConfigAtomicFile::commit( void ) noexcept
{
	if ( !m_bOpened ) {
		return SIRConfigResult::ConfigInvalidArgument;
	}
	if ( m_bFailed ) {
		cancel();
		return SIRConfigResult::ConfigIoError;
	}
	const SIRFileResult eFlush = m_File.flush();
	const SIRFileResult eClose = m_File.close();
	if ( eFlush != SIRFileResult::FileOk || eClose != SIRFileResult::FileOk ||
		 SIRPlatformFileSystem::renameFileReplace( m_TempPath, m_TargetPath ) != SIRFileResult::FileOk ) {
		cancel();
		return SIRConfigResult::ConfigIoError;
	}
	m_bOpened = false;
	m_TempPath = {};
	m_TargetPath = {};
	return SIRConfigResult::ConfigOk;
}

void SIRConfigAtomicFile::cancel( void ) noexcept
{
	if ( !m_bOpened ) {
		return;
	}
	m_File.close();
	SIRPlatformFileSystem::removeFile( m_TempPath );
	m_bOpened = false;
	m_TargetPath = {};
	m_TempPath = {};
}

SIRConfigResult SIRConfigAtomicFile::read( SIRStringView path, uint8_t *pBytes, uint32_t nCapacity, uint32_t *pRead ) noexcept
{
	if ( path.isEmpty() || pBytes == nullptr || pRead == nullptr || nCapacity == 0 ) {
		return SIRConfigResult::ConfigInvalidArgument;
	}
	*pRead = 0;
	SIRPlatformFile file;
	const SIRFileResult eOpen = file.open( path, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) );
	if ( eOpen == SIRFileResult::FileNotFound ) {
		return SIRConfigResult::ConfigNotFound;
	}
	if ( eOpen != SIRFileResult::FileOk ) {
		return SIRConfigResult::ConfigIoError;
	}
	uint64_t nSize = 0;
	if ( file.getSize( &nSize ) != SIRFileResult::FileOk || nSize > nCapacity ) {
		file.close();
		return SIRConfigResult::ConfigLimitExceeded;
	}
	uint64_t nRead = 0;
	const SIRFileResult eRead = file.read( pBytes, nSize, &nRead );
	const SIRFileResult eClose = file.close();
	if ( ( eRead != SIRFileResult::FileOk && eRead != SIRFileResult::FileEndOfFile ) || nRead != nSize || eClose != SIRFileResult::FileOk ) {
		return SIRConfigResult::ConfigIoError;
	}
	*pRead = static_cast<uint32_t>( nRead );
	return SIRConfigResult::ConfigOk;
}
