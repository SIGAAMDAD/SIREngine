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

#include <errno.h>
#include <limits.h>
#include <sys/mman.h>
#include <unistd.h>

SIRPlatformFileMapping::SIRPlatformFileMapping( void ) noexcept
	: m_pBase( nullptr ),
	  m_pData( nullptr ),
	  m_nMappedBytes( 0 ),
	  m_nViewOffset( 0 ),
	  m_nViewBytes( 0 ),
	  m_eMode( SIRFileMapMode::FileMapReadOnly )
{
}

SIRPlatformFileMapping::SIRPlatformFileMapping( SIRPlatformFileMapping&& other ) noexcept
	: m_pBase( other.m_pBase ),
	  m_pData( other.m_pData ),
	  m_nMappedBytes( other.m_nMappedBytes ),
	  m_nViewOffset( other.m_nViewOffset ),
	  m_nViewBytes( other.m_nViewBytes ),
	  m_eMode( other.m_eMode )
{
	other.m_pBase = nullptr;
	other.m_pData = nullptr;
	other.m_nMappedBytes = 0;
	other.m_nViewOffset = 0;
	other.m_nViewBytes = 0;
	other.m_eMode = SIRFileMapMode::FileMapReadOnly;
}

SIRPlatformFileMapping::~SIRPlatformFileMapping( void ) noexcept
{
	static_cast<void>( unmap() );
}

SIRFileResult SIRPlatformFileMapping::map( const SIRPlatformFile& rFile, uint64_t nOffset, uint64_t nBytes, SIRFileMapMode eMode ) noexcept
{
	if ( isMapped() || !rFile.isOpen() || eMode > SIRFileMapMode::FileMapCopyOnWrite ||
		 ( rFile.m_nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) ) == 0 ||
		 ( eMode == SIRFileMapMode::FileMapReadWrite && ( rFile.m_nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) ) == 0 ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	uint64_t nFileBytes = 0;
	SIRFileResult eResult = rFile.getSize( &nFileBytes );
	if ( eResult != SIRFileResult::FileOk ) {
		return eResult;
	}
	// getSize() reads a signed off_t, so a valid offset strictly smaller
	// than nFileBytes cannot exceed INT64_MAX.
	if ( nOffset >= nFileBytes ) {
		return SIRFileResult::FileOutOfRange;
	}
	if ( nBytes == 0 ) {
		nBytes = nFileBytes - nOffset;
	}
	if ( nBytes > nFileBytes - nOffset ) {
		return SIRFileResult::FileOutOfRange;
	}

	const long nPage = sysconf( _SC_PAGESIZE );
	if ( nPage <= 0 ) {
		return SIRFileResult::FileIoError;
	}
	const uint64_t nAlignment = static_cast<uint64_t>( nPage );
	const uint64_t nAlignedOffset = nOffset - ( nOffset % nAlignment );
	const uint64_t nDelta = nOffset - nAlignedOffset;
	// nDelta + nBytes <= nFileBytes - nAlignedOffset <= INT64_MAX.
	// The size_t overflow guard remains necessary only for 32-bit Linux.
	if constexpr ( sizeof( size_t ) < sizeof( uint64_t ) ) {
		if ( nBytes > SIZE_MAX - nDelta ) {
			return SIRFileResult::FileOutOfRange;
		}
	}
	const uint64_t nMappedBytes = nDelta + nBytes;
	const int nProtection = PROT_READ | ( eMode == SIRFileMapMode::FileMapReadOnly ? 0 : PROT_WRITE );
	const int nMode = eMode == SIRFileMapMode::FileMapReadWrite ? MAP_SHARED : MAP_PRIVATE;
	void *pBase = mmap( nullptr, static_cast<size_t>( nMappedBytes ), nProtection, nMode, rFile.m_hNativeHandle, static_cast<off_t>( nAlignedOffset ) );
	if ( pBase == MAP_FAILED ) {
		return errno == EACCES || errno == EPERM ? SIRFileResult::FileAccessDenied : SIRFileResult::FileIoError;
	}
	m_pBase = pBase;
	m_pData = static_cast<uint8_t *>( pBase ) + nDelta;
	m_nMappedBytes = nMappedBytes;
	m_nViewOffset = nOffset;
	m_nViewBytes = nBytes;
	m_eMode = eMode;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformFileMapping::unmap( void ) noexcept
{
	if ( !isMapped() ) {
		return SIRFileResult::FileOk;
	}
	const int nResult = munmap( m_pBase, static_cast<size_t>( m_nMappedBytes ) );
	if ( nResult != 0 ) {
		return SIRFileResult::FileIoError;
	}
	m_pBase = nullptr;
	m_pData = nullptr;
	m_nMappedBytes = 0;
	m_nViewBytes = 0;
	m_nViewOffset = 0;
	m_eMode = SIRFileMapMode::FileMapReadOnly;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformFileMapping::flush( void ) const noexcept
{
	if ( !isMapped() ) {
		return SIRFileResult::FileClosed;
	}
	if ( m_eMode != SIRFileMapMode::FileMapReadWrite ) {
		return SIRFileResult::FileInvalidArgument;
	}
	return msync( m_pBase, static_cast<size_t>( m_nMappedBytes ), MS_SYNC ) == 0 ? SIRFileResult::FileOk : SIRFileResult::FileIoError;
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

	int nAdvice = 0;
	switch ( eAdvice ) {
	case SIRStorageAdvice::StorageAdviceNormal:
		nAdvice = POSIX_FADV_NORMAL;
		break;
	case SIRStorageAdvice::StorageAdviceSequential:
		nAdvice = POSIX_FADV_SEQUENTIAL;
		break;
	case SIRStorageAdvice::StorageAdviceRandom:
		nAdvice = POSIX_FADV_RANDOM;
		break;
	case SIRStorageAdvice::StorageAdviceWillNeed:
		nAdvice = POSIX_FADV_WILLNEED;
		break;
	default:
		return SIRPlatformStorageResult::PlatformStorageInvalid;
	}

	// posix_fadvise operates on the file descriptor, not the mapping directly
	// We need to get the file descriptor from the platform file
	// Since we don't have direct access to the fd here, we'll use madvise on the mapping
	// madvise works on the virtual address range
	int nMadvice = 0;
	switch ( eAdvice ) {
	case SIRStorageAdvice::StorageAdviceNormal:
		nMadvice = MADV_NORMAL;
		break;
	case SIRStorageAdvice::StorageAdviceSequential:
		nMadvice = MADV_SEQUENTIAL;
		break;
	case SIRStorageAdvice::StorageAdviceRandom:
		nMadvice = MADV_RANDOM;
		break;
	case SIRStorageAdvice::StorageAdviceWillNeed:
		nMadvice = MADV_WILLNEED;
		break;
	default:
		return SIRPlatformStorageResult::PlatformStorageInvalid;
	}

	void *pAdviceBase = static_cast<uint8_t *>( m_pBase ) + nOffset;
	int nResult = madvise( pAdviceBase, static_cast<size_t>( nBytes ), nMadvice );
	if ( nResult != 0 ) {
		if ( errno == EINVAL ) {
			return SIRPlatformStorageResult::PlatformStorageInvalid;
		}
		if ( errno == ENOMEM ) {
			return SIRPlatformStorageResult::PlatformStorageOsError;
		}
		return SIRPlatformStorageResult::PlatformStorageUnsupported;
	}

	return SIRPlatformStorageResult::PlatformStorageOk;
}
