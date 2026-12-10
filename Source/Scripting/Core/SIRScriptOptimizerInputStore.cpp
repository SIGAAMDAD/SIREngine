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

#include <Scripting/Core/SIRScriptOptimizerInputStore.h>
#include <Scripting/Core/SIRScriptSHA256.h>
#include <Scripting/Core/SIRScriptOptimizationRecipe.h>
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/VFS/SIRVFSNativeFile.h>

#include <atomic>
#include <stdio.h>
#include <string.h>
#if defined( _WIN32 )
#include <Windows.h>
#include <process.h>
#else
#include <unistd.h>
#endif

static constexpr uint8_t s_szInputMagic[8] = { 'S', 'I', 'R', 'I', 'N', 'P', '0', '1' };
static std::atomic<uint64_t> s_nInputSerial( 1 );

static void inputWrite32( uint8_t *pData, uint32_t nValue ) noexcept
{
	for ( uint32_t i = 0; i < 4; ++i ) {
		pData[i] = static_cast<uint8_t>( nValue >> ( i * 8 ) );
	}
}

static void inputWrite64( uint8_t *pData, uint64_t nValue ) noexcept
{
	for ( uint32_t i = 0; i < 8; ++i ) {
		pData[i] = static_cast<uint8_t>( nValue >> ( i * 8 ) );
	}
}

static uint32_t inputRead32( const uint8_t *pData ) noexcept
{
	uint32_t nValue = 0;
	for ( uint32_t i = 0; i < 4; ++i ) {
		nValue |= static_cast<uint32_t>( pData[i] ) << ( i * 8 );
	}
	return nValue;
}

static uint64_t inputRead64( const uint8_t *pData ) noexcept
{
	uint64_t nValue = 0;
	for ( uint32_t i = 0; i < 8; ++i ) {
		nValue |= static_cast<uint64_t>( pData[i] ) << ( i * 8 );
	}
	return nValue;
}

static bool inputNonzeroKey( const SIRScriptCacheKey& key ) noexcept
{
	uint8_t nMask = 0;
	for ( uint32_t i = 0; i < sizeof( key.szDigest ); ++i ) {
		nMask |= key.szDigest[i];
	}
	return nMask != 0;
}

SIRScriptOptimizerInputStore::SIRScriptOptimizerInputStore( void ) noexcept
	: m_szRoot{},
	  m_nMaximumInputBytes( 0 ),
	  m_nMaximumRecipeBytes( 0 ),
	  m_OwnerThread( SIRThread::currentThreadId() )
{
}

bool SIRScriptOptimizerInputStore::isOwnerThread( void ) const noexcept
{
	return SIRThread::isCurrentThread( m_OwnerThread );
}

