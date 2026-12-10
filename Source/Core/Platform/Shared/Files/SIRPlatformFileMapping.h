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

#ifndef __SIR_PLATFORM_FILE_MAPPING_H__
#define __SIR_PLATFORM_FILE_MAPPING_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#if SIR_PLATFORM_WIN32
#elif !PlatformLinux
#error "SIRPlatformFileMapping currently supports Windows and Linux only"
#endif

#include <Core/Platform/Shared/Files/SIRPlatformFile.h>
#include <Core/Platform/Shared/Files/SIRPlatformStorageQuery.h>

enum class SIRFileMapMode : uint8_t
{
	FileMapReadOnly = 0,
	FileMapReadWrite = 1,
	FileMapCopyOnWrite = 2
};

// A single OS mapping. No buffer copies or internal heap allocations.
// Source file must remain open while map() runs, but may close afterward.
// The file must not be truncated while any mapping accesses its pages.
// Requested offsets are arbitrary; the OS view is aligned internally.
// nBytes == 0 maps the remainder of the current file; empty views are rejected.
// A read-write map changes the file; copy-on-write changes remain private.
// Reclamation is by unmap() or destruction, never through the GRDG allocator.
class SIRPlatformFileMapping final
{
public:
	explicit SIRPlatformFileMapping( void ) noexcept;
	explicit SIRPlatformFileMapping( const SIRPlatformFileMapping& ) = delete;
	explicit SIRPlatformFileMapping( SIRPlatformFileMapping&& other ) noexcept;
	~SIRPlatformFileMapping() noexcept;

	SIRPlatformFileMapping& operator=( const SIRPlatformFileMapping& ) = delete;
	SIRPlatformFileMapping& operator=( SIRPlatformFileMapping&& ) = delete;

	[[nodiscard]] SIRFileResult map( const SIRPlatformFile& rFile, uint64_t nOffset, uint64_t nBytes, SIRFileMapMode eMode ) noexcept;
	[[nodiscard]] SIRFileResult unmap( void ) noexcept;
	[[nodiscard]] SIRFileResult flush( void ) const noexcept;
	[[nodiscard]] SIRPlatformStorageResult advise( uint64_t nOffset, uint64_t nBytes, SIRStorageAdvice eAdvice ) const noexcept;
	bool isMapped( void ) const noexcept;
	const uint8_t *getData( void ) const noexcept;
	uint8_t *getWritableData( void ) noexcept;
	uint64_t getSize( void ) const noexcept;
	uint64_t getOffset( void ) const noexcept;

private:
	void *m_pBase;
	uint8_t *m_pData;
	uint64_t m_nMappedBytes;
	uint64_t m_nViewOffset;
	uint64_t m_nViewBytes;
#if SIR_PLATFORM_WIN32
	HANDLE m_hNativeMapping;
#endif
	SIRFileMapMode m_eMode;
};

#endif // __SIR_PLATFORM_FILE_MAPPING_H__
