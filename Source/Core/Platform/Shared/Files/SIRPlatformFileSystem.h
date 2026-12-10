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

#ifndef __SIR_PLATFORM_FILE_SYSTEM_H__
#define __SIR_PLATFORM_FILE_SYSTEM_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Files/SIRPlatformFile.h>
#include <Core/Strings/SIRStringView.h>
#include <Core/Containers/Views/SIRSpan.h>
#include <stdint.h>
#include <stddef.h>

enum class SIRFileSystemResult : uint8_t
{
	FilesystemOk = 0,
	FilesystemInvalidArgument = 1,
	FilesystemNotFound = 2,
	FilesystemAlreadyExists = 3,
	FilesystemAccessDenied = 4,
	FilesystemBufferTooSmall = 5,
	FilesystemStopped = 6,
	FilesystemIoError = 7,
	FilesystemInvalidPath = 8,
	FilesystemOutOfCapacity = 9
};

enum class SIRFileSystemEntryType : uint8_t
{
	FilesystemRegularFile = 0,
	FilesystemDirectory = 1,
	FilesystemSymlink = 2,
	FilesystemOther = 3
};

struct SIRFileSystemInfo
{
	uint64_t nSizeBytes;
	uint64_t nModifiedNanoseconds;
	SIRFileSystemEntryType eType;
};
// Save operation results preserve precommit/committed states distinctly
// from generic filesystem query and read outcomes.
enum class SIRPlatformAtomicResult : uint8_t
{
	AtomicSaveOk = 0,
	AtomicSaveInvalidArgument = 1,
	AtomicSaveInvalidPath = 2,
	AtomicSaveTempExists = 3,
	AtomicSaveIoError = 4,
	AtomicSaveReplaceFailed = 5,
	AtomicSaveCommittedNotDurable = 6,
	AtomicSaveConflict = 7,
	AtomicSaveOutOfCapacity = 8
};

// A sibling staging file is exclusively created, synced, then atomically
// published with an optional optimistic comparison of expected prior bytes.
constexpr size_t SIR_FILESYSTEM_MAX_PATH_BYTES = 4096;

struct SIRFileSystemAtomicWriteRequest
{
	const char *pszDestination;
	const char *pszTemporary;
	const char *pBytes;
	size_t nBytes;
	const char *pExpectedBytes = nullptr;
	size_t nExpectedBytes = 0;
};

// Callback runs synchronously. Name points at temporary storage valid only
// during this invocation. Return false to stop enumeration intentionally.
typedef bool ( *sirFileSystemVisitor_t )( const char *pszName, const SIRFileSystemInfo *pInfo, void *pContext ) noexcept;

class SIRPlatformRootDirectory;

struct SIRAtomicFilePaths
{
	const SIRPlatformRootDirectory *pRoot;
	SIRStringView Destination;
	SIRStringView Temporary;
};

class SIRPlatformFileSystem
{
public:
	explicit SIRPlatformFileSystem( void ) = delete;
	explicit SIRPlatformFileSystem( const SIRPlatformFileSystem& ) = delete;
	explicit SIRPlatformFileSystem( SIRPlatformFileSystem&& ) = delete;
	~SIRPlatformFileSystem() = delete;

	SIRPlatformFileSystem& operator=( const SIRPlatformFileSystem& ) = delete;
	SIRPlatformFileSystem& operator=( SIRPlatformFileSystem&& ) = delete;

	[[nodiscard]] static SIRFileResult getFileInfo( const char *pszUtf8Path, SIRFileInfo *pInfo ) noexcept;
	[[nodiscard]] static SIRFileResult removeFile( const char *pszUtf8Path ) noexcept;
	[[nodiscard]] static bool copyNativePath( SIRStringView path, char *pStorage, uint32_t nCapacity ) noexcept;
	[[nodiscard]] static SIRFileResult removeFile( SIRStringView path ) noexcept;
	[[nodiscard]] static SIRFileResult renameFileReplace( SIRStringView source, SIRStringView destination ) noexcept;
	[[nodiscard]] static SIRFileResult renameFileReplace( const char *pszOldPath, const char *pszNewPath ) noexcept;
	[[nodiscard]] static SIRFileSystemResult query( const char *pszPath, SIRFileSystemInfo *pInfo ) noexcept;
	[[nodiscard]] static SIRFileSystemResult createDirectory( const char *pszPath, bool bRecursive ) noexcept;
	[[nodiscard]] static SIRFileSystemResult removeDirectory( const char *pszPath ) noexcept;
	[[nodiscard]] static SIRFileSystemResult renameReplace( const char *pszOldPath, const char *pszNewPath ) noexcept;
	[[nodiscard]] static SIRFileSystemResult enumerate( const char *pszDirectory, sirFileSystemVisitor_t pVisitor, void *pContext ) noexcept;
	[[nodiscard]] static SIRFileSystemResult readFile( const char *pszPath, char *pszOutput, size_t nCapacity, size_t *pOutBytes ) noexcept;
	[[nodiscard]] static SIRPlatformAtomicResult writeAtomically( const SIRFileSystemAtomicWriteRequest& request ) noexcept;
	[[nodiscard]] static SIRPlatformAtomicResult writeAtomically(
		SIRStringView destination,
		SIRStringView temporary,
		SIRSpan<const uint8_t> bytes,
		SIRSpan<const uint8_t> expected
	) noexcept;

private:
	friend class SIRPlatformRootDirectory;
	static SIRPlatformAtomicResult writeAtomicTransaction(
		const SIRAtomicFilePaths& rPaths,
		SIRSpan<const uint8_t> bytes,
		SIRSpan<const uint8_t> expected
	) noexcept;
	static SIRPlatformAtomicResult checkAtomicExpected( const SIRAtomicFilePaths& rPaths, SIRSpan<const uint8_t> expected ) noexcept;
	static SIRPlatformAtomicResult probeAtomicNative( SIRStringView path ) noexcept;
	static SIRPlatformAtomicResult openAtomicNative( SIRStringView path, bool bStage, SIRPlatformFile *pFile ) noexcept;
	static bool prepareAtomicNative( SIRStringView path, SIRPlatformFile& staged ) noexcept;
	static bool syncAtomicNative( SIRStringView path ) noexcept;
	static const char *lastSeparator( const char *pszPath ) noexcept;
	static bool validPaths( const char *pszDestination, const char *pszTemporary ) noexcept;
	[[nodiscard]] static SIRFileSystemResult readFilePlatform( const char *pszPath, char *pszOutput, size_t nCapacity, size_t *pOutBytes ) noexcept;
};

#endif // __SIR_PLATFORM_FILE_SYSTEM_H__
