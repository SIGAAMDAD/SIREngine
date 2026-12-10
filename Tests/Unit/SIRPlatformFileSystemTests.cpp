/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include <Core/Platform/Shared/File/SIRPlatformFileSystem.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

static void sirCheckFileSystem( bool bCondition, const char *pszMessage )
{
	if ( !bCondition ) {
		std::fprintf( stderr, "Filesystem test failed: %s\n", pszMessage );
		std::abort();
	}
}

struct SIRFileTestVisitor
{
	uint32_t nFound;
	bool bStop;
};
static void sirExpectFileBytes( const std::string& path, const char *pExpected, size_t nExpected )
{
	FILE *pFile = std::fopen( path.c_str(), "rb" );
	sirCheckFileSystem( pFile != nullptr, "read preserved file" );
	char szBytes[16] = {};
	sirCheckFileSystem( nExpected <= sizeof( szBytes ) && std::fread( szBytes, 1, nExpected, pFile ) == nExpected,
	                    "read exact preserved bytes" );
	sirCheckFileSystem( std::fgetc( pFile ) == EOF && std::memcmp( szBytes, pExpected, nExpected ) == 0, "preserved content matches" );
	sirCheckFileSystem( std::fclose( pFile ) == 0, "close preserved file" );
}

static bool sirVisitFile( const char *pszName, const SIRFileSystemInfo *pInfo, void *pContext ) noexcept
{
	SIRFileTestVisitor *pVisitor = ( SIRFileTestVisitor * )pContext;
	if ( std::strcmp( pszName, "dest.bin" ) == 0 && pInfo->eType == SIRFileSystemEntryType::FilesystemRegularFile ) {
		++pVisitor->nFound;
	}
	return !pVisitor->bStop;
}

