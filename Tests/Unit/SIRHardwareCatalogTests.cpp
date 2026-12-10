/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#include <Core/Hardware/SIRHardwareCatalog.h>
#include <Core/Platform/Shared/Storage/SIRPlatformStorageQuery.h>

#if defined( __linux__ )
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/sysmacros.h>
#include <unistd.h>
#endif

#define SIR_REQUIRE( condition ) \
	do { \
		if ( !( condition ) ) { \
			fprintf( stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition ); \
			abort(); \
		} \
	} while ( 0 )

static_assert( std::is_trivial_v<SIRHardwareSnapshot> && std::is_standard_layout_v<SIRHardwareSnapshot> );
static_assert( std::is_trivial_v<SIRStorageDescriptor> && std::is_standard_layout_v<SIRStorageDescriptor> );

class SIRHardwareCatalogTests final
{
public:
	explicit SIRHardwareCatalogTests( void ) = delete;
	explicit SIRHardwareCatalogTests( const SIRHardwareCatalogTests& ) = delete;
	explicit SIRHardwareCatalogTests( SIRHardwareCatalogTests&& ) = delete;
	~SIRHardwareCatalogTests() = delete;

	SIRHardwareCatalogTests& operator=( const SIRHardwareCatalogTests& ) = delete;
	SIRHardwareCatalogTests& operator=( SIRHardwareCatalogTests&& ) = delete;

	static void testCatalog( void );
#if defined( __linux__ )
	static void testStorage( void );
#endif
};

void SIRHardwareCatalogTests::testCatalog( void )
{
	SIRHardwareCatalog catalog;
	SIRHardwareSnapshot first{};
	first.nGeneration = 99;
	SIR_REQUIRE( catalog.copySnapshot( &first ) == sirHardwareResult::HardwareInvalid );
	SIR_REQUIRE( first.nGeneration == 0 );
	SIR_REQUIRE( catalog.refresh() == sirHardwareResult::HardwareInvalid );

	SIRCPUInfoData cpu{};
	SIRSystemMemoryStats memory{};
	SIR_REQUIRE( SIRCPUInfo::query( &cpu ) );
	SIR_REQUIRE( SIRPlatformMemory::querySystem( &memory ) );
	const sirHardwareResult eInitial = catalog.initialize();
	SIR_REQUIRE( eInitial == sirHardwareResult::HardwareOk || eInitial == sirHardwareResult::HardwarePartial );
	SIR_REQUIRE( catalog.initialize() == sirHardwareResult::HardwareInvalid );
	SIR_REQUIRE( catalog.copySnapshot( &first ) == eInitial );
	SIR_REQUIRE( first.nGeneration != 0 );
	SIR_REQUIRE( first.cpu.info.nLogicalProcessorCount == cpu.nLogicalProcessorCount );
	SIR_REQUIRE( first.cpu.info.nFeatures == cpu.nFeatures );
	SIR_REQUIRE( first.cpu.nValidFields & static_cast<uint32_t>( sirCPUDescriptorField::CpuDescriptorLogicalCount ) );
	SIR_REQUIRE( ( ( first.cpu.nValidFields & static_cast<uint32_t>( sirCPUDescriptorField::CpuDescriptorPhysicalCount ) ) != 0 ) ==
	             ( cpu.nPhysicalCoreCount != 0 ) );
	SIR_REQUIRE( first.memory.system.nTotalPhysicalBytes == memory.nTotalPhysicalBytes );
	SIR_REQUIRE( first.memory.nValidFields & static_cast<uint32_t>( sirMemoryDescriptorField::MemoryDescriptorTotalPhysical ) );

	const SIRStorageQuery oldQuery{ ".", first.nGeneration };
	const sirHardwareResult eRefresh = catalog.refresh();
	SIRHardwareSnapshot second{};
	SIR_REQUIRE( eRefresh == sirHardwareResult::HardwareOk || eRefresh == sirHardwareResult::HardwarePartial );
	SIR_REQUIRE( catalog.copySnapshot( &second ) == eRefresh );
	SIR_REQUIRE( second.nGeneration > first.nGeneration );
	SIRStorageDescriptor storage{};
	SIR_REQUIRE( catalog.queryStorage( oldQuery, &storage ) == sirHardwareResult::HardwareStale );
	SIR_REQUIRE( storage.nGeneration == 0 );

	catalog.shutdown();
	SIR_REQUIRE( catalog.copySnapshot( &first ) == sirHardwareResult::HardwareInvalid );
	const sirHardwareResult eRestart = catalog.initialize();
	SIR_REQUIRE( eRestart == sirHardwareResult::HardwareOk || eRestart == sirHardwareResult::HardwarePartial );
	SIR_REQUIRE( catalog.copySnapshot( &first ) == eRestart );
	SIR_REQUIRE( first.nGeneration > second.nGeneration );
	const SIRStorageQuery currentQuery{ ".", first.nGeneration };
	SIR_REQUIRE( catalog.queryStorage( currentQuery, &storage ) == sirHardwareResult::HardwarePartial );
	SIR_REQUIRE( storage.nGeneration == first.nGeneration );
	SIR_REQUIRE( storage.volume.nSourceFlags & static_cast<uint32_t>( SIRStorageSource::StorageSourceAdvisoryPath ) );
	SIR_REQUIRE( storage.device.nValidFields == 0 );
}

