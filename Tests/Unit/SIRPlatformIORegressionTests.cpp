/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#include <Core/Platform/Shared/Process/SIRChildProcess.h>
#include <Core/Platform/Shared/File/SIRPlatformFile.h>
#include <Core/Platform/Shared/File/SIRPlatformFileMapping.h>
#include <Core/Platform/Shared/File/SIRPlatformFileSystem.h>
#include <Core/Platform/Shared/Process/SIRPlatformPipe.h>
#include <Core/Platform/Shared/Threading/SIRPlatformThreadControl.h>
#include <Core/Platform/Shared/Threading/SIRSemaphore.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#if defined( __linux__ )
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <time.h>
#endif

#define SIR_CHECK( condition )                                                                                                             \
	do {                                                                                                                                   \
		if ( !( condition ) ) {                                                                                                            \
			fprintf( stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition );                                                              \
			abort();                                                                                                                       \
		}                                                                                                                                  \
	} while ( 0 )

static constexpr const char *SIR_IO_FILE_PATH = "SIRPlatformIORegression.bin";
static constexpr const char *SIR_IO_DIRECTORY = "SIRPlatformIORegressionDirectory";
static constexpr uint32_t SIR_IO_WORKERS = 4;
static constexpr uint32_t SIR_IO_BLOCKS = 512;
static constexpr uint32_t SIR_IO_BLOCK_BYTES = 64;

static uint8_t sirIOExpectedByte( uint32_t iWorker, uint32_t iByte ) noexcept
{
	return ( uint8_t )( ( iWorker * 67 + iByte * 13 + ( iByte >> 3 ) ) & 255 );
}

