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

#ifndef __SIR_VFSNATIVEFILE_H__
#define __SIR_VFSNATIVEFILE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/VFS/Files/SIRVFSFile.h>
#include <Core/VFS/Mounts/SIRVFSMountTable.h>

// Wraps a native SIRPlatformFile and exposes only the granted operations.
// One object, one OS handle, no internal payload allocations.
class SIRVFSNativeFile final : public SIRVFSFile
{
public:
	SIRVFSNativeFile( void ) noexcept;
	SIRVFSNativeFile( const SIRVFSNativeFile& ) = delete;
	SIRVFSNativeFile& operator=( const SIRVFSNativeFile& ) = delete;
	~SIRVFSNativeFile( void ) noexcept override;

	[[nodiscard]] bool isOpen( void ) const noexcept override;
	[[nodiscard]] SIRFileResult mapReadOnly( uint64_t nOffset, uint64_t nBytes, SIRPlatformFileMapping& rMapping ) const noexcept override;

	[[nodiscard]] SIRFileResult open( SIRStringView path, uint32_t nFlags, uint32_t nGrantedOps ) noexcept;
	[[nodiscard]] SIRFileResult adopt( SIRPlatformFile&& pFile, uint32_t nGrantedOps ) noexcept;
	[[nodiscard]] SIRFileResult close( void ) noexcept;

	[[nodiscard]] SIRFileResult read( void *pDestination, uint64_t nBytes, uint64_t *pTransferred ) noexcept override;
	[[nodiscard]] SIRFileResult readAt( uint64_t nOffset, void *pDestination, uint64_t nBytes, uint64_t *pTransferred ) const noexcept override;
	[[nodiscard]] SIRFileResult write( const void *pSource, uint64_t nBytes, uint64_t *pTransferred ) noexcept override;
	[[nodiscard]] SIRFileResult writeAt( uint64_t nOffset, const void *pSource, uint64_t nBytes, uint64_t *pTransferred ) noexcept override;
	[[nodiscard]] SIRFileResult seek( int64_t nOffset, SIRFileSeekOrigin eOrigin, uint64_t *pPosition ) noexcept override;
	[[nodiscard]] SIRFileResult tell( uint64_t *pPosition ) const noexcept override;
	[[nodiscard]] SIRFileResult getSize( uint64_t *pBytes ) const noexcept override;
	[[nodiscard]] SIRFileResult flush( void ) noexcept override;
	[[nodiscard]] SIRFileResult truncate( uint64_t nBytes ) noexcept override;

	SIRPlatformFile& getPlatformFile( void ) noexcept
	{
		return m_File;
	}

	const SIRPlatformFile& getPlatformFile( void ) const noexcept
	{
		return m_File;
	}

	void *getNativeHandle( void ) noexcept override
	{
		return &m_File;
	}

	const void *getNativeHandle( void ) const noexcept override
	{
		return &m_File;
	}

private:
	SIRPlatformFile m_File;
	uint32_t m_nGrantedOps;
	bool m_bOpen;
};

#endif // __SIR_VFSNATIVEFILE_H__
