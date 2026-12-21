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

#ifndef __SIR_STORAGETYPES_H__
#define __SIR_STORAGETYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

struct SIRContainerAllocatorCapabilities;

struct SIRContainerAllocator
{
	void *pContext;
	void *( *pfnAllocate )( void *pContext, size_t nBytes, size_t nAlignment );
	void ( *pfnDeallocate )( void *pContext, void *pMemory, size_t nBytes, size_t nAlignment );
	uint32_t nDomainId;
	uint32_t nOwnerTag;
	const SIRContainerAllocatorCapabilities *pCapabilities = nullptr;
};

// Process-wide general heap descriptor. Allocation requires heap initialization.
const SIRContainerAllocator *getDefaultAllocator( void ) noexcept;

// Optional allocator extension referenced by the caller-owned descriptor.
// The extension and its callback context must outlive the descriptor and its users.
// Successful expansion preserves the address and contents of the allocation.
struct SIRContainerAllocatorCapabilities
{
	void *pContext;
	bool ( *pfnTryExpandInPlace )( void *pContext, void *pMemory, size_t nOldBytes, size_t nRequestedBytes, size_t nAlignment, size_t *pActualBytes ) noexcept;
	bool ( *pfnGetUsableSize )( void *pContext, const void *pMemory, size_t nRequestedBytes, size_t nAlignment, size_t *pActualBytes ) noexcept;
};

struct SIRContainerFootprint
{
	uint64_t nInlineBytes;
	uint64_t nLiveDomainBytes;
	uint64_t nRetainedDomainBytes;
	uint64_t nExternalBorrowedBytes;
	uint64_t nLogicalPayloadBytes;
};

#endif // __SIR_STORAGETYPES_H__