static void sirTestPositionalIOAndMapping( void )
{
	( void )SIRPlatformFileSystem::removeFile( SIR_IO_FILE_PATH );

	SIRPlatformFile file;
	uint64_t nTransferred = UINT64_MAX;
	SIR_CHECK( file.readAt( 0, nullptr, 0, &nTransferred ) == SIRFileResult::FileClosed && nTransferred == 0 );
	SIR_CHECK( file.open( SIR_IO_FILE_PATH, 1u << 23 ) == SIRFileResult::FileInvalidArgument );
	SIR_CHECK( file.open( SIR_IO_FILE_PATH, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenAppend ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate ) ) ==
	           SIRFileResult::FileInvalidArgument );
	SIR_CHECK( file.open( SIR_IO_FILE_PATH, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate ) ) ==
	           SIRFileResult::FileOk );
	SIR_CHECK( file.readAt( 0, nullptr, 0, &nTransferred ) == SIRFileResult::FileOk && nTransferred == 0 );
	SIR_CHECK( file.writeAt( 0, nullptr, 0, &nTransferred ) == SIRFileResult::FileOk && nTransferred == 0 );

	std::atomic<uint32_t> nFinished{ 0 };
	std::thread szWriters[SIR_IO_WORKERS];
	for ( uint32_t iWorker = 0; iWorker < SIR_IO_WORKERS; ++iWorker ) {
		szWriters[iWorker] = std::thread( [&file, &nFinished, iWorker]() {
			uint8_t szBlock[SIR_IO_BLOCK_BYTES];
			for ( uint32_t iBlock = 0; iBlock < SIR_IO_BLOCKS; ++iBlock ) {
				const uint32_t iBase = iBlock * SIR_IO_BLOCK_BYTES;
				for ( uint32_t iByte = 0; iByte < SIR_IO_BLOCK_BYTES; ++iByte ) {
					szBlock[iByte] = sirIOExpectedByte( iWorker, iBase + iByte );
				}
				const uint64_t nOffset = ( ( uint64_t )iWorker * SIR_IO_BLOCKS + iBlock ) * SIR_IO_BLOCK_BYTES;
				uint64_t nWritten = 0;
				SIR_CHECK( file.writeAt( nOffset, szBlock, sizeof( szBlock ), &nWritten ) == SIRFileResult::FileOk );
				SIR_CHECK( nWritten == sizeof( szBlock ) );
			}
			nFinished.fetch_add( 1, std::memory_order_relaxed );
		} );
	}
	for ( uint32_t iWorker = 0; iWorker < SIR_IO_WORKERS; ++iWorker ) {
		szWriters[iWorker].join();
	}
	SIR_CHECK( nFinished.load( std::memory_order_relaxed ) == SIR_IO_WORKERS );

	constexpr uint32_t N_TOTAL_BYTES = SIR_IO_WORKERS * SIR_IO_BLOCKS * SIR_IO_BLOCK_BYTES;
	std::vector<uint8_t> szContents( N_TOTAL_BYTES );
	SIR_CHECK( file.readAt( 0, szContents.data(), szContents.size(), &nTransferred ) == SIRFileResult::FileOk );
	SIR_CHECK( nTransferred == N_TOTAL_BYTES );
	for ( uint32_t iWorker = 0; iWorker < SIR_IO_WORKERS; ++iWorker ) {
		for ( uint32_t iByte = 0; iByte < SIR_IO_BLOCKS * SIR_IO_BLOCK_BYTES; ++iByte ) {
			const uint32_t iIndex = iWorker * SIR_IO_BLOCKS * SIR_IO_BLOCK_BYTES + iByte;
			SIR_CHECK( szContents[iIndex] == sirIOExpectedByte( iWorker, iByte ) );
		}
	}
	uint8_t szTail[128] = {};
	SIR_CHECK( file.readAt( N_TOTAL_BYTES - 17, szTail, sizeof( szTail ), &nTransferred ) == SIRFileResult::FileEndOfFile );
	SIR_CHECK( nTransferred == 17 && memcmp( szTail, szContents.data() + N_TOTAL_BYTES - 17, 17 ) == 0 );
	SIR_CHECK( file.readAt( N_TOTAL_BYTES, szTail, 1, &nTransferred ) == SIRFileResult::FileEndOfFile && nTransferred == 0 );
	SIR_CHECK( file.seek( INT64_MAX, SIRFileSeekOrigin::FileSeekBegin, nullptr ) == SIRFileResult::FileOk );
	SIR_CHECK( file.seek( 1, SIRFileSeekOrigin::FileSeekCurrent, nullptr ) == SIRFileResult::FileOutOfRange );
	uint64_t nPosition = 0;
	SIR_CHECK( file.tell( &nPosition ) == SIRFileResult::FileOk && nPosition == ( uint64_t )INT64_MAX );
	SIR_CHECK( file.seek( 0, SIRFileSeekOrigin::FileSeekBegin, nullptr ) == SIRFileResult::FileOk );

	SIRPlatformFileMapping mapping;
	SIR_CHECK( mapping.map( file, 4095, 97, SIRFileMapMode::FileMapCopyOnWrite ) == SIRFileResult::FileOk );
	SIR_CHECK( mapping.getSize() == 97 && mapping.getOffset() == 4095 );
	SIR_CHECK( memcmp( mapping.getData(), szContents.data() + 4095, 97 ) == 0 );
	SIR_CHECK( mapping.getWritableData() != nullptr );
	mapping.getWritableData()[0] ^= 0xFF;
	SIR_CHECK( mapping.flush() == SIRFileResult::FileInvalidArgument );
	SIR_CHECK( mapping.unmap() == SIRFileResult::FileOk );
	uint8_t nOriginal = 0;
	SIR_CHECK( file.readAt( 4095, &nOriginal, 1, &nTransferred ) == SIRFileResult::FileOk );
	SIR_CHECK( nOriginal == szContents[4095] );

	SIR_CHECK( mapping.map( file, 4097, 123, SIRFileMapMode::FileMapReadWrite ) == SIRFileResult::FileOk );
	mapping.getWritableData()[7] = 0xB9;
	SIR_CHECK( mapping.flush() == SIRFileResult::FileOk );
	SIR_CHECK( mapping.unmap() == SIRFileResult::FileOk );
	SIR_CHECK( file.readAt( 4104, &nOriginal, 1, &nTransferred ) == SIRFileResult::FileOk && nOriginal == 0xB9 );
	for ( uint32_t iIteration = 0; iIteration < 128; ++iIteration ) {
		const uint64_t nOffset = iIteration * 101;
		SIR_CHECK( mapping.map( file, nOffset, 37, SIRFileMapMode::FileMapReadOnly ) == SIRFileResult::FileOk );
		SIR_CHECK( mapping.getData()[0] == szContents[( size_t )nOffset] || nOffset == 4104 );
		SIR_CHECK( mapping.getWritableData() == nullptr );
		SIR_CHECK( mapping.unmap() == SIRFileResult::FileOk );
	}
	SIR_CHECK( file.truncate( 31 ) == SIRFileResult::FileOk );
	SIR_CHECK( mapping.map( file, 31, 0, SIRFileMapMode::FileMapReadOnly ) == SIRFileResult::FileOutOfRange );
	SIR_CHECK( file.flush() == SIRFileResult::FileOk );
	SIR_CHECK( file.close() == SIRFileResult::FileOk );

	SIR_CHECK( file.open( SIR_IO_FILE_PATH, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) ) == SIRFileResult::FileOk );
	SIR_CHECK( file.writeAt( 0, szTail, 1, &nTransferred ) == SIRFileResult::FileAccessDenied && nTransferred == 0 );
	SIR_CHECK( file.truncate( 0 ) == SIRFileResult::FileAccessDenied );
	SIR_CHECK( file.close() == SIRFileResult::FileOk );
	SIR_CHECK( SIRPlatformFileSystem::removeFile( SIR_IO_FILE_PATH ) == SIRFileResult::FileOk );
}

