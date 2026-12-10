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

#include <Core/Platform/Shared/Files/SIRPlatformStorageQuery.h>
#include <Core/Platform/Shared/System/SIRPlatformTime.h>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/sysmacros.h>
#include <unistd.h>
#include <cstdio>
#include <cstring>
#include <dirent.h>

class SIRLinuxStorageObservation final
{
public:
	explicit SIRLinuxStorageObservation( void ) = delete;
	explicit SIRLinuxStorageObservation( const SIRLinuxStorageObservation& ) = delete;
	explicit SIRLinuxStorageObservation( SIRLinuxStorageObservation&& ) = delete;
	~SIRLinuxStorageObservation() = delete;

	SIRLinuxStorageObservation& operator=( const SIRLinuxStorageObservation& ) = delete;
	SIRLinuxStorageObservation& operator=( SIRLinuxStorageObservation&& ) = delete;

	static SIRPlatformStorageResult reportError( int32_t nError, SIRPlatformStorageObservation *pObservation ) noexcept;
	static void readMount( int32_t nFile, SIRPlatformStorageObservation *pObservation ) noexcept;
	static void readSpace( int32_t nFile, SIRPlatformStorageObservation *pObservation ) noexcept;
	static void querySysfs( int32_t nFile, SIRPlatformStorageObservation *pObservation ) noexcept;
	static bool isComplete( const SIRPlatformStorageObservation& rObservation ) noexcept;

private:
	static bool copyFileSystemType( const char *pszLine, SIRPlatformStorageObservation *pObservation ) noexcept;
	static bool blocksToBytes( uint64_t nBlocks, uint64_t nUnit, uint64_t *pBytes ) noexcept;
	static bool readSysfsValue( const char *pszPath, char *pszBuffer, size_t nCapacity ) noexcept;
	static bool parseUInt64( const char *pszBuffer, uint64_t *pValue ) noexcept;
	static SIRStorageMedium classifyMedium( const char *pszRotational, const char *pszVendor, const char *pszModel ) noexcept;
	static SIRStorageBus classifyBus( const char *pszVendor, const char *pszModel, const char *pszPath ) noexcept;
};

SIRPlatformStorageResult SIRLinuxStorageObservation::reportError( int32_t nError, SIRPlatformStorageObservation *pObservation ) noexcept
{
	pObservation->nNativeError = static_cast<uint32_t>( nError );
	switch ( nError ) {
	case EACCES:
	case EPERM:
		return SIRPlatformStorageResult::PlatformStorageAccessDenied;
	case ENOENT:
	case ENOTDIR:
		return SIRPlatformStorageResult::PlatformStorageUnknown;
	case EBADF:
	case EINVAL:
		return SIRPlatformStorageResult::PlatformStorageInvalid;
	default:
		return SIRPlatformStorageResult::PlatformStorageOsError;
	}
}

void SIRLinuxStorageObservation::readMount( int32_t nFile, SIRPlatformStorageObservation *pObservation ) noexcept
{
#if defined( STATX_MNT_ID )
	struct statx extended{};

	if ( statx( nFile, "", AT_EMPTY_PATH | AT_STATX_DONT_SYNC, STATX_MNT_ID, &extended ) != 0 || ( extended.stx_mask & STATX_MNT_ID ) == 0 ) {
		return;
	}

	pObservation->nMountId = extended.stx_mnt_id;
	pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageMountId );
	FILE *pMounts = fopen( "/proc/self/mountinfo", "re" );
	if ( pMounts == nullptr ) {
		return;
	}

	// Read complete records or their first chunk. Skip the rest of long
	// records so an option or escaped mountpoint cannot look like a new row.
	char szLine[4096];
	bool bFirstChunk = true;
	while ( fgets( szLine, sizeof( szLine ), pMounts ) != nullptr ) {
		if ( bFirstChunk && copyFileSystemType( szLine, pObservation ) ) {
			break;
		}
		bFirstChunk = strchr( szLine, '\n' ) != nullptr;
	}
	fclose( pMounts );
