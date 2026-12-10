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

#include <winioctl.h>
#include <virtdisk.h>

class SIRWindowsStorageObservation final
{
public:
	explicit SIRWindowsStorageObservation( void ) = delete;
	explicit SIRWindowsStorageObservation( const SIRWindowsStorageObservation& ) = delete;
	explicit SIRWindowsStorageObservation( SIRWindowsStorageObservation&& ) = delete;
	~SIRWindowsStorageObservation() = delete;

	SIRWindowsStorageObservation& operator=( const SIRWindowsStorageObservation& ) = delete;
	SIRWindowsStorageObservation& operator=( SIRWindowsStorageObservation&& ) = delete;

	static SIRPlatformStorageResult reportError( DWORD nError, SIRPlatformStorageObservation *pObservation ) noexcept;
	static void queryDeviceProperties( HANDLE hFile, SIRPlatformStorageObservation *pObservation ) noexcept;
	static void queryDiskExtents( HANDLE hFile, SIRPlatformStorageObservation *pObservation ) noexcept;
	static void querySeekPenalty( HANDLE hFile, SIRPlatformStorageObservation *pObservation ) noexcept;
	static void queryAlignment( HANDLE hFile, SIRPlatformStorageObservation *pObservation ) noexcept;
};

SIRPlatformStorageResult SIRWindowsStorageObservation::reportError( DWORD nError, SIRPlatformStorageObservation *pObservation ) noexcept
{
	pObservation->nNativeError = static_cast<uint32_t>( nError );
	switch ( nError ) {
	case ERROR_ACCESS_DENIED:
		return SIRPlatformStorageResult::PlatformStorageAccessDenied;
	case ERROR_FILE_NOT_FOUND:
	case ERROR_PATH_NOT_FOUND:
		return SIRPlatformStorageResult::PlatformStorageUnknown;
	case ERROR_INVALID_HANDLE:
	case ERROR_INVALID_NAME:
	case ERROR_NO_UNICODE_TRANSLATION:
		return SIRPlatformStorageResult::PlatformStorageInvalid;
	case ERROR_NOT_SUPPORTED:
	case ERROR_INVALID_FUNCTION:
		return SIRPlatformStorageResult::PlatformStorageUnsupported;
	default:
		return SIRPlatformStorageResult::PlatformStorageOsError;
	}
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

	wchar_t szPath[32768];
	if ( MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, pszUtf8Path, -1, szPath, static_cast<int32_t>( sizeof( szPath ) / sizeof( szPath[0] ) ) ) == 0 ) {
		return SIRWindowsStorageObservation::reportError( GetLastError(), pObservation );
	}
	const HANDLE hFile = CreateFileW(
		szPath, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr
	);
	if ( hFile == INVALID_HANDLE_VALUE ) {
		return SIRWindowsStorageObservation::reportError( GetLastError(), pObservation );
	}

	const SIRPlatformStorageResult eResult = queryNativeFile( hFile, pObservation );
	CloseHandle( hFile );
	if ( pObservation->nValidFields != 0 ) {
		pObservation->nSourceFlags = static_cast<uint32_t>( SIRStorageSource::StorageSourceAdvisoryPath );
	}
	return eResult;
}

void SIRWindowsStorageObservation::queryDeviceProperties( HANDLE hFile, SIRPlatformStorageObservation *pObservation ) noexcept
{
	// Query storage device property for medium, bus type, etc.
	STORAGE_PROPERTY_QUERY query{};
	query.PropertyId = StorageDeviceProperty;
	query.QueryType = PropertyStandardQuery;

	STORAGE_DEVICE_DESCRIPTOR descriptor{};
	DWORD bytesReturned = 0;

	if ( DeviceIoControl( hFile, IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof( query ), &descriptor, sizeof( descriptor ), &bytesReturned, nullptr ) ) {
		// Map bus type
		switch ( descriptor.BusType ) {
		case BusTypeAta:
			pObservation->eBus = SIRStorageBus::StorageBusATA;
			break;
		case BusTypeSata:
			pObservation->eBus = SIRStorageBus::StorageBusSATA;
			break;
		case BusTypeScsi:
			pObservation->eBus = SIRStorageBus::StorageBusSCSI;
			break;
		case BusTypeSas:
			pObservation->eBus = SIRStorageBus::StorageBusSAS;
			break;
		case BusTypeNvme:
			pObservation->eBus = SIRStorageBus::StorageBusNVMe;
			break;
		case BusTypeUsb:
			pObservation->eBus = SIRStorageBus::StorageBusUSB;
			break;
		case BusTypeVirtual:
			pObservation->eBus = SIRStorageBus::StorageBusVirtual;
			break;
		case BusTypeFileBackedVirtual:
			pObservation->eBus = SIRStorageBus::StorageBusVirtual;
			break;
		default:
			pObservation->eBus = SIRStorageBus::StorageBusUnknown;
			break;
		}
		pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageBus );

		// Determine medium from device type and characteristics
		if ( descriptor.RemovableMedia ) {
			pObservation->eMedium = SIRStorageMedium::StorageMediumOptical;
		} else if ( descriptor.BusType == BusTypeNvme ) {
			pObservation->eMedium = SIRStorageMedium::StorageMediumSolidState;
		} else {
			// Need to check seek penalty to determine HDD vs SSD
			pObservation->eMedium = SIRStorageMedium::StorageMediumUnknown;
		}
		pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageMedium );
	}
}

