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

#ifndef __SIR_VFS_PACK_FILE_H__
#define __SIR_VFS_PACK_FILE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/VFS/Files/SIRVFSFile.h>
#include <Streaming/Pack/SIRPack.h>

// Presents one logical archive entry as a file. Delegates entry access to
// SIRPack and cannot expose neighboring entries. Pack entries are read-only
// through this handle in both runtime and editor builds.
class SIRVFSPackFile final : public SIRVFSFile
{
public:
	SIRVFSPackFile( void ) noexcept;
	SIRVFSPackFile( const SIRVFSPackFile& ) = delete;
	SIRVFSPackFile& operator=( const SIRVFSPackFile& ) = delete;
	~SIRVFSPackFile( void ) noexcept override;

	[[nodiscard]] bool isOpen( void ) const noexcept override;

	// Bind one validated entry to this file. The pack must remain open for
	// the lifetime of this file.
	[[nodiscard]] SIRFileResult bind( const SIRPack *pPack, const SIRPackResource& rResource, const SIRPackChunkSource& rSource ) noexcept;

	[[nodiscard]] SIRFileResult read( void *pDestination, uint64_t nBytes, uint64_t *pTransferred ) noexcept override;
	[[nodiscard]] SIRFileResult readAt( uint64_t nOffset, void *pDestination, uint64_t nBytes, uint64_t *pTransferred ) const noexcept override;
	[[nodiscard]] SIRFileResult write( const void *pSource, uint64_t nBytes, uint64_t *pTransferred ) noexcept override;
	[[nodiscard]] SIRFileResult writeAt( uint64_t nOffset, const void *pSource, uint64_t nBytes, uint64_t *pTransferred ) noexcept override;
	[[nodiscard]] SIRFileResult seek( int64_t nOffset, SIRFileSeekOrigin eOrigin, uint64_t *pPosition ) noexcept override;
	[[nodiscard]] SIRFileResult tell( uint64_t *pPosition ) const noexcept override;
	[[nodiscard]] SIRFileResult getSize( uint64_t *pBytes ) const noexcept override;
	[[nodiscard]] SIRFileResult flush( void ) noexcept override;
	[[nodiscard]] SIRFileResult truncate( uint64_t nBytes ) noexcept override;

private:
	SIRFileResult readShard( uint64_t nOffset, void *pDestination, uint64_t nBytes, uint64_t *pTransferred ) const noexcept;

	const SIRPack *m_pPack;
	SIRPackResource m_Resource;
	SIRPackChunkSource m_Source;
	uint64_t m_nCursor;
	bool m_bOpen;
};

#endif // __SIR_VFS_PACK_FILE_H__