#else
	( void )nFile;
	( void )pObservation;
#endif
}

bool SIRLinuxStorageObservation::copyFileSystemType( const char *pszLine, SIRPlatformStorageObservation *pObservation ) noexcept
{
	const char *pszIdEnd = strchr( pszLine, ' ' );
	if ( pszIdEnd == nullptr ) {
		return false;
	}
	uint64_t nId{};
	const std::from_chars_result parse = std::from_chars( pszLine, pszIdEnd, nId );
	if ( parse.ec != std::errc{} || parse.ptr != pszIdEnd || nId != pObservation->nMountId ) {
		return false;
	}

	const char *pszSeparator = strstr( pszIdEnd, " - " );
	if ( pszSeparator == nullptr ) {
		return false;
	}
	const char *pszType = pszSeparator + 3;
	const char *pszTypeEnd = strchr( pszType, ' ' );
	if ( pszTypeEnd == nullptr || pszTypeEnd == pszType ) {
		return false;
	}
	const size_t nLength = static_cast<size_t>( pszTypeEnd - pszType );
	if ( nLength >= sizeof( pObservation->szFileSystemType ) ) {
		return false;
	}
	memcpy( pObservation->szFileSystemType, pszType, nLength );
	pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageFileSystemType );
	return true;
}

void SIRLinuxStorageObservation::readSpace( int32_t nFile, SIRPlatformStorageObservation *pObservation ) noexcept
{
	struct statvfs space{};

	if ( fstatvfs( nFile, &space ) != 0 ) {
		pObservation->nNativeError = static_cast<uint32_t>( errno );
		return;
	}
	if ( ( space.f_flag & ST_RDONLY ) != 0 ) {
		pObservation->nVolumeAttributes |= static_cast<uint32_t>( SIRStorageVolumeAttribute::StorageVolumeReadOnly );
	}
	pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageReadOnly );

	const uint64_t nUnit = static_cast<uint64_t>( space.f_frsize );
	if ( nUnit == 0 ) {
		return;
	}
	pObservation->nAllocationUnitBytes = nUnit;
	pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageAllocationUnit );
	if ( space.f_blocks != static_cast<fsblkcnt_t>( -1 ) && blocksToBytes( space.f_blocks, nUnit, &pObservation->nTotalBytes ) ) {
		pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageTotalBytes );
	}
	if ( space.f_bfree != static_cast<fsblkcnt_t>( -1 ) && blocksToBytes( space.f_bfree, nUnit, &pObservation->nFreeBytes ) ) {
		pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageFreeBytes );
	}
	if ( space.f_bavail != static_cast<fsblkcnt_t>( -1 ) && blocksToBytes( space.f_bavail, nUnit, &pObservation->nAvailableBytes ) ) {
		pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageAvailableBytes );
	}
}

bool SIRLinuxStorageObservation::blocksToBytes( uint64_t nBlocks, uint64_t nUnit, uint64_t *pBytes ) noexcept
{
	if ( nBlocks > UINT64_MAX / nUnit ) {
		return false;
	}
	*pBytes = nBlocks * nUnit;
	return true;
}

bool SIRLinuxStorageObservation::isComplete( const SIRPlatformStorageObservation& rObservation ) noexcept
{
	constexpr uint32_t nRequired = static_cast<uint32_t>( SIRStorageField::StorageFileSystemDevice ) |
								   static_cast<uint32_t>( SIRStorageField::StorageMountId ) | static_cast<uint32_t>( SIRStorageField::StorageFileSystemType ) |
								   static_cast<uint32_t>( SIRStorageField::StorageAllocationUnit ) |
								   static_cast<uint32_t>( SIRStorageField::StorageTotalBytes ) | static_cast<uint32_t>( SIRStorageField::StorageFreeBytes ) |
								   static_cast<uint32_t>( SIRStorageField::StorageAvailableBytes ) | static_cast<uint32_t>( SIRStorageField::StorageReadOnly ) |
								   static_cast<uint32_t>( SIRStorageField::StorageObservationTime ) |
								   static_cast<uint32_t>( SIRStorageField::StorageMedium ) |
								   static_cast<uint32_t>( SIRStorageField::StorageBus ) |
								   static_cast<uint32_t>( SIRStorageField::StorageSchedulingDomain ) |
								   static_cast<uint32_t>( SIRStorageField::StorageLogicalSectorSize ) |
								   static_cast<uint32_t>( SIRStorageField::StoragePhysicalSectorSize ) |
								   static_cast<uint32_t>( SIRStorageField::StorageOptimalTransferSize ) |
								   static_cast<uint32_t>( SIRStorageField::StorageMaximumTransferSize );
	return ( rObservation.nValidFields & nRequired ) == nRequired;
}

