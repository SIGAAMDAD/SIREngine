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

#include <Core/Platform/Shared/Files/SIRPlatformFileMapping.h>

SIRPlatformFileMapping::SIRPlatformFileMapping( void ) noexcept
	: m_pBase( nullptr ),
	  m_pData( nullptr ),
	  m_nMappedBytes( 0 ),
	  m_nViewOffset( 0 ),
	  m_nViewBytes( 0 ),
	  m_hNativeMapping( nullptr ),
	  m_eMode( SIRFileMapMode::FileMapReadOnly )
{
}

SIRPlatformFileMapping::SIRPlatformFileMapping( SIRPlatformFileMapping&& other ) noexcept
	: m_pBase( other.m_pBase ),
	  m_pData( other.m_pData ),
	  m_nMappedBytes( other.m_nMappedBytes ),
	  m_nViewOffset( other.m_nViewOffset ),
	  m_nViewBytes( other.m_nViewBytes ),
	  m_hNativeMapping( other.m_hNativeMapping ),
	  m_eMode( other.m_eMode )
{
	other.m_pBase = nullptr;
	other.m_pData = nullptr;
	other.m_nMappedBytes = 0;
	other.m_nViewOffset = 0;
	other.m_nViewBytes = 0;
	other.m_hNativeMapping = nullptr;
	other.m_eMode = SIRFileMapMode::FileMapReadOnly;
}

SIRPlatformFileMapping::~SIRPlatformFileMapping( void ) noexcept
{
	static_cast<void>( unmap() );
}