int main( void )
{
	const std::filesystem::path pathRoot = std::filesystem::current_path() / "sir-filesystem-test";
	std::filesystem::remove_all( pathRoot );
	std::filesystem::path pathChild = pathRoot / "one" / "two";
	const std::string szRoot = pathRoot.string();
	const std::string szChild = pathChild.string();
	const char szAtomicBytes[] = { 'X' };
	const SIRFileSystemAtomicWriteRequest badSibling = { "dest.bin", "folder/stage.bin", szAtomicBytes, sizeof( szAtomicBytes ) };
	sirCheckFileSystem( SIRPlatformFileSystem::writeAtomically( badSibling ) == SIRPlatformAtomicResult::AtomicSaveInvalidPath,
	                    "reject incompatible staging parent paths" );
	sirCheckFileSystem( SIRPlatformFileSystem::createDirectory( nullptr, false ) == SIRFileSystemResult::FilesystemInvalidArgument, "null path" );
	sirCheckFileSystem( SIRPlatformFileSystem::createDirectory( szChild.c_str(), true ) == SIRFileSystemResult::FilesystemOk, "recursive mkdir" );
	SIRFileSystemInfo info{};
	sirCheckFileSystem( SIRPlatformFileSystem::query( szChild.c_str(), &info ) == SIRFileSystemResult::FilesystemOk &&
	                        info.eType == SIRFileSystemEntryType::FilesystemDirectory,
	                    "directory stat" );
	sirCheckFileSystem( SIRPlatformFileSystem::createDirectory( szChild.c_str(), false ) == SIRFileSystemResult::FilesystemAlreadyExists,
	                    "existing directory" );
	std::filesystem::path pathSource = pathChild / "source.bin";
	std::filesystem::path pathDestination = pathChild / "dest.bin";
	const std::string szSource = pathSource.string();
	const std::string szDestination = pathDestination.string();
	{
		FILE *pFile = std::fopen( szSource.c_str(), "wb" );
		sirCheckFileSystem( pFile != nullptr, "create test file" );
		sirCheckFileSystem( std::fwrite( "TEST", 1, 4, pFile ) == 4, "write test file" );
		std::fclose( pFile );
	}
	sirCheckFileSystem( SIRPlatformFileSystem::query( szSource.c_str(), &info ) == SIRFileSystemResult::FilesystemOk &&
	                        info.eType == SIRFileSystemEntryType::FilesystemRegularFile && info.nSizeBytes == 4,
	                    "file stat" );
	{
		FILE *pFile = std::fopen( szDestination.c_str(), "wb" );
		sirCheckFileSystem( pFile != nullptr, "create replacement target" );
		std::fclose( pFile );
	}
	sirCheckFileSystem( SIRPlatformFileSystem::renameReplace( szSource.c_str(), szDestination.c_str() ) == SIRFileSystemResult::FilesystemOk,
	                    "replace destination" );
	sirCheckFileSystem( SIRPlatformFileSystem::query( szDestination.c_str(), &info ) == SIRFileSystemResult::FilesystemOk && info.nSizeBytes == 4,
	                    "replacement contents" );
	sirCheckFileSystem( SIRPlatformFileSystem::query( szSource.c_str(), &info ) == SIRFileSystemResult::FilesystemNotFound, "source renamed" );
	// A failed replace must leave a previously committed destination byte-exact.
	const std::string szMissing = ( pathChild / "missing-stage.bin" ).string();
	sirCheckFileSystem( SIRPlatformFileSystem::renameReplace( szMissing.c_str(), szDestination.c_str() ) == SIRFileSystemResult::FilesystemNotFound,
	                    "reject absent staging file" );
	sirExpectFileBytes( szDestination, "TEST", 4 );
	sirCheckFileSystem( SIRPlatformFileSystem::renameReplace( nullptr, szDestination.c_str() ) == SIRFileSystemResult::FilesystemInvalidArgument,
	                    "reject null staging path" );
	sirCheckFileSystem( SIRPlatformFileSystem::renameReplace( szDestination.c_str(), nullptr ) == SIRFileSystemResult::FilesystemInvalidArgument,
	                    "reject null destination path" );
	sirExpectFileBytes( szDestination, "TEST", 4 );

	// The platform must reject replacing a directory with a regular file,
	// keeping both the staged bytes and existing destination unchanged.
	const std::string szStage = ( pathChild / "incomplete-stage.bin" ).string();
	{
		FILE *pFile = std::fopen( szStage.c_str(), "wb" );
		sirCheckFileSystem( pFile != nullptr, "create interrupted staging file" );
		sirCheckFileSystem( std::fwrite( "PART", 1, 4, pFile ) == 4, "write interrupted staging bytes" );
		sirCheckFileSystem( std::fclose( pFile ) == 0, "close interrupted staging file" );
	}
	sirCheckFileSystem( SIRPlatformFileSystem::renameReplace( szStage.c_str(), szChild.c_str() ) != SIRFileSystemResult::FilesystemOk,
	                    "reject replacing directory with file" );
	sirExpectFileBytes( szStage, "PART", 4 );
	sirExpectFileBytes( szDestination, "TEST", 4 );
	std::filesystem::remove( szStage );
	SIRFileTestVisitor visitor{};
	sirCheckFileSystem( SIRPlatformFileSystem::enumerate( szChild.c_str(), &sirVisitFile, &visitor ) == SIRFileSystemResult::FilesystemOk &&
	                        visitor.nFound == 1,
	                    "enumeration" );
	visitor.bStop = true;
	sirCheckFileSystem( SIRPlatformFileSystem::enumerate( szChild.c_str(), &sirVisitFile, &visitor ) == SIRFileSystemResult::FilesystemStopped,
	                    "early visitor stop" );
	sirCheckFileSystem( SIRPlatformFileSystem::removeDirectory( szChild.c_str() ) != SIRFileSystemResult::FilesystemOk, "reject nonempty directory" );
	std::filesystem::remove( pathDestination );
	sirCheckFileSystem( SIRPlatformFileSystem::removeDirectory( szChild.c_str() ) == SIRFileSystemResult::FilesystemOk, "remove empty child" );
	std::filesystem::remove_all( pathRoot );
	return 0;
}