void SIRLinuxStorageObservation::querySysfs( int32_t nFile, SIRPlatformStorageObservation *pObservation ) noexcept
{
	struct stat info{};
	if ( fstat( nFile, &info ) != 0 ) {
		return;
	}

	// Get major:minor for sysfs path
	uint32_t nMajor = major( info.st_dev );
	uint32_t nMinor = minor( info.st_dev );

	char szSysfsPath[256];
	snprintf( szSysfsPath, sizeof( szSysfsPath ), "/sys/dev/block/%u:%u", nMajor, nMinor );

	char szBuffer[256];

	// Read rotational flag (0 = SSD, 1 = HDD)
	if ( readSysfsValue( szSysfsPath, szBuffer, sizeof( szBuffer ) ) ) {
		char szRotationalPath[512];
		snprintf( szRotationalPath, sizeof( szRotationalPath ), "%s/queue/rotational", szSysfsPath );
		if ( readSysfsValue( szRotationalPath, szBuffer, sizeof( szBuffer ) ) ) {
			pObservation->eMedium = ( szBuffer[0] == '1' ) ? SIRStorageMedium::StorageMediumRotational : SIRStorageMedium::StorageMediumSolidState;
			pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageMedium );
		}
	}

	// Read logical/physical sector sizes
	if ( readSysfsValue( szSysfsPath, szBuffer, sizeof( szBuffer ) ) ) {
		char szLogicalPath[512];
		snprintf( szLogicalPath, sizeof( szLogicalPath ), "%s/queue/logical_block_size", szSysfsPath );
		if ( readSysfsValue( szLogicalPath, szBuffer, sizeof( szBuffer ) ) ) {
			uint64_t nValue = 0;
			if ( parseUInt64( szBuffer, &nValue ) ) {
				pObservation->nLogicalSectorSize = static_cast<uint32_t>( nValue );
				pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageLogicalSectorSize );
			}
		}

		char szPhysicalPath[512];
		snprintf( szPhysicalPath, sizeof( szPhysicalPath ), "%s/queue/physical_block_size", szSysfsPath );
		if ( readSysfsValue( szPhysicalPath, szBuffer, sizeof( szBuffer ) ) ) {
			uint64_t nValue = 0;
			if ( parseUInt64( szBuffer, &nValue ) ) {
				pObservation->nPhysicalSectorSize = static_cast<uint32_t>( nValue );
				pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StoragePhysicalSectorSize );
			}
		}

		// Read optimal/max transfer sizes
		char szOptimalPath[512];
		snprintf( szOptimalPath, sizeof( szOptimalPath ), "%s/queue/optimal_io_size", szSysfsPath );
		if ( readSysfsValue( szOptimalPath, szBuffer, sizeof( szBuffer ) ) ) {
			uint64_t nValue = 0;
			if ( parseUInt64( szBuffer, &nValue ) && nValue > 0 ) {
				pObservation->nOptimalTransferSize = static_cast<uint32_t>( nValue );
				pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageOptimalTransferSize );
			}
		}

		char szMaxPath[512];
		snprintf( szMaxPath, sizeof( szMaxPath ), "%s/queue/max_hw_sectors_kb", szSysfsPath );
		if ( readSysfsValue( szMaxPath, szBuffer, sizeof( szBuffer ) ) ) {
			uint64_t nValue = 0;
			if ( parseUInt64( szBuffer, &nValue ) && nValue > 0 ) {
				pObservation->nMaximumTransferSize = static_cast<uint32_t>( nValue * 1024 ); // Convert from KB to bytes
				pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageMaximumTransferSize );
			}
		}
	}

	// Read vendor/model for bus classification
	char szVendor[256] = {};
	char szModel[256] = {};
	char szVendorPath[512];
	snprintf( szVendorPath, sizeof( szVendorPath ), "%s/device/vendor", szSysfsPath );
	readSysfsValue( szVendorPath, szVendor, sizeof( szVendor ) );

	char szModelPath[512];
	snprintf( szModelPath, sizeof( szModelPath ), "%s/device/model", szSysfsPath );
	readSysfsValue( szModelPath, szModel, sizeof( szModel ) );

	pObservation->eBus = classifyBus( szVendor, szModel, szSysfsPath );
	pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageBus );

	// Use major:minor as scheduling domain
	pObservation->nSchedulingDomain = ( nMajor << 16 ) | nMinor;
	if ( pObservation->nSchedulingDomain != 0 ) {
		pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageSchedulingDomain );
	}
}