SIRFileResult SIRPlatformFileMapping::map( const SIRPlatformFile& rFile, uint64_t nOffset, uint64_t nBytes, SIRFileMapMode eMode ) noexcept
{
	if ( isMapped() || !rFile.isOpen() || eMode > SIRFileMapMode::FileMapCopyOnWrite || ( rFile.m_nFlags & static_cast<uint32_t>(SIRFileOpenFlag::FileOpenRead) ) == 0 ||
		 ( eMode == SIRFileMapMode::FileMapReadWrite && ( rFile.m_nFlags & static_cast<uint32_t>(SIRFileOpenFlag::FileOpenWrite) ) == 0 ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	uint64_t nFileBytes = 0;
	SIRFileResult eResult = rFile.getSize( &nFileBytes );
	if ( eResult != SIRFileResult::FileOk ) {
		return eResult;
	}
	if ( nOffset >= nFileBytes || nOffset > static_cast<uint64_t>( INT64_MAX ) ) {
		return SIRFileResult::FileOutOfRange;
	}
	if ( nBytes == 0 ) {
		nBytes = nFileBytes - nOffset;
	}
	if ( nBytes > nFileBytes - nOffset ) {
		return SIRFileResult::FileOutOfRange;
	}

	SYSTEM_INFO info{};
	GetSystemInfo( &info );
	if ( info.dwAllocationGranularity == 0 ) {
		return SIRFileResult::FileIoError;
	}

	const uint64_t nAlignment = static_cast<uint64_t>( info.dwAllocationGranularity );
	const uint64_t nAlignedOffset = nOffset - nOffset % nAlignment;
	const uint64_t nDelta = nOffset - nAlignedOffset;
	if ( nBytes > SIZE_MAX - nDelta || nAlignedOffset > static_cast<uint64_t>( INT64_MAX ) ) {
		return SIRFileResult::FileOutOfRange;
	}

	const uint64_t nMappedBytes = nDelta + nBytes;
	const DWORD nProtection = eMode == SIRFileMapMode::FileMapReadOnly
								  ? PAGE_READONLY
								  : ( eMode == SIRFileMapMode::FileMapCopyOnWrite ? PAGE_WRITECOPY : PAGE_READWRITE );
	const DWORD nAccess = eMode == SIRFileMapMode::FileMapReadOnly
							  ? FILE_MAP_READ
							  : ( eMode == SIRFileMapMode::FileMapCopyOnWrite ? FILE_MAP_COPY : FILE_MAP_WRITE );
	HANDLE hMapping = CreateFileMappingW( rFile.m_hNativeHandle, nullptr, nProtection, 0, 0, nullptr );
	if ( hMapping == nullptr ) {
		return GetLastError() == ERROR_ACCESS_DENIED ? SIRFileResult::FileAccessDenied : SIRFileResult::FileIoError;
	}

	void *pBase = MapViewOfFile(
		hMapping, nAccess, static_cast<DWORD>( nAlignedOffset >> 32 ), static_cast<DWORD>( nAlignedOffset ), static_cast<SIZE_T>( nMappedBytes )
	);
	if ( pBase == nullptr ) {
		const DWORD nError = GetLastError();
		CloseHandle( hMapping );
		return nError == ERROR_ACCESS_DENIED ? SIRFileResult::FileAccessDenied : SIRFileResult::FileIoError;
	}

	m_pBase = pBase;
	m_pData = static_cast<uint8_t *>( pBase ) + nDelta;
	m_nMappedBytes = nMappedBytes;
	m_nViewOffset = nOffset;
	m_nViewBytes = nBytes;
	m_hNativeMapping = hMapping;
	m_eMode = eMode;

	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformFileMapping::unmap( void ) noexcept
{
	if ( !isMapped() ) {
		return SIRFileResult::FileOk;
	}
	if ( !UnmapViewOfFile( m_pBase ) ) {
		return SIRFileResult::FileIoError;
	}
	const BOOL bClosed = CloseHandle( m_hNativeMapping );
	m_pBase = nullptr;
	m_pData = nullptr;
	m_nMappedBytes = 0;
	m_nViewBytes = 0;
	m_nViewOffset = 0;
	m_hNativeMapping = nullptr;
	m_eMode = SIRFileMapMode::FileMapReadOnly;
	return bClosed ? SIRFileResult::FileOk : SIRFileResult::FileIoError;
}

SIRFileResult SIRPlatformFileMapping::flush( void ) const noexcept
{
	if ( !isMapped() ) {
		return SIRFileResult::FileClosed;
	}
	if ( m_eMode != SIRFileMapMode::FileMapReadWrite ) {
		return SIRFileResult::FileInvalidArgument;
	}
	return FlushViewOfFile( m_pBase, static_cast<SIZE_T>( m_nMappedBytes ) ) ? SIRFileResult::FileOk : SIRFileResult::FileIoError;
}

bool SIRPlatformFileMapping::isMapped( void ) const noexcept
{
	return m_pBase != nullptr;
}

const uint8_t *SIRPlatformFileMapping::getData( void ) const noexcept
{
	return m_pData;
}

uint8_t *SIRPlatformFileMapping::getWritableData( void ) noexcept
{
	return m_eMode == SIRFileMapMode::FileMapReadOnly ? nullptr : m_pData;
}

uint64_t SIRPlatformFileMapping::getSize( void ) const noexcept
{
	return m_nViewBytes;
}

uint64_t SIRPlatformFileMapping::getOffset( void ) const noexcept
{
	return m_nViewOffset;
}

SIRPlatformStorageResult SIRPlatformFileMapping::advise( uint64_t nOffset, uint64_t nBytes, SIRStorageAdvice eAdvice ) const noexcept
{
	if ( !isMapped() ) {
		return SIRPlatformStorageResult::PlatformStorageInvalid;
	}
	if ( nBytes == 0 ) {
		return SIRPlatformStorageResult::PlatformStorageOk;
	}
	if ( nOffset > m_nViewBytes || nBytes > m_nViewBytes - nOffset ) {
		return SIRPlatformStorageResult::PlatformStorageInvalid;
	}

	// On Windows, use PrefetchVirtualMemory if available (Windows 8+)
	// For other advice types, we return Unsupported as Windows doesn't have direct equivalents
	// for all POSIX fadvise hints on memory mappings.

	switch ( eAdvice ) {
	case SIRStorageAdvice::StorageAdviceNormal:
		// No specific action needed for normal
		return SIRPlatformStorageResult::PlatformStorageOk;
	case SIRStorageAdvice::StorageAdviceSequential:
	case SIRStorageAdvice::StorageAdviceRandom:
	case SIRStorageAdvice::StorageAdviceWillNeed:
		// Windows doesn't have direct madvise equivalents for these on mapped memory
		// PrefetchVirtualMemory is only for WillNeed-like behavior
		return SIRPlatformStorageResult::PlatformStorageUnsupported;
	}

	return SIRPlatformStorageResult::PlatformStorageUnsupported;
}