#if defined( __linux__ )
void SIRHardwareCatalogTests::testStorage( void )
{
	char szPath[] = "/tmp/SIRHardwareCatalogTests-XXXXXX";
	const int32_t nFile = mkstemp( szPath );
	SIR_REQUIRE( nFile >= 0 );

	struct stat native
	{
	};

	struct statvfs space
	{
	};

	SIR_REQUIRE( fstat( nFile, &native ) == 0 );
	SIR_REQUIRE( fstatvfs( nFile, &space ) == 0 );

	SIRPlatformStorageObservation path{};
	SIR_REQUIRE( SIRPlatformStorageQuery::queryPath( szPath, &path ) == SIRPlatformStorageResult::PlatformStorageOk );
	SIR_REQUIRE( path.nSourceFlags & static_cast<uint32_t>( SIRStorageSource::StorageSourceAdvisoryPath ) );
	SIR_REQUIRE( path.nValidFields & static_cast<uint32_t>( SIRStorageField::StorageFileSystemDevice ) );
	SIR_REQUIRE( path.nDeviceMajor == major( native.st_dev ) );
	SIR_REQUIRE( path.nDeviceMinor == minor( native.st_dev ) );
	SIR_REQUIRE( path.nValidFields & static_cast<uint32_t>( SIRStorageField::StorageAllocationUnit ) );
	SIR_REQUIRE( path.nAllocationUnitBytes == space.f_frsize );
	SIR_REQUIRE( path.nValidFields & static_cast<uint32_t>( SIRStorageField::StorageTotalBytes ) );
	SIR_REQUIRE( path.nTotalBytes == space.f_blocks * space.f_frsize );

	SIR_REQUIRE( unlink( szPath ) == 0 );
	SIRPlatformStorageObservation opened{};
	SIR_REQUIRE( SIRPlatformStorageQuery::queryNativeFile( nFile, &opened ) == SIRPlatformStorageResult::PlatformStorageOk );
	SIR_REQUIRE( opened.nSourceFlags & static_cast<uint32_t>( SIRStorageSource::StorageSourceOpenHandle ) );
	SIR_REQUIRE( !( opened.nSourceFlags & static_cast<uint32_t>( SIRStorageSource::StorageSourceAdvisoryPath ) ) );
	SIR_REQUIRE( opened.nDeviceMajor == path.nDeviceMajor );
	SIR_REQUIRE( opened.nDeviceMinor == path.nDeviceMinor );
	SIR_REQUIRE( opened.nMountId == path.nMountId );
	SIR_REQUIRE( fcntl( nFile, F_GETFD ) != -1 );
	SIR_REQUIRE( close( nFile ) == 0 );

	SIR_REQUIRE( SIRPlatformStorageQuery::queryPath( szPath, &path ) == SIRPlatformStorageResult::PlatformStorageUnknown );
	SIR_REQUIRE( path.nValidFields == 0 );
	SIR_REQUIRE( path.nNativeError == ENOENT );
	SIR_REQUIRE( SIRPlatformStorageQuery::queryNativeFile( -1, &opened ) == SIRPlatformStorageResult::PlatformStorageInvalid );
	SIR_REQUIRE( opened.nValidFields == 0 );
	SIR_REQUIRE( SIRPlatformStorageQuery::queryPath( "", &path ) == SIRPlatformStorageResult::PlatformStorageInvalid );
	SIR_REQUIRE( path.nNativeError == 0 );
	SIR_REQUIRE( SIRPlatformStorageQuery::queryPath( ".", nullptr ) == SIRPlatformStorageResult::PlatformStorageInvalid );

	SIR_REQUIRE( SIRPlatformStorageQuery::queryPath( "/proc/self/status", &path ) == SIRPlatformStorageResult::PlatformStorageOk );
	SIR_REQUIRE( path.nValidFields & static_cast<uint32_t>( SIRStorageField::StorageMountId ) );
	SIR_REQUIRE( path.nValidFields & static_cast<uint32_t>( SIRStorageField::StorageFileSystemType ) );
	SIR_REQUIRE( strcmp( path.szFileSystemType, "proc" ) == 0 );
	SIR_REQUIRE( path.nValidFields & static_cast<uint32_t>( SIRStorageField::StorageTotalBytes ) );
	SIR_REQUIRE( path.nTotalBytes == 0 );
	SIR_REQUIRE( SIRPlatformStorageQuery::queryPath( "/dev/null", &path ) == SIRPlatformStorageResult::PlatformStorageUnsupported );
	SIR_REQUIRE( path.nValidFields == 0 );
}
#endif

int main()
{
	SIRHardwareCatalogTests::testCatalog();
#if defined( __linux__ )
	SIRHardwareCatalogTests::testStorage();
#endif
	return 0;
}