bool SIRLinuxStorageObservation::readSysfsValue( const char *pszPath, char *pszBuffer, size_t nCapacity ) noexcept
{
	if ( pszPath == nullptr || pszBuffer == nullptr || nCapacity == 0 ) {
		return false;
	}

	FILE *pFile = fopen( pszPath, "r" );
	if ( pFile == nullptr ) {
		return false;
	}

	bool bResult = false;
	if ( fgets( pszBuffer, static_cast<int>( nCapacity ), pFile ) != nullptr ) {
		bResult = true;
		// Remove trailing newline
		size_t nLen = strlen( pszBuffer );
		if ( nLen > 0 && pszBuffer[nLen - 1] == '\n' ) {
			pszBuffer[nLen - 1] = '\0';
		}
	}
	fclose( pFile );
	return bResult;
}

bool SIRLinuxStorageObservation::parseUInt64( const char *pszBuffer, uint64_t *pValue ) noexcept
{
	if ( pszBuffer == nullptr || pValue == nullptr ) {
		return false;
	}

	char *pszEnd = nullptr;
	errno = 0;
	unsigned long long nValue = strtoull( pszBuffer, &pszEnd, 10 );
	if ( errno != 0 || pszEnd == pszBuffer || ( *pszEnd != '\0' && *pszEnd != '\n' && *pszEnd != '\r' ) ) {
		return false;
	}
	*pValue = nValue;
	return true;
}

SIRStorageMedium SIRLinuxStorageObservation::classifyMedium( const char *pszRotational, const char *pszVendor, const char *pszModel ) noexcept
{
	( void )pszVendor;
	( void )pszModel;

	if ( pszRotational != nullptr && pszRotational[0] == '1' ) {
		return SIRStorageMedium::StorageMediumRotational;
	}
	if ( pszRotational != nullptr && pszRotational[0] == '0' ) {
		return SIRStorageMedium::StorageMediumSolidState;
	}
	return SIRStorageMedium::StorageMediumUnknown;
}

