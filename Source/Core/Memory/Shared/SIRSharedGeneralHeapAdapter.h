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

#ifndef __SIR_SHAREDGENERALHEAPADAPTER_H__
#define __SIR_SHAREDGENERALHEAPADAPTER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Pointers/SIRSharedPtr.h>
#include <Core/Memory/Heaps/SIRGeneralHeap.h>

// The heap must remain initialized until the last weak control-block owner
// releases its claim. SIRHeap allocation failure returns an empty shared pointer.
class SIRSharedGeneralHeapAdapter
{
public:
	SIRSharedGeneralHeapAdapter( void ) = delete;

	static SIRSharedAllocationCallbacks getCallbacks( SIRGeneralHeap& rHeap ) noexcept
	{
		return SIRSharedAllocationCallbacks{ &rHeap, allocate, deallocate };
	}

private:
	static void *allocate( void *pContext, size_t nBytes, size_t nAlignment ) noexcept
	{
		return static_cast<SIRGeneralHeap *>( pContext )->allocAligned( nBytes, nAlignment );
	}

	static void deallocate( void *pContext, void *pMemory ) noexcept
	{
		sirPointerDeallocate( *static_cast<SIRGeneralHeap *>( pContext ), pMemory );
	}
};

#endif // __SIR_SHAREDGENERALHEAPADAPTER_H__