static void sirTestPipeStream( void )
{
	SIRPlatformPipe pipe;
	SIR_CHECK( pipe.create() == SIRPipeResult::PipeOk );
	SIR_CHECK( pipe.create() == SIRPipeResult::PipeInvalidArgument );

	constexpr uint32_t N_BYTES = 2 * 1024 * 1024 + 59;
	std::vector<uint8_t> szInput( N_BYTES );
	std::vector<uint8_t> szOutput( N_BYTES );
	for ( uint32_t iByte = 0; iByte < N_BYTES; ++iByte ) {
		szInput[iByte] = ( uint8_t )( ( iByte * 37 + ( iByte >> 5 ) ) & 255 );
	}
	std::atomic<bool> bProducerOK{ false };
	std::thread producer( [&]() {
		uint64_t nTransferred = 0;
		const SIRPipeResult eResult = pipe.write( szInput.data(), N_BYTES, &nTransferred );
		bProducerOK.store( eResult == SIRPipeResult::PipeOk && nTransferred == N_BYTES, std::memory_order_relaxed );
		SIR_CHECK( pipe.closeWrite() == SIRPipeResult::PipeOk );
	} );
	uint64_t nConsumed = 0;
	while ( nConsumed < N_BYTES ) {
		uint64_t nTransferred = 0;
		const uint64_t nRequested = ( nConsumed % 12289 ) + 1;
		const uint64_t nRemaining = N_BYTES - nConsumed;
		const uint64_t nChunk = nRequested < nRemaining ? nRequested : nRemaining;
		const SIRPipeResult eResult = pipe.read( szOutput.data() + nConsumed, nChunk, &nTransferred );
		SIR_CHECK( eResult == SIRPipeResult::PipeOk && nTransferred != 0 && nTransferred <= nChunk );
		nConsumed += nTransferred;
	}
	producer.join();
	SIR_CHECK( bProducerOK.load( std::memory_order_relaxed ) );
	SIR_CHECK( memcmp( szInput.data(), szOutput.data(), N_BYTES ) == 0 );
	uint64_t nTransferred = UINT64_MAX;
	SIR_CHECK( pipe.read( szOutput.data(), 1, &nTransferred ) == SIRPipeResult::PipeEndOfStream && nTransferred == 0 );
	SIR_CHECK( pipe.close() == SIRPipeResult::PipeOk );
	SIR_CHECK( pipe.create() == SIRPipeResult::PipeOk );
	SIR_CHECK( pipe.closeRead() == SIRPipeResult::PipeOk );
	SIR_CHECK( pipe.write( szInput.data(), 1, &nTransferred ) == SIRPipeResult::PipeBroken && nTransferred == 0 );
	SIR_CHECK( pipe.close() == SIRPipeResult::PipeOk );
}

