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

#ifndef __SIR_PROJECT_PATHS_H__
#define __SIR_PROJECT_PATHS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/Platform/Shared/Files/SIRPlatformRootDirectory.h>
#include <Core/Platform/Shared/Files/SIRFileLock.h>
#include <Core/Strings/SIRFixedString.h>

// Bootstrap supplies absolute, trusted existing native directories. The editor
// uses project/.sir for generated data; the runtime uses User, Cache and Temp.
// No directory outside the supplied roots is created or recursively removed.
struct SIRProjectPathsConfig
{
	SIRStringView Project;
	SIRStringView User;
	SIRStringView Cache;
	SIRStringView Temp;
	uint64_t nFirstSourceId;
};

class SIRProjectPaths final
{
public:
	SIRProjectPaths( void ) noexcept = default;
	SIRProjectPaths( const SIRProjectPaths& ) = delete;
	SIRProjectPaths& operator=( const SIRProjectPaths& ) = delete;
	~SIRProjectPaths( void ) noexcept;

	[[nodiscard]] SIRVFSResult initialize( SIRVirtualFileSystem& rVFS, const SIRProjectPathsConfig& rConfig ) noexcept;
	[[nodiscard]] SIRVFSResult shutdown( void ) noexcept;
	[[nodiscard]] SIRVFSPathResult getRoot( SIRStringView name, SIRVFSPath& rPath ) const noexcept;

private:
	[[nodiscard]] SIRVFSResult mount( SIRStringView name, const SIRPlatformRootDirectory& rRoot, SIRStringView relative, uint64_t nId ) noexcept;
	SIRVirtualFileSystem *m_pVFS = nullptr;
	SIRPlatformRootDirectory m_TempParent;
	SIRFileLock m_SessionLock;
	SIRFixedString<64> m_Session;
	SIRVFSMountHandle m_szMounts[7]{};
	SIRFixedString<SIR_VFS_MAX_NAMESPACE_BYTES> m_szNames[7];
	uint32_t m_nMounts = 0;
};

#endif // __SIR_PROJECT_PATHS_H__
