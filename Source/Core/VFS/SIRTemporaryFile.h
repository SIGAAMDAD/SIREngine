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

#ifndef __SIR_TEMPORARYFILE_H__
#define __SIR_TEMPORARYFILE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/VFS/SIRVirtualFileSystem.h>

// One owner for both session scratch files and sibling staging files.
// The borrowed file must not be closed directly. VFS must outlive this owner.
class SIRTemporaryFile final
{
public:
	SIRTemporaryFile( void ) noexcept = default;
	SIRTemporaryFile( const SIRTemporaryFile& ) = delete;
	SIRTemporaryFile& operator=( const SIRTemporaryFile& ) = delete;
	SIRTemporaryFile( SIRTemporaryFile&& rOther ) noexcept;
	~SIRTemporaryFile( void ) noexcept;

	[[nodiscard]] SIRVFSResult createTemporary( SIRVirtualFileSystem& rVFS, SIRStringView prefix ) noexcept;
	[[nodiscard]] SIRVFSResult createSiblingStage( SIRVirtualFileSystem& rVFS, const SIRVFSPath& rDestination ) noexcept;

	[[nodiscard]] SIRVFSFile *getFile( void ) const noexcept
	{
		return m_pFile;
	}

	[[nodiscard]] const SIRVFSPath& getPath( void ) const noexcept
	{
		return m_Path;
	}

	[[nodiscard]] SIRVFSResult commit( void ) noexcept;
	[[nodiscard]] SIRVFSResult discard( void ) noexcept;

private:
	[[nodiscard]] SIRVFSResult create( SIRVirtualFileSystem& rVFS,
		const SIRVFSPath& rDirectory,
		SIRStringView prefix,
		const SIRVFSPath *pDestination = nullptr ) noexcept;
	SIRVirtualFileSystem *m_pVFS = nullptr;
	SIRVFSFile *m_pFile = nullptr;
	SIRVFSPath m_Path;
	SIRVFSPath m_Destination;
};

#endif // __SIR_TEMPORARYFILE_H__
