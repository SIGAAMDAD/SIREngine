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

#ifndef __SIR_VFSFILE_H__
#define __SIR_VFSFILE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Files/SIRPlatformFile.h>
#include <Core/Platform/Shared/Files/SIRPlatformFileMapping.h>
#include <Core/Base/SIRStringView.h>
#include <Core/VFS/SIRVFSPath.h>
#include <Core/Base/SIRSpan.h>

// File metadata exposed through SIRVirtualFileSystem::query and source
// query. Mirrors the platform file info shape for logical VFS entries.
struct SIRVFSFileInfo
{
	uint64_t nSizeBytes;
	uint64_t nModifiedNanoseconds;
	bool bRegularFile;
	bool bDirectory;
	// True when this entry is a symbolic link in the selected source.
	bool bSymlink = false;
};

// Non-authorizing metadata for a logical link target. Resolved open and
// enumeration remain Unsupported until receipts pin target identity and have
// an explicit release lifecycle. The source lifetime field distinguishes
// directory-source instances that share a mount slot and generation.
struct SIRVFSLinkResolution final
{
	SIRVFSPath LogicalPath;
	SIRVFSPath ResolvedPath;
	uint32_t nSourceSlot = 0;
	uint32_t nSourceGeneration = 0;
	uint64_t nSourceLifetimeId = 0;
	uint64_t nTargetDevice = 0;
	uint64_t nTargetFileId = 0;
	bool bDirectory = false;
	bool bValid = false;
};

// Synchronous enumeration visitor. Name points at temporary storage valid
// only during this invocation. Return false to stop enumeration.
typedef bool ( *sirVFSVisitor_t )( SIRStringView name, const SIRVFSFileInfo *pInfo, void *pContext ) noexcept;

// Rooted logical atomic save request.
// Destination and temporary are sibling paths in the
// same directory. Expected bytes may be null for unconditional overwrite.
struct SIRVFSAtomicWriteRequest
{
	SIRVFSPath Destination;
	SIRVFSPath Temporary;
	SIRSpan<const uint8_t> Bytes{};
	SIRSpan<const uint8_t> ExpectedBytes{};
};

// Abstract logical file interface. All VFS consumers hold SIRVFSFile
// borrowed pointers returned by the VFS. Release them through VFS close();
// concrete backends are SIRVFSNativeFile (native) and
// SIRVFSPackFile (archive entry). Writes on pack entries are always
// AccessDenied regardless of build configuration.
class SIRVFSFile
{
public:
	[[nodiscard]] virtual bool isOpen( void ) const noexcept = 0;

	// Only backends able to expose an authenticated, immutable logical range
	// implement mapping. No silent read-and-copy fallback for streaming assets.
	[[nodiscard]] virtual SIRFileResult mapReadOnly( uint64_t, uint64_t, SIRPlatformFileMapping& ) const noexcept
	{
		return SIRFileResult::FileAccessDenied;
	}

	// Get native platform file handle for async I/O (returns null for non-native files)
	virtual void *getNativeHandle( void ) noexcept
	{
		return nullptr;
	}

	virtual const void *getNativeHandle( void ) const noexcept
	{
		return nullptr;
	}

	[[nodiscard]] virtual SIRFileResult read( void *pDestination, uint64_t nBytes, uint64_t *pTransferred ) noexcept = 0;
	[[nodiscard]] virtual SIRFileResult readAt( uint64_t nOffset, void *pDestination, uint64_t nBytes, uint64_t *pTransferred ) const noexcept = 0;
	[[nodiscard]] virtual SIRFileResult write( const void *pSource, uint64_t nBytes, uint64_t *pTransferred ) noexcept = 0;
	[[nodiscard]] virtual SIRFileResult writeAt( uint64_t nOffset, const void *pSource, uint64_t nBytes, uint64_t *pTransferred ) noexcept = 0;
	[[nodiscard]] virtual SIRFileResult seek( int64_t nOffset, SIRFileSeekOrigin eOrigin, uint64_t *pPosition ) noexcept = 0;
	[[nodiscard]] virtual SIRFileResult tell( uint64_t *pPosition ) const noexcept = 0;
	[[nodiscard]] virtual SIRFileResult getSize( uint64_t *pBytes ) const noexcept = 0;
	[[nodiscard]] virtual SIRFileResult flush( void ) noexcept = 0;
	[[nodiscard]] virtual SIRFileResult truncate( uint64_t nBytes ) noexcept = 0;

protected:
	friend class SIRVirtualFileSystem;
	SIRVFSFile( void ) noexcept = default;
	virtual ~SIRVFSFile( void ) noexcept = default;

private:
};

#endif // __SIR_VFSFILE_H__
