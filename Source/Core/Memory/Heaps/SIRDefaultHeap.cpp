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

#include <Core/Memory/Heaps/SIRGeneralHeap.h>
#include <Core/Memory/Shared/SIRSharedGeneralHeapAdapter.h>
#include <Core/Memory/Storage/SIRStorageTypes.h>

SIRGeneralHeap& getDefaultHeap( void ) noexcept
{
	static SIRGeneralHeap s_Heap;
	return s_Heap;
}

static void *allocateDefault( void *pContext, size_t nBytes, size_t nAlignment ) noexcept
{
	return static_cast<SIRGeneralHeap *>( pContext )->allocAligned( nBytes, nAlignment );
}

static void deallocateDefault( void *pContext, void *pMemory, size_t, size_t ) noexcept
{
	static_cast<SIRGeneralHeap *>( pContext )->free( pMemory );
}

const SIRContainerAllocator *getDefaultAllocator( void ) noexcept
{
	static const SIRContainerAllocator s_Allocator{
		&getDefaultHeap(), allocateDefault, deallocateDefault, static_cast<uint32_t>( SIRMemoryDomain::MemoryDomainCore ), 0
	};
	return &s_Allocator;
}

SIRSharedAllocationCallbacks getSharedAllocationCallbacks( SIRGeneralHeap& rHeap ) noexcept
{
	return SIRSharedGeneralHeapAdapter::getCallbacks( rHeap );
}

SIRSharedAllocationCallbacks getDefaultSharedAllocationCallbacks( void ) noexcept
{
	return getSharedAllocationCallbacks( getDefaultHeap() );
}
