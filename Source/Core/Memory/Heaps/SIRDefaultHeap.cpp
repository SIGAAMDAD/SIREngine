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
#include <Core/Memory/Pointers/SIRPointerHeap.h>
#include <Core/Memory/SIRMemorySegment.h>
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
		&getDefaultHeap(), allocateDefault, deallocateDefault, static_cast<uint32_t>( SIRMemoryDomain::MemoryDomainCore ), 0 };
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

void *sirPointerAllocate( SIRGeneralHeap& rHeap, size_t nBytes, size_t nAlignment ) noexcept
{
	return rHeap.allocAligned( nBytes, nAlignment );
}

void sirPointerDeallocate( SIRGeneralHeap& rHeap, void *pMemory ) noexcept
{
	// A failed release is an ownership violation, never a silent leak.
	if ( !rHeap.tryFree( pMemory ) ) {
		SIR_CHECK( false && "Smart pointer: allocation owner rejected release" );
	}
}

bool sirPointerSameBudget( const SIRGeneralHeap& rHeap, const SIRMemorySegment *pSegment ) noexcept
{
	const SIRMemorySegment *pBacking = rHeap.getBudgetSegment();
	if ( pBacking == nullptr || pSegment == nullptr ) {
		return false;
	}
	return pBacking->getManager() == pSegment->getManager() && pBacking->getDomain() == pSegment->getDomain();
}

bool sirPointerSameBudget( const SIRGeneralHeap& rFirst, const SIRGeneralHeap& rSecond ) noexcept
{
	return sirPointerSameBudget( rFirst, rSecond.getBudgetSegment() );
}
