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

#include <Scripting/Core/SIRScriptArtifactCache.h>
#include <Core/Platform/Shared/SIRFileLock.h>
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/VFS/SIRVFSNativeFile.h>
#include <Scripting/Core/SIRScriptSHA256.h>

#include <atomic>
#include <stdio.h>
#include <string.h>
#if defined( _WIN32 )
#include <Windows.h>
#include <process.h>
#else
#include <unistd.h>
#endif

static constexpr char s_szCacheMagic[8] = { 'S', 'I', 'R', 'C', 'A', 'S', '0', '1' };
static constexpr uint32_t s_nCacheVersion = 1;
static std::atomic<uint64_t> s_nCacheTempSerial( 1 );

static void scriptWriteLE32( uint8_t *pData, uint32_t nValue ) noexcept
{
	for ( uint32_t iByte = 0; iByte < 4; ++iByte ) {
		pData[iByte] = static_cast<uint8_t>( nValue >> ( iByte * 8 ) );
	}
}

static void scriptWriteLE64( uint8_t *pData, uint64_t nValue ) noexcept
{
	for ( uint32_t iByte = 0; iByte < 8; ++iByte ) {
		pData[iByte] = static_cast<uint8_t>( nValue >> ( iByte * 8 ) );
	}
}

static uint32_t scriptReadLE32( const uint8_t *pData ) noexcept
{
	uint32_t nValue = 0;
	for ( uint32_t iByte = 0; iByte < 4; ++iByte ) {
		nValue |= static_cast<uint32_t>( pData[iByte] ) << ( iByte * 8 );
	}
	return nValue;
}

static uint64_t scriptReadLE64( const uint8_t *pData ) noexcept
{
	uint64_t nValue = 0;
	for ( uint32_t iByte = 0; iByte < 8; ++iByte ) {
		nValue |= static_cast<uint64_t>( pData[iByte] ) << ( iByte * 8 );
	}
	return nValue;
}

static bool scriptIsPowerOfTwo( uint32_t nValue ) noexcept
{
	return nValue != 0 && ( nValue & ( nValue - 1 ) ) == 0;
}

// Cache policy: the sidecar lock is stable across artifact replacement and
// remains on disk while independently owned cache processes may be active.
static bool scriptMakeCacheLockPath( const char *pszArtifact, char *pszOutput, size_t nCapacity ) noexcept
{
	if ( pszArtifact == nullptr || pszOutput == nullptr || nCapacity == 0 ) {
		return false;
	}
	const int nLength = snprintf( pszOutput, nCapacity, "%s.lock", pszArtifact );
	return nLength > 0 && static_cast<size_t>( nLength ) < nCapacity;
}

SIRScriptArtifactCache::SIRScriptArtifactCache( void ) noexcept
	: m_szRoot{},
	  m_nMaximumArtifactBytes( 0 ),
	  m_OwnerThread( SIRThread::currentThreadId() )
{
}

bool SIRScriptArtifactCache::isOwnerThread( void ) const noexcept
{
	return SIRThread::isCurrentThread( m_OwnerThread );
}

bool SIRScriptArtifactCache::validKey( const SIRScriptCacheKey& key ) const noexcept
{
	uint8_t nCombined = 0;
	for ( uint32_t iByte = 0; iByte < sizeof( key.szDigest ); ++iByte ) {
		nCombined |= key.szDigest[iByte];
	}
	return nCombined != 0;
}