static void sirTestSemaphoreContention( void )
{
	SIRSemaphore semaphore;
	SIR_CHECK( semaphore.create( 0 ) == SIRSemaphoreResult::SemaphoreOk );
	SIR_CHECK( semaphore.tryWait() == SIRSemaphoreResult::SemaphoreWouldBlock );
	SIR_CHECK( semaphore.waitFor( 10 ) == SIRSemaphoreResult::SemaphoreTimedOut );

	constexpr uint32_t N_PER_WORKER = 1024;
	std::thread szWorkers[SIR_IO_WORKERS];
	for ( uint32_t iWorker = 0; iWorker < SIR_IO_WORKERS; ++iWorker ) {
		szWorkers[iWorker] = std::thread( [&semaphore, N_PER_WORKER]() {
			for ( uint32_t iPermit = 0; iPermit < N_PER_WORKER; ++iPermit ) {
				SIR_CHECK( semaphore.post() == SIRSemaphoreResult::SemaphoreOk );
			}
		} );
	}
	for ( uint32_t iPermit = 0; iPermit < N_PER_WORKER * SIR_IO_WORKERS; ++iPermit ) {
		SIR_CHECK( semaphore.waitFor( 10000 ) == SIRSemaphoreResult::SemaphoreOk );
	}
	for ( uint32_t iWorker = 0; iWorker < SIR_IO_WORKERS; ++iWorker ) {
		szWorkers[iWorker].join();
	}
	SIR_CHECK( semaphore.tryWait() == SIRSemaphoreResult::SemaphoreWouldBlock );
	SIR_CHECK( semaphore.close() == SIRSemaphoreResult::SemaphoreOk );
	SIR_CHECK( semaphore.wait() == SIRSemaphoreResult::SemaphoreClosed );
	SIR_CHECK( semaphore.create( INT32_MAX ) == SIRSemaphoreResult::SemaphoreOk );
	SIR_CHECK( semaphore.post() == SIRSemaphoreResult::SemaphoreLimitReached );
	SIR_CHECK( semaphore.close() == SIRSemaphoreResult::SemaphoreOk );
}

struct SIRIOEnumeration
{
	uint32_t nEntries;
	bool bStop;
};
static bool sirIOVisitEntry( const char *pszName, const SIRFileSystemInfo *pInfo, void *pContext ) noexcept
{
	SIR_CHECK( pszName != nullptr && pszName[0] != '\0' );
	SIR_CHECK( pInfo != nullptr );
	SIRIOEnumeration *pState = ( SIRIOEnumeration * )pContext;
	++pState->nEntries;
	return !pState->bStop;
}