SIRScriptResult SIRScriptOptimizerInputStore::configure( const char *pszRoot, uint64_t nMaximumInputBytes, uint64_t nMaximumRecipeBytes ) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( m_nMaximumInputBytes != 0 ) {
		return SIRScriptResult::ScriptWrongState;
	}
	if ( pszRoot == nullptr || nMaximumInputBytes == 0 || nMaximumInputBytes > UINT32_MAX || nMaximumRecipeBytes == 0 || nMaximumRecipeBytes > 65536 ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	const size_t nLength = strlen( pszRoot );
	if ( nLength == 0 || nLength >= MAX_PATH_BYTES - 150 ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	memcpy( m_szRoot, pszRoot, nLength + 1 );
	memcpy( m_szVfsRoot, "cache:/", 8 );
	m_nMaximumInputBytes = nMaximumInputBytes;
	m_nMaximumRecipeBytes = nMaximumRecipeBytes;
	return SIRScriptResult::ScriptOk;
}

bool SIRScriptOptimizerInputStore::formatPath( const SIRScriptCacheKey& key, char szPath[MAX_PATH_BYTES] ) const noexcept
{
	if ( m_nMaximumInputBytes == 0 || !inputNonzeroKey( key ) ) {
		return false;
	}
	static constexpr char szHex[] = "0123456789abcdef";
	const size_t nRoot = strlen( m_szRoot );
	memcpy( szPath, m_szRoot, nRoot );
	size_t nOffset = nRoot;
	if ( szPath[nOffset - 1] != '/' && szPath[nOffset - 1] != '\\' ) {
		szPath[nOffset++] = '/';
	}
	for ( uint32_t i = 0; i < sizeof( key.szDigest ); ++i ) {
		szPath[nOffset++] = szHex[key.szDigest[i] >> 4];
		szPath[nOffset++] = szHex[key.szDigest[i] & 15];
	}
	static constexpr char szSuffix[] = ".sirinput";
	memcpy( szPath + nOffset, szSuffix, sizeof( szSuffix ) );
	return true;
}

bool SIRScriptOptimizerInputStore::formatVfsPath( const SIRScriptCacheKey& key, char szVfsPath[MAX_PATH_BYTES] ) const noexcept
{
	if ( m_nMaximumInputBytes == 0 || !inputNonzeroKey( key ) ) {
		return false;
	}
	const size_t nRoot = strlen( m_szVfsRoot );
	memcpy( szVfsPath, m_szVfsRoot, nRoot );
	size_t nOffset = nRoot;
	if ( szVfsPath[nOffset - 1] != '/' ) {
		szVfsPath[nOffset++] = '/';
	}
	static constexpr char szHex[] = "0123456789abcdef";
	for ( uint32_t i = 0; i < sizeof( key.szDigest ); ++i ) {
		szVfsPath[nOffset++] = szHex[key.szDigest[i] >> 4];
		szVfsPath[nOffset++] = szHex[key.szDigest[i] & 15];
	}
	static constexpr char szSuffix[] = ".sirinput";
	memcpy( szVfsPath + nOffset, szSuffix, sizeof( szSuffix ) );
	return true;
}

void SIRScriptOptimizerInputStore::encodeHeader(
	const SIRScriptOptimizationRequest& request,
	uint64_t nRecipeBytes,
	const uint8_t szInputDigest[32],
	uint8_t szHeader[HEADER_BYTES]
) noexcept
{
	memset( szHeader, 0, HEADER_BYTES );
	memcpy( szHeader, s_szInputMagic, 8 );
	inputWrite32( szHeader + 8, 1 );
	inputWrite32( szHeader + 12, HEADER_BYTES );
	const SIRScriptCodeArtifact& artifact = request.artifact;
	const uint64_t szFields[7] = { artifact.nBackendId,
		artifact.nProgramId,
		artifact.nRevision,
		artifact.nFormatId,
		artifact.nSchemaFingerprint,
		artifact.nTargetId,
		artifact.nBuildFingerprint };
	for ( uint32_t i = 0; i < 7; ++i ) {
		inputWrite64( szHeader + 16 + 8 * i, szFields[i] );
	}
	memcpy( szHeader + 72, request.key.szDigest, 32 );
	inputWrite32( szHeader + 104, static_cast<uint32_t>( request.eTier ) );
	inputWrite32( szHeader + 108, request.nFlags );
	inputWrite64( szHeader + 112, request.nInputBytes );
	inputWrite64( szHeader + 120, nRecipeBytes );
	memcpy( szHeader + 128, request.key.szDigest, 32 );
	memcpy( szHeader + 160, szInputDigest, 32 );
	SIRScriptSHA256::digest( szHeader, 192, szHeader + 192 );
}

bool SIRScriptOptimizerInputStore::validHeader(
	const SIRScriptOptimizationRequest& request,
	const uint8_t szHeader[HEADER_BYTES],
	uint64_t nMaximumRecipeBytes,
	uint64_t *pRecipeBytes
) noexcept
{
	if ( memcmp( szHeader, s_szInputMagic, 8 ) != 0 || inputRead32( szHeader + 8 ) != 1 || inputRead32( szHeader + 12 ) != HEADER_BYTES ) {
		return false;
	}
	uint8_t szDigest[32];
	memset( szDigest, 0, sizeof( szDigest ) );
	SIRScriptSHA256::digest( szHeader, 192, szDigest );
	if ( memcmp( szDigest, szHeader + 192, 32 ) != 0 ) {
		return false;
	}
	const SIRScriptCodeArtifact& artifact = request.artifact;
	const uint64_t szFields[7] = { artifact.nBackendId,
		artifact.nProgramId,
		artifact.nRevision,
		artifact.nFormatId,
		artifact.nSchemaFingerprint,
		artifact.nTargetId,
		artifact.nBuildFingerprint };
	for ( uint32_t i = 0; i < 7; ++i ) {
		if ( inputRead64( szHeader + 16 + 8 * i ) != szFields[i] ) {
			return false;
		}
	}
	const uint64_t nRecipeBytes = inputRead64( szHeader + 120 );
	if ( nRecipeBytes == 0 || nRecipeBytes > nMaximumRecipeBytes || memcmp( szHeader + 72, request.key.szDigest, 32 ) != 0 ||
		 memcmp( szHeader + 128, request.key.szDigest, 32 ) != 0 || inputRead32( szHeader + 104 ) != static_cast<uint32_t>( request.eTier ) ||
		 inputRead32( szHeader + 108 ) != request.nFlags || inputRead64( szHeader + 112 ) != request.nInputBytes ) {
		return false;
	}
	*pRecipeBytes = nRecipeBytes;
	return true;
}

SIRScriptResult SIRScriptOptimizerInputStore::readHeader(
	const SIRScriptOptimizationRequest& request,
	uint8_t szHeader[HEADER_BYTES],
	uint64_t *pRecipeBytes
) const noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	uint8_t szWire[SIRScriptOptimizationProtocol::REQUEST_BYTES];
	memset( szWire, 0, sizeof( szWire ) );
	if ( m_nMaximumInputBytes == 0 || request.nInputBytes > m_nMaximumInputBytes ||
		 SIRScriptOptimizationProtocol::encodeRequest( request, szWire ) != SIRScriptResult::ScriptOk ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	char szVfsPath[MAX_PATH_BYTES];
	memset( szVfsPath, 0, sizeof( szVfsPath ) );
	if ( !formatVfsPath( request.key, szVfsPath ) ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	SIRVFSNativeFile *pNativeFile = new SIRVFSNativeFile();
	SIRVFSFile *pFile = pNativeFile;
	const SIRFileResult eOpen = SIRVirtualFileSystem::getSingleton()->open( szVfsPath, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ), &pFile );
	if ( eOpen != SIRFileResult::FileOk ) {
		delete pNativeFile;
		return SIRScriptResult::ScriptNotFound;
	}
	uint64_t nTransferred = 0;
	const bool bRead = pFile->read( szHeader, HEADER_BYTES, &nTransferred ) == SIRFileResult::FileOk && nTransferred == HEADER_BYTES;
	SIRVirtualFileSystem::getSingleton()->close( &pFile );
	return bRead && validHeader( request, szHeader, m_nMaximumRecipeBytes, pRecipeBytes ) ? SIRScriptResult::ScriptOk : SIRScriptResult::ScriptTypeMismatch;
}

SIRScriptResult SIRScriptOptimizerInputStore::inspect( const SIRScriptOptimizationRequest& request, uint64_t *pRecipeBytes ) const noexcept
{
	if ( pRecipeBytes == nullptr ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	uint8_t szHeader[HEADER_BYTES];
	memset( szHeader, 0, sizeof( szHeader ) );
	return readHeader( request, szHeader, pRecipeBytes );
}

SIRScriptResult SIRScriptOptimizerInputStore::fetch( const SIRScriptOptimizationRequest& request, SIRScriptOptimizerInputBuffers *pBuffers ) const noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( pBuffers == nullptr || pBuffers->pRecipe == nullptr || pBuffers->pInput == nullptr || pBuffers->nInputCapacity < request.nInputBytes ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	uint8_t szHeader[HEADER_BYTES];
	memset( szHeader, 0, sizeof( szHeader ) );
	uint64_t nRecipeBytes = 0;
	const SIRScriptResult eHeader = readHeader( request, szHeader, &nRecipeBytes );
	if ( eHeader != SIRScriptResult::ScriptOk ) {
		return eHeader;
	}
	if ( nRecipeBytes > pBuffers->nRecipeCapacity ) {
		return SIRScriptResult::ScriptCapacityExceeded;
	}
	char szVfsPath[MAX_PATH_BYTES];
	memset( szVfsPath, 0, sizeof( szVfsPath ) );
	if ( !formatVfsPath( request.key, szVfsPath ) ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	SIRVFSNativeFile *pNativeFile = new SIRVFSNativeFile();
	SIRVFSFile *pFile = pNativeFile;
	const SIRFileResult eOpen = SIRVirtualFileSystem::getSingleton()->open( szVfsPath, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ), &pFile );
	if ( eOpen != SIRFileResult::FileOk ) {
		delete pNativeFile;
		return SIRScriptResult::ScriptNotFound;
	}
	uint8_t szAgain[HEADER_BYTES];
	memset( szAgain, 0, sizeof( szAgain ) );
	uint64_t nTransferred = 0;
	const bool bHeader = pFile->read( szAgain, HEADER_BYTES, &nTransferred ) == SIRFileResult::FileOk && nTransferred == HEADER_BYTES &&
						 validHeader( request, szAgain, m_nMaximumRecipeBytes, &nAgain ) && nAgain == nRecipeBytes &&
						 memcmp( szHeader, szAgain, HEADER_BYTES ) == 0;
	nTransferred = 0;
	const bool bReadRecipe = pFile->read( pBuffers->pRecipe, static_cast<uint64_t>( nRecipeBytes ), &nTransferred ) == SIRFileResult::FileOk &&
							 nTransferred == static_cast<uint64_t>( nRecipeBytes );
	nTransferred = 0;
	const bool bReadInput = pFile->read( pBuffers->pInput, static_cast<uint64_t>( request.nInputBytes ), &nTransferred ) == SIRFileResult::FileOk &&
							nTransferred == static_cast<uint64_t>( request.nInputBytes );
	uint8_t szExtra = 0;
	uint64_t nExtraRead = 0;
	const SIRFileResult eExtra = pFile->read( &szExtra, 1, &nExtraRead );
	const bool bEOF = eExtra != SIRFileResult::FileOk || nExtraRead == 0;
	SIRVirtualFileSystem::getSingleton()->close( &pFile );
	if ( !bEOF ) {
		return SIRScriptResult::ScriptTypeMismatch;
	}
	uint8_t szRecipeDigest[32];
	memset( szRecipeDigest, 0, sizeof( szRecipeDigest ) );
	uint8_t szInputDigest[32];
	memset( szInputDigest, 0, sizeof( szInputDigest ) );
	SIRScriptSHA256::digest( pBuffers->pRecipe, nRecipeBytes, szRecipeDigest );
	SIRScriptSHA256::digest( pBuffers->pInput, request.nInputBytes, szInputDigest );
	if ( memcmp( szRecipeDigest, szHeader + 128, 32 ) != 0 || memcmp( szInputDigest, szHeader + 160, 32 ) != 0 ||
		 SIRScriptOptimizationRecipe::verify( request, pBuffers->pInput, pBuffers->pRecipe, nRecipeBytes ) != SIRScriptResult::ScriptOk ) {
		return SIRScriptResult::ScriptTypeMismatch;
	}
	pBuffers->nRecipeBytes = nRecipeBytes;
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptOptimizerInputStore::stage(
	const SIRScriptOptimizationRequest& request,
	const void *pRecipe,
	uint64_t nRecipeBytes,
	const void *pInput
) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	uint8_t szWire[SIRScriptOptimizationProtocol::REQUEST_BYTES];
	memset( szWire, 0, sizeof( szWire ) );
	if ( m_nMaximumInputBytes == 0 || pRecipe == nullptr || pInput == nullptr || nRecipeBytes == 0 || nRecipeBytes > m_nMaximumRecipeBytes ||
		 request.nInputBytes > m_nMaximumInputBytes || SIRScriptOptimizationProtocol::encodeRequest( request, szWire ) != SIRScriptResult::ScriptOk ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	SIRScriptCacheKey digest{};
	if ( SIRScriptArtifactCache::makeKey( pRecipe, nRecipeBytes, &digest ) != SIRScriptResult::ScriptOk ||
		 memcmp( digest.szDigest, request.key.szDigest, 32 ) != 0 ||
		 SIRScriptOptimizationRecipe::verify( request, pInput, pRecipe, nRecipeBytes ) != SIRScriptResult::ScriptOk ) {
		return SIRScriptResult::ScriptTypeMismatch;
	}
	uint8_t szInputDigest[32];
	memset( szInputDigest, 0, sizeof( szInputDigest ) );
	SIRScriptSHA256::digest( pInput, request.nInputBytes, szInputDigest );
	uint8_t szHeader[HEADER_BYTES];
	memset( szHeader, 0, sizeof( szHeader ) );
	encodeHeader( request, nRecipeBytes, szInputDigest, szHeader );
	char szFinal[MAX_PATH_BYTES];
	memset( szFinal, 0, sizeof( szFinal ) );
	if ( !formatPath( request.key, szFinal ) ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}

	// Check for existing artifact via VFS.
	char szVfsPath[MAX_PATH_BYTES];
	memset( szVfsPath, 0, sizeof( szVfsPath ) );
	if ( !formatVfsPath( request.key, szVfsPath ) ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	SIRVFSNativeFile *pExistingNative = new SIRVFSNativeFile();
	SIRVFSFile *pExisting = pExistingNative;
	const SIRFileResult eOpen = SIRVirtualFileSystem::getSingleton()->open( szVfsPath, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ), &pExisting );
	if ( eOpen == SIRFileResult::FileOk ) {
		uint8_t szOld[HEADER_BYTES];
		memset( szOld, 0, sizeof( szOld ) );
		uint64_t nTransferred = 0;
		const bool bOldHeader = pExisting->read( szOld, HEADER_BYTES, &nTransferred ) == SIRFileResult::FileOk && nTransferred == HEADER_BYTES;
		bool bEqual = bOldHeader && memcmp( szOld, szHeader, HEADER_BYTES ) == 0;
		uint8_t szScratch[4096];
		memset( szScratch, 0, sizeof( szScratch ) );
		const uint8_t *pRecipeBytes = static_cast<const uint8_t *>( pRecipe );
		const uint8_t *pInputBytes = static_cast<const uint8_t *>( pInput );
		for ( uint64_t nOffset = 0; bEqual && nOffset < nRecipeBytes; ) {
			const size_t nCount = static_cast<size_t>( nRecipeBytes - nOffset < sizeof( szScratch ) ? nRecipeBytes - nOffset : sizeof( szScratch ) );
			uint64_t nRead = 0;
			bEqual = pExisting->read( szScratch, nCount, &nRead ) == SIRFileResult::FileOk && nRead == static_cast<uint64_t>( nCount ) &&
					 memcmp( szScratch, pRecipeBytes + nOffset, nCount ) == 0;
			nOffset += nCount;
		}
		for ( uint64_t nOffset = 0; bEqual && nOffset < request.nInputBytes; ) {
			const size_t nCount =
				static_cast<size_t>( request.nInputBytes - nOffset < sizeof( szScratch ) ? request.nInputBytes - nOffset : sizeof( szScratch ) );
			uint64_t nRead = 0;
			bEqual = pExisting->read( szScratch, nCount, &nRead ) == SIRFileResult::FileOk && nRead == static_cast<uint64_t>( nCount ) &&
					 memcmp( szScratch, pInputBytes + nOffset, nCount ) == 0;
			nOffset += nCount;
		}
		if ( bEqual ) {
			uint8_t szExtra = 0;
			uint64_t nExtraRead = 0;
			const SIRFileResult eExtra = pExisting->read( &szExtra, 1, &nExtraRead );
			bEqual = ( eExtra != SIRFileResult::FileOk || nExtraRead == 0 );
		}
		if ( bEqual ) {
			SIRVirtualFileSystem::getSingleton()->close( &pExisting );
			return SIRScriptResult::ScriptDuplicate;
		}
		if ( bOldHeader && memcmp( szOld, szHeader, HEADER_BYTES ) == 0 ) {
			// A well-formed descriptor with damaged contents is recoverable.
		} else if ( bOldHeader ) {
			uint64_t nRecipeOld = 0;
			if ( validHeader( request, szOld, m_nMaximumRecipeBytes, &nRecipeOld ) ) {
				SIRVirtualFileSystem::getSingleton()->close( &pExisting );
				return SIRScriptResult::ScriptTypeMismatch;
			}
			// Different artifact identity under the same canonical recipe key is a conflict.
			if ( memcmp( szOld, s_szInputMagic, 8 ) == 0 && memcmp( szOld + 72, request.key.szDigest, 32 ) == 0 ) {
				SIRVirtualFileSystem::getSingleton()->close( &pExisting );
				return SIRScriptResult::ScriptTypeMismatch;
			}
		}
		SIRVirtualFileSystem::getSingleton()->close( &pExisting );
		// An incomplete or malformed prior write can be replaced atomically.
	} else {
		delete pExistingNative;
	}

	// Build header + recipe + input in memory for atomic commit.
	std::vector<uint8_t> szPayload;
	szPayload.resize( HEADER_BYTES + static_cast<size_t>( nRecipeBytes ) + static_cast<size_t>( request.nInputBytes ) );
	memcpy( szPayload.data(), szHeader, HEADER_BYTES );
	memcpy( szPayload.data() + HEADER_BYTES, pRecipe, static_cast<size_t>( nRecipeBytes ) );
	memcpy( szPayload.data() + HEADER_BYTES + static_cast<size_t>( nRecipeBytes ), pInput, static_cast<size_t>( request.nInputBytes ) );

	char szTemporary[MAX_PATH_BYTES];
	memset( szTemporary, 0, sizeof( szTemporary ) );
#if defined( _WIN32 )
	const uint64_t nPID = static_cast<uint64_t>( _getpid() );
#else
	const uint64_t nPID = static_cast<uint64_t>( getpid() );
#endif
	const uint64_t nSerial = s_nInputSerial.fetch_add( 1, std::memory_order_relaxed );
	if ( snprintf( szTemporary, sizeof( szTemporary ), "%s.tmp.%llu.%llu", szFinal, ( unsigned long long )nPID, ( unsigned long long )nSerial ) >=
		 static_cast<int>( sizeof( szTemporary ) ) ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}

	SIRVFSAtomicWriteRequest request{};
	request.pszDestination = szFinal;
	request.pszTemporary = szTemporary;
	request.pBytes = szPayload.data();
	request.nBytes = static_cast<uint64_t>( szPayload.size() );
	request.pExpectedBytes = nullptr;
	request.nExpectedBytes = 0;

	const SIRVFSResult eVfsResult = SIRVirtualFileSystem::getSingleton()->writeAtomically( request );
	if ( eVfsResult != SIRVFSResult::VfsOk ) {
		return SIRScriptResult::ScriptBackendFailure;
	}
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptOptimizerInputStore::erase( SIRScriptCacheKey key ) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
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