void SIRWindowsStorageObservation::queryDiskExtents( HANDLE hFile, SIRPlatformStorageObservation *pObservation ) noexcept
{
	VOLUME_DISK_EXTENTS extents{};
	DWORD bytesReturned = 0;

	if ( DeviceIoControl( hFile, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, nullptr, 0, &extents, sizeof( extents ), &bytesReturned, nullptr ) ) {
		if ( extents.NumberOfDiskExtents > 0 ) {
			// Use first disk extent for scheduling domain
			pObservation->nSchedulingDomain = extents.Extents[0].DiskNumber + 1; // 1-based domain ID
			pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageSchedulingDomain );
		}
	}
}

void SIRWindowsStorageObservation::querySeekPenalty( HANDLE hFile, SIRPlatformStorageObservation *pObservation ) noexcept
{
	if ( pObservation->eMedium != SIRStorageMedium::StorageMediumUnknown ) {
		return; // Already determined
	}

	STORAGE_PROPERTY_QUERY query{};
	query.PropertyId = StorageSeekPenaltyProperty;
	query.QueryType = PropertyStandardQuery;

	DEVICE_SEEK_PENALTY_DESCRIPTOR penalty{};
	DWORD bytesReturned = 0;

	if ( DeviceIoControl( hFile, IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof( query ), &penalty, sizeof( penalty ), &bytesReturned, nullptr ) ) {
		if ( penalty.IncursSeekPenalty ) {
			pObservation->eMedium = SIRStorageMedium::StorageMediumRotational;
		} else {
			pObservation->eMedium = SIRStorageMedium::StorageMediumSolidState;
		}
		pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageMedium );
	}
}

void SIRWindowsStorageObservation::queryAlignment( HANDLE hFile, SIRPlatformStorageObservation *pObservation ) noexcept
{
	STORAGE_PROPERTY_QUERY query{};
	query.PropertyId = StorageAlignmentProperty;
	query.QueryType = PropertyStandardQuery;

	STORAGE_ALIGNMENT_DESCRIPTOR alignment{};
	DWORD bytesReturned = 0;

	if ( DeviceIoControl( hFile, IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof( query ), &alignment, sizeof( alignment ), &bytesReturned, nullptr ) ) {
		pObservation->nLogicalSectorSize = alignment.BytesPerLogicalSector;
		pObservation->nPhysicalSectorSize = alignment.BytesPerPhysicalSector;
		pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageLogicalSectorSize ) | static_cast<uint32_t>( SIRStorageField::StoragePhysicalSectorSize );

		// Optimal transfer size is typically the physical sector size or a multiple
		pObservation->nOptimalTransferSize = alignment.BytesPerPhysicalSector;
		pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageOptimalTransferSize );

		// Maximum transfer size - use a reasonable default
		pObservation->nMaximumTransferSize = 1024 * 1024; // 1MB
		pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageMaximumTransferSize );
	}
}

SIRPlatformStorageResult SIRPlatformStorageQuery::queryNativeFile( HANDLE hFile, SIRPlatformStorageObservation *pObservation ) noexcept
{
	if ( pObservation == nullptr ) {
		return SIRPlatformStorageResult::PlatformStorageInvalid;
	}
	*pObservation = {};
	if ( hFile == nullptr || hFile == INVALID_HANDLE_VALUE ) {
		return SIRPlatformStorageResult::PlatformStorageInvalid;
	}
	SetLastError( ERROR_SUCCESS );
	const DWORD nType = GetFileType( hFile );
	if ( nType == FILE_TYPE_UNKNOWN ) {
		const DWORD nError = GetLastError();
		if ( nError != ERROR_SUCCESS ) {
			return SIRWindowsStorageObservation::reportError( nError, pObservation );
		}
	}
	if ( nType != FILE_TYPE_DISK ) {
		return SIRPlatformStorageResult::PlatformStorageUnsupported;
	}

	wchar_t szType[32]{};
	DWORD nFlags{};
	if ( !GetVolumeInformationByHandleW(
			 hFile, nullptr, 0, nullptr, nullptr, &nFlags, szType, static_cast<DWORD>( sizeof( szType ) / sizeof( szType[0] ) )
		 ) ) {
		return SIRWindowsStorageObservation::reportError( GetLastError(), pObservation );
	}
	pObservation->nSourceFlags = static_cast<uint32_t>( SIRStorageSource::StorageSourceOpenHandle );
	pObservation->nValidFields = static_cast<uint32_t>( SIRStorageField::StorageReadOnly );
	if ( ( nFlags & FILE_READ_ONLY_VOLUME ) != 0 ) {
		pObservation->nVolumeAttributes |= static_cast<uint32_t>( SIRStorageVolumeAttribute::StorageVolumeReadOnly );
	}
	if ( szType[0] != L'\0' && WideCharToMultiByte(
								   CP_UTF8,
								   WC_ERR_INVALID_CHARS,
								   szType,
								   -1,
								   pObservation->szFileSystemType,
								   static_cast<int32_t>( sizeof( pObservation->szFileSystemType ) ),
								   nullptr,
								   nullptr
							   ) != 0 ) {
		pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageFileSystemType );
	}

	// Query additional storage properties
	SIRWindowsStorageObservation::queryDeviceProperties( hFile, pObservation );
	SIRWindowsStorageObservation::queryDiskExtents( hFile, pObservation );
	SIRWindowsStorageObservation::querySeekPenalty( hFile, pObservation );
	SIRWindowsStorageObservation::queryAlignment( hFile, pObservation );

	pObservation->nObservedMonotonicNanoseconds = SIRPlatformTime::getMonotonicNanoseconds();
	if ( pObservation->nObservedMonotonicNanoseconds != 0 ) {
		pObservation->nValidFields |= static_cast<uint32_t>( SIRStorageField::StorageObservationTime );
	}

	return SIRPlatformStorageResult::PlatformStoragePartial;
}