static void sirTestFileSystem( void )
{
	const std::string szRoot = SIR_IO_DIRECTORY;
	const std::string szMiddle = szRoot + "/middle";
	const std::string szLeaf = szMiddle + "/leaf";
	const std::string szSource = szLeaf + "/source.bin";
	const std::string szDestination = szLeaf + "/destination.bin";
	SIR_CHECK( SIRPlatformFileSystem::createDirectory( szLeaf.c_str(), true ) == SIRFileSystemResult::FilesystemOk );

	SIRPlatformFile file;
	uint8_t nMarker = 0x5C;
	uint64_t nTransferred = 0;
	SIR_CHECK( file.open( szSource.c_str(), static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate ) ) == SIRFileResult::FileOk );
	SIR_CHECK( file.write( &nMarker, 1, &nTransferred ) == SIRFileResult::FileOk && nTransferred == 1 );
	SIR_CHECK( file.close() == SIRFileResult::FileOk );
	SIR_CHECK( SIRPlatformFileSystem::renameReplace( szSource.c_str(), szDestination.c_str() ) == SIRFileSystemResult::FilesystemOk );

	SIRFileSystemInfo info = {};
	SIR_CHECK( SIRPlatformFileSystem::query( szDestination.c_str(), &info ) == SIRFileSystemResult::FilesystemOk );
	SIR_CHECK( info.eType == SIRFileSystemEntryType::FilesystemRegularFile && info.nSizeBytes == 1 );
	SIRIOEnumeration enumeration = {};
	SIR_CHECK( SIRPlatformFileSystem::enumerate( szLeaf.c_str(), sirIOVisitEntry, &enumeration ) == SIRFileSystemResult::FilesystemOk );
	SIR_CHECK( enumeration.nEntries == 1 );
	enumeration = { 0, true };
	SIR_CHECK( SIRPlatformFileSystem::enumerate( szLeaf.c_str(), sirIOVisitEntry, &enumeration ) == SIRFileSystemResult::FilesystemStopped );
	SIR_CHECK( enumeration.nEntries == 1 );
	SIR_CHECK( SIRPlatformFileSystem::query( "", &info ) == SIRFileSystemResult::FilesystemInvalidArgument );

#if defined( __linux__ )
	struct timespec szTimes[2] = {};
	szTimes[0].tv_sec = -1;
	szTimes[0].tv_nsec = 0;
	szTimes[1].tv_sec = -1;
	szTimes[1].tv_nsec = 0;
	if ( utimensat( AT_FDCWD, szDestination.c_str(), szTimes, 0 ) == 0 ) {
		SIR_CHECK( SIRPlatformFileSystem::query( szDestination.c_str(), &info ) == SIRFileSystemResult::FilesystemOk );
		SIR_CHECK( info.nModifiedNanoseconds == 0 );
	}
#endif

	SIR_CHECK( SIRPlatformFileSystem::removeFile( szDestination.c_str() ) == SIRFileResult::FileOk );
	SIR_CHECK( SIRPlatformFileSystem::removeDirectory( szLeaf.c_str() ) == SIRFileSystemResult::FilesystemOk );
	SIR_CHECK( SIRPlatformFileSystem::removeDirectory( szMiddle.c_str() ) == SIRFileSystemResult::FilesystemOk );
	SIR_CHECK( SIRPlatformFileSystem::removeDirectory( szRoot.c_str() ) == SIRFileSystemResult::FilesystemOk );
}

static void sirTestThreadControl( void )
{
	std::thread worker( []() {
		SIR_CHECK( SIRPlatformThreadControl::setCurrentName( "sir-io-regress" ) == SIRThreadControlResult::ThreadControlOk );
		char szName[64] = {};
		SIR_CHECK( SIRPlatformThreadControl::getCurrentName( szName, sizeof( szName ) ) == SIRThreadControlResult::ThreadControlOk );
		SIR_CHECK( strcmp( szName, "sir-io-regress" ) == 0 );
		SIR_CHECK( SIRPlatformThreadControl::setCurrentName( nullptr ) == SIRThreadControlResult::ThreadControlInvalidArgument );
		SIR_CHECK( SIRPlatformThreadControl::getCurrentAffinity( nullptr ) == SIRThreadControlResult::ThreadControlInvalidArgument );
		SIRThreadAffinity affinity = {};
		const SIRThreadControlResult eAffinity = SIRPlatformThreadControl::getCurrentAffinity( &affinity );
		if ( eAffinity == SIRThreadControlResult::ThreadControlOk ) {
			SIR_CHECK( affinity.nMask != 0 );
			SIR_CHECK( SIRPlatformThreadControl::setCurrentAffinity( affinity ) == SIRThreadControlResult::ThreadControlOk );
		} else {
			SIR_CHECK( eAffinity == SIRThreadControlResult::ThreadControlUnsupported );
		}
		SIR_CHECK( SIRPlatformThreadControl::setCurrentPriority( static_cast<SIRThreadPriority>( 255 ) ) == SIRThreadControlResult::ThreadControlInvalidArgument );
	} );
	worker.join();
}

