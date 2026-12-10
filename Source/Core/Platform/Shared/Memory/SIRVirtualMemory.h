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

#ifndef __SIR_VIRTUAL_MEMORY_H__
#define __SIR_VIRTUAL_MEMORY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <stddef.h>
#include <stdint.h>

enum class SIRMemoryProtection : uint8_t
{
	MemoryNoAccess = 0,
	MemoryReadOnly = 1,
	MemoryReadWrite = 2,
	MemoryReadExecute = 3
};

// OS page allocator. SIRReservation ownership and byte accounting belong to the memory manager.
class SIRVirtualMemory
{
public:
	explicit SIRVirtualMemory( void ) = delete;
	explicit SIRVirtualMemory( const SIRVirtualMemory& ) = delete;
	explicit SIRVirtualMemory( SIRVirtualMemory&& ) = delete;
	~SIRVirtualMemory() = delete;

	SIRVirtualMemory& operator=( const SIRVirtualMemory& ) = delete;
	SIRVirtualMemory& operator=( SIRVirtualMemory&& ) = delete;

	static size_t getPageSize( void ) noexcept;
	static size_t getAllocationGranularity( void ) noexcept;
	static void *reserve( size_t nBytes ) noexcept;
	static bool commit( void *pAddress, size_t nBytes ) noexcept;
	// Optional advisory transparent huge pages; never changes commit accounting.
	static bool adviseHugePages( void *pAddress, size_t nBytes ) noexcept;
	static bool decommit( void *pAddress, size_t nBytes ) noexcept;
	static bool release( void *pAddress, size_t nBytes ) noexcept;
	static bool protect( void *pAddress, size_t nBytes, SIRMemoryProtection eProtection ) noexcept;
	static void *allocatePages( size_t nBytes ) noexcept;
	static bool freePages( void *pAddress, size_t nBytes ) noexcept;
};

#endif // __SIR_VIRTUAL_MEMORY_H__