SIRStorageBus SIRLinuxStorageObservation::classifyBus( const char *pszVendor, const char *pszModel, const char *pszPath ) noexcept
{
	( void )pszPath;

	if ( pszVendor != nullptr ) {
		if ( strstr( pszVendor, "NVMe" ) != nullptr || strstr( pszVendor, "nvme" ) != nullptr ) {
			return SIRStorageBus::StorageBusNVMe;
		}
		if ( strstr( pszVendor, "ATA" ) != nullptr || strstr( pszVendor, "ata" ) != nullptr ) {
			return SIRStorageBus::StorageBusATA;
		}
		if ( strstr( pszVendor, "SATA" ) != nullptr || strstr( pszVendor, "sata" ) != nullptr ) {
			return SIRStorageBus::StorageBusSATA;
		}
		if ( strstr( pszVendor, "SCSI" ) != nullptr || strstr( pszVendor, "scsi" ) != nullptr ) {
			return SIRStorageBus::StorageBusSCSI;
		}
		if ( strstr( pszVendor, "SAS" ) != nullptr || strstr( pszVendor, "sas" ) != nullptr ) {
			return SIRStorageBus::StorageBusSAS;
		}
		if ( strstr( pszVendor, "USB" ) != nullptr || strstr( pszVendor, "usb" ) != nullptr ) {
			return SIRStorageBus::StorageBusUSB;
		}
		if ( strstr( pszVendor, "Virtual" ) != nullptr || strstr( pszVendor, "virtual" ) != nullptr ) {
			return SIRStorageBus::StorageBusVirtual;
		}
	}

	if ( pszModel != nullptr ) {
		if ( strstr( pszModel, "NVMe" ) != nullptr || strstr( pszModel, "nvme" ) != nullptr ) {
			return SIRStorageBus::StorageBusNVMe;
		}
		if ( strstr( pszModel, "Virtual" ) != nullptr || strstr( pszModel, "virtual" ) != nullptr ) {
			return SIRStorageBus::StorageBusVirtual;
		}
	}

	return SIRStorageBus::StorageBusUnknown;
}

SIRPlatformStorageResult SIRPlatformStorageQuery::queryPath( const char *pszUtf8Path, SIRPlatformStorageObservation *pObservation ) noexcept
{
	if ( pObservation == nullptr ) {
		return SIRPlatformStorageResult::PlatformStorageInvalid;
	}
	*pObservation = {};
	if ( pszUtf8Path == nullptr || pszUtf8Path[0] == '\0' ) {
		return SIRPlatformStorageResult::PlatformStorageInvalid;
	}
	const int32_t nFile = open( pszUtf8Path, O_PATH | O_CLOEXEC );
	if ( nFile < 0 ) {
		return SIRLinuxStorageObservation::reportError( errno, pObservation );
	}
	const SIRPlatformStorageResult eResult = queryNativeFile( nFile, pObservation );
	close( nFile );
	if ( pObservation->nValidFields != 0 ) {
		pObservation->nSourceFlags = static_cast<uint32_t>( SIRStorageSource::StorageSourceAdvisoryPath );
	}
	return eResult;
}

SIRPlatformStorageResult SIRPlatformStorageQuery::queryNativeFile( int nFile, SIRPlatformStorageObservation *pObservation ) noexcept
{
	if ( pObservation == nullptr ) {
		return SIRPlatformStorageResult::PlatformStorageInvalid;
	}
	*pObservation = {};
	if ( nFile < 0 ) {
		return SIRPlatformStorageResult::PlatformStorageInvalid;
	}

	struct stat info{};

	if ( fstat( nFile, &info ) != 0 ) {
		return SIRLinuxStorageObservation::reportError( errno, pObservation );
	}
	if ( !S_ISREG( info.st_mode ) && !S_ISDIR( info.st_mode ) ) {
		return SIRPlatformStorageResult::PlatformStorageUnsupported;
	}

	pObservation->nDeviceMajor = major( info.st_dev );
	pObservation->nDeviceMinor = minor( info.st_dev );
	pObservation->nValidFields = static_cast<uint32_t>( SIRStorageField::StorageFileSystemDevice );
	pObservation->nSourceFlags = static_cast<uint32_t>( SIRStorageSource::StorageSourceOpenHandle );
	SIRLinuxStorageObservation::readMount( nFile, pObservation );
	SIRLinuxStorageObservation::readSpace( nFile, pObservation );
	SIRLinuxStorageObservation::querySysfs( nFile, pObservation );

	pObservation->nObservedMonotonicNanoseconds = SIRPlatformTime::getMonotonicNanoseconds();
	if ( pObservation->nObservedMonotonicNanoseconds != 0 ) {
		pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageObservationTime );
	}
	return SIRLinuxStorageObservation::isComplete( *pObservation ) ? SIRPlatformStorageResult::PlatformStorageOk
																   : SIRPlatformStorageResult::PlatformStoragePartial;
}