static void sirTestChildProcess( const char *pszExecutable )
{
	SIRChildProcess process;
	SIR_CHECK( process.poll( nullptr, nullptr ) == SIRChildProcessResult::ChildProcessInvalidArgument );
	SIR_CHECK( process.wait( nullptr ) == SIRChildProcessResult::ChildProcessClosed );
	const char *szExit[] = { "--sir-io-exit" };
	const SIRChildProcessLaunch launch = { pszExecutable, szExit, 1, nullptr };
	for ( uint32_t iIteration = 0; iIteration < 12; ++iIteration ) {
		SIR_CHECK( process.start( launch ) == SIRChildProcessResult::ChildProcessOk );
		SIR_CHECK( process.start( launch ) == SIRChildProcessResult::ChildProcessAlreadyOpen );
		uint32_t nExitCode = 0;
		SIR_CHECK( process.waitFor( 10000, &nExitCode ) == SIRChildProcessResult::ChildProcessOk && nExitCode == 23 );
		bool bExited = false;
		SIR_CHECK( process.poll( &bExited, &nExitCode ) == SIRChildProcessResult::ChildProcessOk && bExited && nExitCode == 23 );
		SIR_CHECK( process.close() == SIRChildProcessResult::ChildProcessOk );
	}

	const char *szSleep[] = { "--sir-io-sleep" };
	const SIRChildProcessLaunch sleeping = { pszExecutable, szSleep, 1, nullptr };
	SIR_CHECK( process.start( sleeping ) == SIRChildProcessResult::ChildProcessOk );
	SIR_CHECK( process.waitFor( 1, nullptr ) == SIRChildProcessResult::ChildProcessTimedOut );
	SIR_CHECK( process.terminate() == SIRChildProcessResult::ChildProcessOk );
	SIR_CHECK( process.close() == SIRChildProcessResult::ChildProcessOk );
	SIR_CHECK( process.close() == SIRChildProcessResult::ChildProcessOk );
}

#if defined( __linux__ )
static uint32_t sirIOCountDescriptors( void )
{
	DIR *pDirectory = opendir( "/proc/self/fd" );
	SIR_CHECK( pDirectory != nullptr );
	uint32_t nCount = 0;
	while ( readdir( pDirectory ) != nullptr ) {
		++nCount;
	}
	SIR_CHECK( closedir( pDirectory ) == 0 );
	return nCount;
}
#endif

int main( int argc, char **argv )
{
	if ( argc > 1 ) {
		if ( strcmp( argv[1], "--sir-io-exit" ) == 0 ) {
			return 23;
		}
		if ( strcmp( argv[1], "--sir-io-sleep" ) == 0 ) {
			std::this_thread::sleep_for( std::chrono::milliseconds( 500 ) );
			return 31;
		}
	}
#if defined( __linux__ )
	const uint32_t nDescriptorsBefore = sirIOCountDescriptors();
#endif
	sirTestPositionalIOAndMapping();
	sirTestPipeStream();
	sirTestSemaphoreContention();
	sirTestFileSystem();
	sirTestThreadControl();

	const std::string szExecutable = std::filesystem::absolute( argv[0] ).string();
	sirTestChildProcess( szExecutable.c_str() );

#if defined( __linux__ )
	SIR_CHECK( sirIOCountDescriptors() == nDescriptorsBefore );
#endif
	return 0;
}