SIRScriptResult SIRScriptArtifactCache::configure( const char *szRoot, uint64_t nMaximumArtifactBytes ) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( m_nMaximumArtifactBytes != 0 ) {
		return SIRScriptResult::ScriptWrongState;
	}
	if ( szRoot == nullptr || nMaximumArtifactBytes == 0 || nMaximumArtifactBytes > UINT32_MAX ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	const size_t nLength = strlen( szRoot );
	if ( nLength == 0 || nLength >= MAX_PATH_BYTES - 140 ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	memcpy( m_szRoot, szRoot, nLength + 1 );
	strcpy( m_szVfsRoot, "cache:/" );
	m_nMaximumArtifactBytes = nMaximumArtifactBytes;
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptArtifactCache::makeKey( const void *pCanonicalRecipe, uint64_t nRecipeBytes, SIRScriptCacheKey *pKey ) noexcept
{
	if ( pCanonicalRecipe == nullptr || nRecipeBytes == 0 || pKey == nullptr || nRecipeBytes > UINT32_MAX ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	SIRScriptSHA256::digest( pCanonicalRecipe, nRecipeBytes, pKey->szDigest );
	return SIRScriptResult::ScriptOk;
}

bool SIRScriptArtifactCache::formatPath( const SIRScriptCacheKey& key, char szPath[MAX_PATH_BYTES] ) const noexcept
{
	if ( !validKey( key ) || m_nMaximumArtifactBytes == 0 ) {
		return false;
	}
	static constexpr char szHex[] = "0123456789abcdef";
	const size_t nRoot = strlen( m_szRoot );
	memcpy( szPath, m_szRoot, nRoot );
	size_t iCharacter = nRoot;
	if ( szPath[iCharacter - 1] != '/' && szPath[iCharacter - 1] != '\\' ) {
		szPath[iCharacter++] = '/';
	}
	for ( uint32_t iByte = 0; iByte < sizeof( key.szDigest ); ++iByte ) {
		szPath[iCharacter++] = szHex[key.szDigest[iByte] >> 4];
		szPath[iCharacter++] = szHex[key.szDigest[iByte] & 15];
	}
	static constexpr char szExtension[] = ".sirbc";
	memcpy( szPath + iCharacter, szExtension, sizeof( szExtension ) );
	return true;
}

bool SIRScriptArtifactCache::formatVfsPath( const SIRScriptCacheKey& key, char szPath[MAX_PATH_BYTES] ) const noexcept
{
	if ( !validKey( key ) || m_nMaximumArtifactBytes == 0 ) {
		return false;
	}
	static constexpr char szHex[] = "0123456789abcdef";
	static constexpr char szPrefix[] = "cache:/";
	const size_t nPrefix = sizeof( szPrefix ) - 1;
	memcpy( szPath, szPrefix, nPrefix );
	size_t iCharacter = nPrefix;
	for ( uint32_t iByte = 0; iByte < sizeof( key.szDigest ); ++iByte ) {
		szPath[iCharacter++] = szHex[key.szDigest[iByte] >> 4];
		szPath[iCharacter++] = szHex[key.szDigest[iByte] & 15];
	}
	static constexpr char szExtension[] = ".sirbc";
	memcpy( szPath + iCharacter, szExtension, sizeof( szExtension ) );
	return true;
}

bool SIRScriptArtifactCache::validDescriptor( const SIRScriptCachedArtifact& descriptor ) const noexcept
{
	const SIRScriptCodeArtifact& artifact = descriptor.artifact;
	return validKey( descriptor.key ) && artifact.nBackendId != 0 && artifact.nProgramId != 0 && artifact.nRevision != 0 && artifact.nFormatId != 0 &&
		   artifact.nSchemaFingerprint != 0 && artifact.nTargetId != 0 && artifact.nBuildFingerprint != 0 && descriptor.nBytes != 0 &&
		   descriptor.nBytes <= m_nMaximumArtifactBytes && descriptor.nAlignment <= 4096 && scriptIsPowerOfTwo( descriptor.nAlignment );
}

void SIRScriptArtifactCache::encodeHeader( const SIRScriptCachedArtifact& descriptor, uint8_t szHeader[HEADER_BYTES] ) noexcept
{
	memset( szHeader, 0, HEADER_BYTES );
	memcpy( szHeader, s_szCacheMagic, sizeof( s_szCacheMagic ) );
	scriptWriteLE32( szHeader + 8, s_nCacheVersion );
	const SIRScriptCodeArtifact& a = descriptor.artifact;
	const uint64_t szFields[7] = { a.nBackendId, a.nProgramId, a.nRevision, a.nFormatId, a.nSchemaFingerprint, a.nTargetId, a.nBuildFingerprint };
	for ( uint32_t iField = 0; iField < 7; ++iField ) {
		scriptWriteLE64( szHeader + 16 + iField * 8, szFields[iField] );
	}
	memcpy( szHeader + 72, descriptor.key.szDigest, 32 );
	memcpy( szHeader + 104, descriptor.szPayloadDigest, 32 );
	scriptWriteLE64( szHeader + 136, descriptor.nBytes );
	scriptWriteLE32( szHeader + 144, descriptor.nAlignment );
}

bool SIRScriptArtifactCache::decodeHeader( const uint8_t szHeader[HEADER_BYTES], SIRScriptCachedArtifact *pDescriptor ) noexcept
{
	if ( memcmp( szHeader, s_szCacheMagic, sizeof( s_szCacheMagic ) ) != 0 || scriptReadLE32( szHeader + 8 ) != s_nCacheVersion ||
		 scriptReadLE32( szHeader + 12 ) != 0 || scriptReadLE32( szHeader + 148 ) != 0 ) {
		return false;
	}
	SIRScriptCachedArtifact& entry = *pDescriptor;
	uint64_t *pszFields[7] = { &entry.artifact.nBackendId,
		&entry.artifact.nProgramId,
		&entry.artifact.nRevision,
		&entry.artifact.nFormatId,
		&entry.artifact.nSchemaFingerprint,
		&entry.artifact.nTargetId,
		&entry.artifact.nBuildFingerprint };
	for ( uint32_t iField = 0; iField < 7; ++iField ) {
		*pszFields[iField] = scriptReadLE64( szHeader + 16 + iField * 8 );
	}
	memcpy( entry.key.szDigest, szHeader + 72, 32 );
	memcpy( entry.szPayloadDigest, szHeader + 104, 32 );
	entry.nBytes = scriptReadLE64( szHeader + 136 );
	entry.nAlignment = scriptReadLE32( szHeader + 144 );
	return true;
}

bool SIRScriptArtifactCache::sameDescriptor( const SIRScriptCachedArtifact& a, const SIRScriptCachedArtifact& b ) noexcept
{
	return a.artifact.nBackendId == b.artifact.nBackendId && a.artifact.nProgramId == b.artifact.nProgramId && a.artifact.nRevision == b.artifact.nRevision &&
		   a.artifact.nFormatId == b.artifact.nFormatId && a.artifact.nSchemaFingerprint == b.artifact.nSchemaFingerprint &&
		   a.artifact.nTargetId == b.artifact.nTargetId && a.artifact.nBuildFingerprint == b.artifact.nBuildFingerprint && a.nBytes == b.nBytes &&
		   a.nAlignment == b.nAlignment && memcmp( a.key.szDigest, b.key.szDigest, 32 ) == 0 && memcmp( a.szPayloadDigest, b.szPayloadDigest, 32 ) == 0;
}

SIRScriptResult SIRScriptArtifactCache::store(
	const SIRScriptCodeArtifact& artifact,
	SIRScriptCacheKey key,
	const void *pBytes,
	uint64_t nBytes,
	uint32_t nAlignment,
	SIRScriptCachedArtifact *pDescriptor
) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( pBytes == nullptr || pDescriptor == nullptr || m_nMaximumArtifactBytes == 0 ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	SIRScriptCachedArtifact next{};
	next.artifact = artifact;
	next.key = key;
	next.nBytes = nBytes;
	next.nAlignment = nAlignment;
	if ( !validDescriptor( next ) ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	SIRScriptSHA256::digest( pBytes, nBytes, next.szPayloadDigest );
	char szVfsPath[MAX_PATH_BYTES];
	memset( szVfsPath, 0, sizeof( szVfsPath ) );
	if ( !formatVfsPath( key, szVfsPath ) ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}

	// A build-recipe key cannot silently change its output or target metadata.
	// Keep the entire validation-and-replacement transaction under one OS lock.
	char szFinal[MAX_PATH_BYTES];
	memset( szFinal, 0, sizeof( szFinal ) );
	if ( !formatPath( key, szFinal ) ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	char szLockPath[MAX_PATH_BYTES];
	memset( szLockPath, 0, sizeof( szLockPath ) );
	if ( !scriptMakeCacheLockPath( szFinal, szLockPath, sizeof( szLockPath ) ) ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	SIRFileLock lock( szLockPath );
	if ( !lock.isLocked() ) {
		return SIRScriptResult::ScriptBackendFailure;
	}

	// Check for existing artifact via VFS.
	SIRVFSNativeFile *pExistingNative = new SIRVFSNativeFile();
	SIRVFSFile *pExisting = pExistingNative;
	const SIRFileResult eOpen = SIRVirtualFileSystem::getSingleton()->open( szVfsPath, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ), &pExisting );
	if ( eOpen == SIRFileResult::FileOk ) {
		uint8_t szHeader[HEADER_BYTES];
		memset( szHeader, 0, sizeof( szHeader ) );
		SIRScriptCachedArtifact old{};
		uint64_t nTransferred = 0;
		bool bHeaderOk = false;
		if ( pExisting->read( szHeader, HEADER_BYTES, &nTransferred ) == SIRFileResult::FileOk && nTransferred == HEADER_BYTES ) {
			bHeaderOk = decodeHeader( szHeader, &old ) && validDescriptor( old );
		}
		if ( bHeaderOk ) {
			const bool bSame = sameDescriptor( old, next );
			bool bBytesMatch = bSame;
			uint8_t szRead[4096];
			memset( szRead, 0, sizeof( szRead ) );
			uint64_t nExamined = 0;
			while ( bBytesMatch && nExamined < nBytes ) {
				const uint64_t nNext =
					nBytes - nExamined < static_cast<uint64_t>( sizeof( szRead ) ) ? nBytes - nExamined : static_cast<uint64_t>( sizeof( szRead ) );
				uint64_t nRead = 0;
				if ( pExisting->read( szRead, nNext, &nRead ) != SIRFileResult::FileOk || nRead != nNext ) {
					bBytesMatch = false;
					break;
				}
				bBytesMatch = memcmp( szRead, static_cast<const uint8_t *>( pBytes ) + nExamined, static_cast<size_t>( nNext ) ) == 0;
				nExamined += nRead;
			}
			if ( bBytesMatch ) {
				uint8_t szExtra = 0;
				uint64_t nExtraRead = 0;
				const SIRFileResult eExtra = pExisting->read( &szExtra, 1, &nExtraRead );
				bBytesMatch = ( eExtra != SIRFileResult::FileOk || nExtraRead == 0 );
			}
			SIRVirtualFileSystem::getSingleton()->close( &pExisting );
			if ( bBytesMatch ) {
				*pDescriptor = next;
				return SIRScriptResult::ScriptDuplicate;
			}
			return SIRScriptResult::ScriptTypeMismatch;
		}
		SIRVirtualFileSystem::getSingleton()->close( &pExisting );
		// An incomplete or malformed prior write can be replaced atomically.
	} else {
		delete pExistingNative;
	}

	// Build header + payload in memory for atomic commit.
	uint8_t szHeader[HEADER_BYTES];
	memset( szHeader, 0, sizeof( szHeader ) );
	encodeHeader( next, szHeader );

	std::vector<uint8_t> szPayload;
	szPayload.resize( HEADER_BYTES + static_cast<size_t>( nBytes ) );
	memcpy( szPayload.data(), szHeader, HEADER_BYTES );
	memcpy( szPayload.data() + HEADER_BYTES, pBytes, static_cast<size_t>( nBytes ) );

	char szTemp[MAX_PATH_BYTES];
	memset( szTemp, 0, sizeof( szTemp ) );
#if defined( _WIN32 )
	const uint64_t nPID = static_cast<uint64_t>( _getpid() );
#else
	const uint64_t nPID = static_cast<uint64_t>( getpid() );
#endif
	const uint64_t nSerial = s_nCacheTempSerial.fetch_add( 1, std::memory_order_relaxed );
	if ( snprintf( szTemp, sizeof( szTemp ), "%s.tmp.%llu.%llu", szFinal, ( unsigned long long )nPID, ( unsigned long long )nSerial ) >=
		 static_cast<int>( sizeof( szTemp ) ) ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}

	SIRVFSAtomicWriteRequest request{};
	request.pszDestination = szFinal;
	request.pszTemporary = szTemp;
	request.pBytes = szPayload.data();
	request.nBytes = static_cast<uint64_t>( szPayload.size() );
	request.pExpectedBytes = nullptr;
	request.nExpectedBytes = 0;

	const SIRVFSResult eVfsResult = SIRVirtualFileSystem::getSingleton()->writeAtomically( request );
	if ( eVfsResult != SIRVFSResult::VfsOk ) {
		return SIRScriptResult::ScriptBackendFailure;
	}
	*pDescriptor = next;
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptArtifactCache::fetch( const SIRScriptCachedArtifact& descriptor, void *pOutput, uint64_t nCapacity ) const noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( !validDescriptor( descriptor ) || pOutput == nullptr || nCapacity < descriptor.nBytes ||
		 ( reinterpret_cast<uintptr_t>( pOutput ) & ( descriptor.nAlignment - 1 ) ) != 0 ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	char szVfsPath[MAX_PATH_BYTES];
	memset( szVfsPath, 0, sizeof( szVfsPath ) );
	if ( !formatVfsPath( descriptor.key, szVfsPath ) ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	SIRVFSNativeFile *pNativeFile = new SIRVFSNativeFile();
	SIRVFSFile *pFile = pNativeFile;
	const SIRFileResult eOpen = SIRVirtualFileSystem::getSingleton()->open( szVfsPath, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ), &pFile );
	if ( eOpen != SIRFileResult::FileOk ) {
		delete pNativeFile;
		return SIRScriptResult::ScriptNotFound;
	}
	uint8_t szHeader[HEADER_BYTES];
	memset( szHeader, 0, sizeof( szHeader ) );
	SIRScriptCachedArtifact found{};
	uint64_t nTransferred = 0;
	const bool bHeader =
		pFile->read( szHeader, HEADER_BYTES, &nTransferred ) == SIRFileResult::FileOk && nTransferred == HEADER_BYTES && decodeHeader( szHeader, &found );
	if ( !bHeader || !sameDescriptor( descriptor, found ) ) {
		SIRVirtualFileSystem::getSingleton()->close( &pFile );
		return SIRScriptResult::ScriptTypeMismatch;
	}
	nTransferred = 0;
	const bool bRead = pFile->read( pOutput, static_cast<uint64_t>( found.nBytes ), &nTransferred ) == SIRFileResult::FileOk &&
					   nTransferred == static_cast<uint64_t>( found.nBytes );
	uint8_t szExtra = 0;
	uint64_t nExtraRead = 0;
	const SIRFileResult eExtra = pFile->read( &szExtra, 1, &nExtraRead );
	const bool bClean = eExtra != SIRFileResult::FileOk || nExtraRead == 0;
	SIRVirtualFileSystem::getSingleton()->close( &pFile );
	if ( !bRead || !bClean ) {
		return SIRScriptResult::ScriptTypeMismatch;
	}
	uint8_t szDigest[32];
	memset( szDigest, 0, sizeof( szDigest ) );
	SIRScriptSHA256::digest( pOutput, found.nBytes, szDigest );
	return memcmp( szDigest, found.szPayloadDigest, sizeof( szDigest ) ) == 0 ? SIRScriptResult::ScriptOk : SIRScriptResult::ScriptTypeMismatch;
}

SIRScriptResult SIRScriptArtifactCache::erase( SIRScriptCacheKey key ) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	char szPath[MAX_PATH_BYTES];
	memset( szPath, 0, sizeof( szPath ) );
	if ( !formatPath( key, szPath ) ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	char szLockPath[MAX_PATH_BYTES];
	memset( szLockPath, 0, sizeof( szLockPath ) );
	if ( !scriptMakeCacheLockPath( szPath, szLockPath, sizeof( szLockPath ) ) ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	SIRFileLock lock( szLockPath );
	if ( !lock.isLocked() ) {
		return SIRScriptResult::ScriptBackendFailure;
	}
	char szVfsPath[MAX_PATH_BYTES];
	memset( szVfsPath, 0, sizeof( szVfsPath ) );
	if ( !formatVfsPath( key, szVfsPath ) ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	const SIRVFSResult eVfsResult = SIRVirtualFileSystem::getSingleton()->remove( szVfsPath );
	if ( eVfsResult != SIRVFSResult::VfsOk ) {
		return SIRScriptResult::ScriptNotFound;
	}
	return SIRScriptResult::ScriptOk;
}
