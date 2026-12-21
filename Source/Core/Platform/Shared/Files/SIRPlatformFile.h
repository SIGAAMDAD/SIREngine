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

#ifndef __SIR_PLATFORMFILE_H__
#define __SIR_PLATFORMFILE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#if SIR_PLATFORM_WIN32
#elif !PlatformLinux
#error "SIRPlatformFile currently supports Windows and Linux only"
#endif

#include <Core/Base/SIRStringView.h>

enum class SIRFileResult : uint8_t
{
	FileOk = 0,
	FileEndOfFile = 1,
	FileClosed = 2,
	FileInvalidArgument = 3,
	FileOutOfRange = 4,
	FileNotFound = 5,
	FileAlreadyExists = 6,
	FileAccessDenied = 7,
	FileNoSpace = 8,
	FileIoError = 9,
	FileUnsupported = 10
};

enum class SIRFileOpenFlag : uint32_t
{
	FileOpenRead = 1u << 0,
	FileOpenWrite = 1u << 1,
	FileOpenCreate = 1u << 2,
	FileOpenTruncate = 1u << 3,
	FileOpenAppend = 1u << 4,
	FileOpenExclusive = 1u << 5,
	FileOpenSequential = 1u << 6,
	FileOpenRandom = 1u << 7
};

constexpr SIRFileOpenFlag operator|( SIRFileOpenFlag lhs, SIRFileOpenFlag rhs ) noexcept
{
	return static_cast<SIRFileOpenFlag>( static_cast<uint32_t>( lhs ) | static_cast<uint32_t>( rhs ) );
}

enum class SIRFileSeekOrigin : uint8_t
{
	FileSeekBegin = 0,
	FileSeekCurrent = 1,
	FileSeekEnd = 2
};

struct SIRFileInfo
{
	uint64_t nSizeBytes;
	uint64_t nModifiedUnixNanoseconds;
	bool bRegularFile;
	bool bDirectory;
	// True when metadata describes a link itself (never its target).
	bool bSymlink = false;
};

// Unbuffered replacement for stdio file operations. UTF-8 paths on all targets.
// Ownership: one object, one OS handle, no internal payload allocations.
// A sequential cursor is local to this object. Only positional readAt/writeAt
// may run concurrently on a stable file; cursor ops and close require exclusion.
// A read reports FileEndOfFile and the transferred count on short input.
// Append writes use the OS atomic-append mode; writeAt is rejected in that mode.
class SIRPlatformFile final
{
public:
	explicit SIRPlatformFile( void ) noexcept;
	explicit SIRPlatformFile( const SIRPlatformFile& ) = delete;
	explicit SIRPlatformFile( SIRPlatformFile&& other ) noexcept;
	~SIRPlatformFile() noexcept;

	SIRPlatformFile& operator=( const SIRPlatformFile& ) = delete;
	SIRPlatformFile& operator=( SIRPlatformFile&& ) = delete;

	[[nodiscard]] SIRFileResult open( const char *pszUtf8Path, uint32_t nFlags ) noexcept;
	[[nodiscard]] SIRFileResult open( SIRStringView path, uint32_t nFlags ) noexcept;
	[[nodiscard]] SIRFileResult close( void ) noexcept;
	[[nodiscard]] bool isOpen( void ) const noexcept;
	[[nodiscard]] SIRFileResult read( void *pDestination, uint64_t nBytes, uint64_t *pTransferred ) noexcept;
	[[nodiscard]] SIRFileResult write( const void *pSource, uint64_t nBytes, uint64_t *pTransferred ) noexcept;
	[[nodiscard]] SIRFileResult readAt( uint64_t nOffset, void *pDestination, uint64_t nBytes, uint64_t *pTransferred ) const noexcept;
	[[nodiscard]] SIRFileResult writeAt( uint64_t nOffset, const void *pSource, uint64_t nBytes, uint64_t *pTransferred ) const noexcept;
	[[nodiscard]] SIRFileResult seek( int64_t nOffset, SIRFileSeekOrigin eOrigin, uint64_t *pPosition ) noexcept;
	[[nodiscard]] SIRFileResult tell( uint64_t *pPosition ) const noexcept;
	[[nodiscard]] SIRFileResult getSize( uint64_t *pBytes ) const noexcept;
	[[nodiscard]] SIRFileResult flush( void ) const noexcept;
	[[nodiscard]] SIRFileResult truncate( uint64_t nBytes ) noexcept;

#if SIR_PLATFORM_WIN32
	static SIRFileResult nativeError( DWORD nError, bool bRoot = false ) noexcept;
	static bool convertPath( const char *pszPath, wchar_t *pOutput, int nCapacity ) noexcept;
	static uint64_t unixNanoseconds( uint64_t nTicks ) noexcept;
#elif PlatformLinux
	static SIRFileResult nativeError( int nError, bool bRoot = false ) noexcept;
#endif

public:
	// Get native handle for async I/O operations
#if SIR_PLATFORM_WIN32
	HANDLE getNativeHandle( void ) const noexcept
	{
		return m_hNativeHandle;
	}
#elif PlatformLinux
	int getNativeHandle( void ) const noexcept
	{
		return m_hNativeHandle;
	}
#endif

private:
	friend class SIRFileLock;
	friend class SIRPlatformFileMapping;
	friend class SIRPlatformRootDirectory;
	friend class SIRPlatformFileSystem;

	static bool validFlags( uint32_t nFlags ) noexcept;
#if SIR_PLATFORM_WIN32
	HANDLE m_hNativeHandle;
#elif PlatformLinux
	int m_hNativeHandle;
#endif
	uint64_t m_nCursor;
	uint32_t m_nFlags;
};

#endif // __SIR_PLATFORMFILE_H__
