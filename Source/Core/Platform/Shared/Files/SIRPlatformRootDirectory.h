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

#ifndef __SIR_PLATFORMROOTDIRECTORY_H__
#define __SIR_PLATFORMROOTDIRECTORY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#if SIR_PLATFORM_WIN32
#elif !PlatformLinux
#error "SIRPlatformRootDirectory currently supports Windows and Linux only"
#endif

#include <Core/Platform/Shared/Files/SIRPlatformFileSystem.h>

constexpr uint32_t SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES = 1024;

// The root is a trusted, pre-authorized directory opened once. Relative
// components are opened by OS handles, never by recombining absolute paths.
// Roots and returned files are separately owned; each must be synchronized
// against concurrent close by its owner.
typedef bool ( *sirRootVisitor_t )( SIRStringView name, const SIRFileInfo *pInfo, void *pContext ) noexcept;

class SIRPlatformRootDirectory final
{
public:
	explicit SIRPlatformRootDirectory( void ) noexcept;
	explicit SIRPlatformRootDirectory( const SIRPlatformRootDirectory& ) = delete;
	explicit SIRPlatformRootDirectory( SIRPlatformRootDirectory&& other ) noexcept;
	~SIRPlatformRootDirectory() noexcept;

	SIRPlatformRootDirectory& operator=( const SIRPlatformRootDirectory& ) = delete;
	SIRPlatformRootDirectory& operator=( SIRPlatformRootDirectory&& ) = delete;

	bool isOpen( void ) const noexcept;

	[[nodiscard]] SIRFileResult openRoot( const char *pszRootPath ) noexcept;
	[[nodiscard]] SIRFileResult openRoot( SIRStringView path ) noexcept;
	[[nodiscard]] SIRFileResult openRead( const char *pszRelativePath, SIRPlatformFile *pFile ) const noexcept;
	[[nodiscard]] SIRFileResult openRead( SIRStringView path, SIRPlatformFile *pFile ) const noexcept;
	[[nodiscard]] SIRFileResult openFile( SIRStringView path, SIRFileOpenFlag eFlags, SIRPlatformFile *pFile ) const noexcept;
	[[nodiscard]] SIRFileResult query( SIRStringView path, SIRFileInfo *pInfo ) const noexcept;
	// Linux follows relative links only, with a 32-link bound. Absolute targets
	// and Windows reparse traversal return FileUnsupported.
	[[nodiscard]] SIRFileResult resolveRead(
		SIRStringView logicalPath,
		bool bHideProjectPrivate,
		char *pszResolvedPath,
		uint32_t nResolvedCapacity,
		uint32_t *pnResolvedBytes,
		uint64_t *pnDevice,
		uint64_t *pnFileId,
		bool *pbDirectory,
		bool *pbEncounteredLink,
		bool bHideOwnerLock = false
	) const noexcept;
	[[nodiscard]] SIRFileResult openReadResolved(
		SIRStringView logicalPath,
		SIRStringView expectedTargetPath,
		bool bHideProjectPrivate,
		uint64_t nDevice,
		uint64_t nFileId,
		SIRPlatformFile *pFile,
		bool bHideOwnerLock = false
	) const noexcept;
	[[nodiscard]] SIRFileResult enumerateResolved(
		SIRStringView logicalPath,
		SIRStringView expectedTargetPath,
		bool bHideProjectPrivate,
		uint64_t nDevice,
		uint64_t nFileId,
		sirRootVisitor_t pVisitor,
		void *pContext,
		bool bHideOwnerLock = false
	) const noexcept;
	[[nodiscard]] SIRFileResult enumerate( SIRStringView path, sirRootVisitor_t pVisitor, void *pContext ) const noexcept;
	[[nodiscard]] SIRFileResult createDirectory( SIRStringView path, bool bRecursive ) const noexcept;
	[[nodiscard]] SIRFileResult remove( SIRStringView path ) const noexcept;
	[[nodiscard]] SIRFileResult removeLink( SIRStringView path ) const noexcept;
	// Creates a relative link to an existing non-link entry on Linux. Windows
	// returns FileUnsupported until reparse targets can be verified safely.
	[[nodiscard]] SIRFileResult createLink( SIRStringView linkPath, SIRStringView targetPath ) const noexcept;
	[[nodiscard]] SIRFileResult rename( SIRStringView source, SIRStringView destination ) const noexcept;
	[[nodiscard]] SIRPlatformAtomicResult publishStaged( SIRStringView source, SIRStringView destination ) const noexcept;
	[[nodiscard]] SIRPlatformAtomicResult writeAtomically(
		SIRStringView destination,
		SIRStringView temporary,
		SIRSpan<const uint8_t> bytes,
		SIRSpan<const uint8_t> expected
	) const noexcept;
	[[nodiscard]] SIRFileResult openDirectory( SIRStringView path, bool bCreate, SIRPlatformRootDirectory *pDirectory ) const noexcept;
	[[nodiscard]] SIRFileResult close( void ) noexcept;

private:
	friend class SIRPlatformFileSystem;
	static bool validRelative( SIRStringView path ) noexcept;
	[[nodiscard]] SIRFileResult openParent( SIRStringView path, SIRPlatformRootDirectory *pParent, SIRStringView *pLeaf ) const noexcept;
	[[nodiscard]] bool prepareReplacement( SIRStringView leaf, SIRPlatformFile& staged ) const noexcept;
	[[nodiscard]] bool syncDirectory() const noexcept;

#if SIR_PLATFORM_WIN32
	HANDLE m_hNativeDirectory;
#elif PlatformLinux
	int m_hNativeDirectory;
#endif
};

#endif // __SIR_PLATFORMROOTDIRECTORY_H__
