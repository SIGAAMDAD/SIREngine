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
#include <Core/Platform/Shared/File/SIRPlatformFile.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

#define SIR_REQUIRE( condition )                                                                                                           \
	do {                                                                                                                                   \
		if ( !( condition ) ) {                                                                                                            \
			fprintf( stderr, "%s:%d %s\n", __FILE__, __LINE__, #condition );                                                               \
			abort();                                                                                                                       \
		}                                                                                                                                  \
	} while ( 0 )

static void sirTestPlatformFile( void )
{
	const char *pszPath = "SIRPlatformFileTests.bin";
	const char *pszRenamed = "SIRPlatformFileTests-renamed.bin";
	const char *pszUtf8 = "SIRPlatformFileTests-\xE9\x9B\xAA.bin";
	SIRPlatformFileSystem::removeFile( pszPath );
	SIRPlatformFileSystem::removeFile( pszRenamed );
	SIRPlatformFileSystem::removeFile( pszUtf8 );

	uint8_t szWritten[4096];
	for ( uint32_t i = 0; i < sizeof( szWritten ); ++i ) {
		szWritten[i] = ( uint8_t )( i ^ ( i >> 5 ) );
	}

	SIRPlatformFile file;
	uint64_t nTransferred = 0;
	SIR_REQUIRE( !file.isOpen() );
	SIR_REQUIRE( file.read( szWritten, 1, &nTransferred ) == SIRFileResult::FileClosed );
	SIR_REQUIRE( file.open( nullptr, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.open( pszPath, 0 ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.open( pszPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.open( pszPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) ) == SIRFileResult::FileNotFound );

	const uint32_t nCreate = static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenExclusive );
	SIR_REQUIRE( file.open( pszPath, nCreate ) == SIRFileResult::FileOk );
	SIR_REQUIRE( file.open( pszPath, nCreate ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.write( szWritten, sizeof( szWritten ), &nTransferred ) == SIRFileResult::FileOk );
	SIR_REQUIRE( nTransferred == sizeof( szWritten ) );
	uint64_t nSize = 0;
	SIR_REQUIRE( file.getSize( &nSize ) == SIRFileResult::FileOk && nSize == sizeof( szWritten ) );
	uint64_t nPosition = 0;
	SIR_REQUIRE( file.tell( &nPosition ) == SIRFileResult::FileOk && nPosition == sizeof( szWritten ) );
	SIR_REQUIRE( file.seek( 0, SIRFileSeekOrigin::FileSeekBegin, &nPosition ) == SIRFileResult::FileOk && nPosition == 0 );

	uint8_t szRead[4096] = {};
	SIR_REQUIRE( file.read( szRead, sizeof( szRead ), &nTransferred ) == SIRFileResult::FileOk );
	SIR_REQUIRE( nTransferred == sizeof( szRead ) && memcmp( szWritten, szRead, sizeof( szRead ) ) == 0 );
	SIR_REQUIRE( file.read( szRead, 1, &nTransferred ) == SIRFileResult::FileEndOfFile && nTransferred == 0 );
	SIR_REQUIRE( file.seek( -5, SIRFileSeekOrigin::FileSeekEnd, &nPosition ) == SIRFileResult::FileOk && nPosition == 4091 );
	SIR_REQUIRE( file.read( szRead, 8, &nTransferred ) == SIRFileResult::FileEndOfFile && nTransferred == 5 );
	SIR_REQUIRE( memcmp( szRead, szWritten + 4091, 5 ) == 0 );
	SIR_REQUIRE( file.seek( INT64_MIN, SIRFileSeekOrigin::FileSeekCurrent, nullptr ) == SIRFileResult::FileOutOfRange );
	SIR_REQUIRE( file.readAt( UINT64_MAX, szRead, 1, &nTransferred ) == SIRFileResult::FileOutOfRange );
	SIR_REQUIRE( file.writeAt( 0, nullptr, 1, &nTransferred ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.readAt( 0, nullptr, 1, &nTransferred ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.readAt( 4096, nullptr, 0, &nTransferred ) == SIRFileResult::FileOk );
	SIR_REQUIRE( file.readAt( 4096, szRead, 1, &nTransferred ) == SIRFileResult::FileEndOfFile && nTransferred == 0 );

	const uint8_t nReplacement = 0xA5;
	SIR_REQUIRE( file.writeAt( 12, &nReplacement, 1, &nTransferred ) == SIRFileResult::FileOk && nTransferred == 1 );
	szWritten[12] = nReplacement;
	SIR_REQUIRE( file.flush() == SIRFileResult::FileOk );
	// Exercise 64-bit positional I/O without allocating a multi-gigabyte buffer.
	const uint64_t nSparseOffset = ( UINT64_C( 1 ) << 32 ) + 123;
	SIR_REQUIRE( file.writeAt( nSparseOffset, &nReplacement, 1, &nTransferred ) == SIRFileResult::FileOk );
	SIR_REQUIRE( file.getSize( &nSize ) == SIRFileResult::FileOk && nSize == nSparseOffset + 1 );
	uint8_t nSparseByte = 0;
	SIR_REQUIRE( file.readAt( nSparseOffset, &nSparseByte, 1, &nTransferred ) == SIRFileResult::FileOk );
	SIR_REQUIRE( nSparseByte == nReplacement && nTransferred == 1 );
	SIR_REQUIRE( file.truncate( 4000 ) == SIRFileResult::FileOk );
	SIR_REQUIRE( file.getSize( &nSize ) == SIRFileResult::FileOk && nSize == 4000 );
	SIR_REQUIRE( file.close() == SIRFileResult::FileOk );
	SIR_REQUIRE( file.close() == SIRFileResult::FileOk );

	SIR_REQUIRE( file.open( pszPath, nCreate ) == SIRFileResult::FileAlreadyExists );
	SIR_REQUIRE( file.open( pszPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) ) == SIRFileResult::FileOk );
	SIR_REQUIRE( file.write( &nReplacement, 1, &nTransferred ) == SIRFileResult::FileAccessDenied );
	SIR_REQUIRE( file.truncate( 2 ) == SIRFileResult::FileAccessDenied );
	SIR_REQUIRE( file.readAt( 0, szRead, 16, &nTransferred ) == SIRFileResult::FileOk && nTransferred == 16 );
	SIR_REQUIRE( memcmp( szRead, szWritten, 16 ) == 0 );
	SIR_REQUIRE( file.close() == SIRFileResult::FileOk );

	SIR_REQUIRE( file.open( pszPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenAppend ) ) == SIRFileResult::FileOk );
	SIR_REQUIRE( file.writeAt( 0, &nReplacement, 1, &nTransferred ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.write( &nReplacement, 1, &nTransferred ) == SIRFileResult::FileOk && nTransferred == 1 );
	SIR_REQUIRE( file.close() == SIRFileResult::FileOk );

	SIRFileInfo info = {};
	SIR_REQUIRE( SIRPlatformFileSystem::getFileInfo( pszPath, &info ) == SIRFileResult::FileOk );
	SIR_REQUIRE( info.bRegularFile && !info.bDirectory && info.nSizeBytes == 4001 );
	// renameReplace must atomically overwrite a pre-existing destination.
	SIRPlatformFile destination;
	SIR_REQUIRE( destination.open( pszRenamed, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate ) ) == SIRFileResult::FileOk );
	SIR_REQUIRE( destination.write( &nReplacement, 1, &nTransferred ) == SIRFileResult::FileOk );
	SIR_REQUIRE( destination.close() == SIRFileResult::FileOk );
	SIR_REQUIRE( SIRPlatformFileSystem::renameFileReplace( pszPath, pszRenamed ) == SIRFileResult::FileOk );
	SIR_REQUIRE( SIRPlatformFileSystem::getFileInfo( pszPath, &info ) == SIRFileResult::FileNotFound );
	SIR_REQUIRE( SIRPlatformFileSystem::getFileInfo( pszRenamed, &info ) == SIRFileResult::FileOk && info.nSizeBytes == 4001 );

	SIR_REQUIRE( file.open( pszRenamed, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) ) == SIRFileResult::FileOk );
	std::atomic<uint32_t> nValid{ 0 };
	std::thread workers[4];
	for ( uint32_t iWorker = 0; iWorker < 4; ++iWorker ) {
		workers[iWorker] = std::thread( [&file, &nValid, &szWritten, iWorker]() {
			uint8_t szLocal[32] = {};
			for ( uint32_t iRead = 0; iRead < 256; ++iRead ) {
				const uint64_t nOffset = ( iRead * 37u + iWorker * 53u ) % 3969u;
				uint64_t nBytes = 0;
				if ( file.readAt( nOffset, szLocal, sizeof( szLocal ), &nBytes ) == SIRFileResult::FileOk && nBytes == sizeof( szLocal ) &&
				     memcmp( szLocal, szWritten + nOffset, sizeof( szLocal ) ) == 0 ) {
					nValid.fetch_add( 1, std::memory_order_relaxed );
				}
			}
		} );
	}
	for ( std::thread& rWorker : workers ) {
		rWorker.join();
	}
	SIR_REQUIRE( nValid.load( std::memory_order_relaxed ) == 1024 );
	SIR_REQUIRE( file.close() == SIRFileResult::FileOk );

	SIR_REQUIRE( file.open( pszUtf8, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate ) ) == SIRFileResult::FileOk );
	SIR_REQUIRE( file.write( &nReplacement, 1, &nTransferred ) == SIRFileResult::FileOk );
	SIR_REQUIRE( file.close() == SIRFileResult::FileOk );
	SIR_REQUIRE( SIRPlatformFileSystem::getFileInfo( pszUtf8, &info ) == SIRFileResult::FileOk && info.nSizeBytes == 1 );
	SIR_REQUIRE( SIRPlatformFileSystem::removeFile( pszUtf8 ) == SIRFileResult::FileOk );
	SIR_REQUIRE( SIRPlatformFileSystem::removeFile( pszRenamed ) == SIRFileResult::FileOk );
	SIR_REQUIRE( SIRPlatformFileSystem::removeFile( pszRenamed ) == SIRFileResult::FileNotFound );
}

static void testPlatformFileInputBoundaries( void )
{
	const char *pszPath = "SIRPlatformFileValidationTests.bin";
	( void )SIRPlatformFileSystem::removeFile( pszPath );
	SIRPlatformFile file;
	uint8_t value = 0x42;
	uint64_t nDone = 0;
	uint64_t nPosition = 0;
	SIRFileInfo info = {};
	SIR_REQUIRE( file.readAt( 0, &value, 1, &nDone ) == SIRFileResult::FileClosed );
	SIR_REQUIRE( file.writeAt( 0, &value, 1, &nDone ) == SIRFileResult::FileClosed );
	SIR_REQUIRE( file.write( &value, 1, &nDone ) == SIRFileResult::FileClosed && nDone == 0 );
	SIR_REQUIRE( file.readAt( 0, &value, 1, nullptr ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.writeAt( 0, &value, 1, nullptr ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.seek( 0, SIRFileSeekOrigin::FileSeekBegin, &nPosition ) == SIRFileResult::FileClosed );
	SIR_REQUIRE( file.tell( &nPosition ) == SIRFileResult::FileClosed );
	SIR_REQUIRE( file.getSize( &nPosition ) == SIRFileResult::FileClosed );
	SIR_REQUIRE( file.flush() == SIRFileResult::FileClosed );
	SIR_REQUIRE( file.truncate( 1 ) == SIRFileResult::FileClosed );
	SIR_REQUIRE( file.tell( nullptr ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.getSize( nullptr ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.open( "", static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.open( pszPath, UINT32_MAX ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.open( pszPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenAppend ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate ) ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.open( pszPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenExclusive ) ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.open( pszPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenAppend ) ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( SIRPlatformFileSystem::getFileInfo( nullptr, &info ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( SIRPlatformFileSystem::getFileInfo( "", &info ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( SIRPlatformFileSystem::getFileInfo( pszPath, nullptr ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( SIRPlatformFileSystem::removeFile( nullptr ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( SIRPlatformFileSystem::removeFile( "" ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( SIRPlatformFileSystem::renameFileReplace( nullptr, pszPath ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( SIRPlatformFileSystem::renameFileReplace( pszPath, nullptr ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( SIRPlatformFileSystem::renameFileReplace( "", pszPath ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( SIRPlatformFileSystem::renameFileReplace( pszPath, "" ) == SIRFileResult::FileInvalidArgument );
#ifndef _WIN32
	SIR_REQUIRE( file.open( ".", static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) ) == SIRFileResult::FileIoError );
	SIR_REQUIRE( SIRPlatformFileSystem::getFileInfo( ".", &info ) == SIRFileResult::FileOk && info.bDirectory );
#endif
	SIR_REQUIRE( file.open( pszPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate ) ) == SIRFileResult::FileOk );
	SIR_REQUIRE( file.readAt( 0, &value, 1, &nDone ) == SIRFileResult::FileAccessDenied );
	SIR_REQUIRE( file.writeAt( 0, &value, 1, &nDone ) == SIRFileResult::FileOk && nDone == 1 );
	SIR_REQUIRE( file.seek( 0, SIRFileSeekOrigin::FileSeekEnd, &nPosition ) == SIRFileResult::FileOk && nPosition == 1 );
	SIR_REQUIRE( file.seek( -1, SIRFileSeekOrigin::FileSeekBegin, nullptr ) == SIRFileResult::FileOutOfRange );
	SIR_REQUIRE( file.seek( 0, ( SIRFileSeekOrigin )255, nullptr ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.seek( INT64_MAX, SIRFileSeekOrigin::FileSeekBegin, nullptr ) == SIRFileResult::FileOk );
	SIR_REQUIRE( file.seek( 1, SIRFileSeekOrigin::FileSeekCurrent, nullptr ) == SIRFileResult::FileOutOfRange );
	SIR_REQUIRE( file.writeAt( 0, &value, 1, nullptr ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.writeAt( INT64_MAX, &value, 1, &nDone ) == SIRFileResult::FileOutOfRange );
	SIR_REQUIRE( file.writeAt( UINT64_MAX, &value, 1, &nDone ) == SIRFileResult::FileOutOfRange );
	SIR_REQUIRE( file.writeAt( 0, nullptr, 1, &nDone ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.write( &value, 0, nullptr ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.close() == SIRFileResult::FileOk );
	SIR_REQUIRE( file.open( pszPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) ) == SIRFileResult::FileOk );
	SIR_REQUIRE( file.writeAt( 0, &value, 1, &nDone ) == SIRFileResult::FileAccessDenied );
	SIR_REQUIRE( file.readAt( INT64_MAX, &value, 1, &nDone ) == SIRFileResult::FileOutOfRange );
	SIR_REQUIRE( file.readAt( 0, nullptr, 1, &nDone ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.read( &value, 0, nullptr ) == SIRFileResult::FileInvalidArgument );
	SIR_REQUIRE( file.close() == SIRFileResult::FileOk );
	SIR_REQUIRE( SIRPlatformFileSystem::removeFile( pszPath ) == SIRFileResult::FileOk );
}

int main( void )
{
	sirTestPlatformFile();
	testPlatformFileInputBoundaries();
	return 0;
}
