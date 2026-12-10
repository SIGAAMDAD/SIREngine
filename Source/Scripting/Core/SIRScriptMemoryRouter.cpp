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

#include <Scripting/Core/SIRScriptMemoryRouter.h>
#include <Core/Memory/SIRAllocationRouter.h>

SIRScriptPayloadAllocatorAPI SIRScriptMemoryRouter::makeAPI( SIRAllocationRouter *pRouter, uint32_t nMaximumBytes, uint32_t nMaximumAlignment ) noexcept
{
	if ( pRouter == nullptr ) {
		return {};
	}
	return { SIR_SCRIPT_PAYLOAD_ALLOCATOR_ABI_REVISION, pRouter, nMaximumBytes, nMaximumAlignment, allocate, release };
}

SIRScriptResult SIRScriptMemoryRouter::allocate( void *pContext, uint32_t nBytes, uint32_t nAlignment, SIRScriptPayloadAllocation *pAllocation ) noexcept
{
	if ( pContext == nullptr || pAllocation == nullptr || nBytes == 0 ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	*pAllocation = {};
	SIRAllocationRouter *pRouter = static_cast<SIRAllocationRouter *>( pContext );
	SIRRoutedAllocation allocation{};
	if ( !pRouter->alloc( nBytes, nAlignment, &allocation, SIRAllocationLifetime::LifetimeArbitrary ) ) {
		return SIRScriptResult::ScriptCapacityExceeded;
	}
	// Preserve the routed backing and exact requested size without a second
	// metadata allocation. Both values are 32 bits in SIRRoutedAllocation.
	pAllocation->pData = allocation.pMemory;
	pAllocation->nToken = ( static_cast<uint64_t>( allocation.nBacking ) << 32 ) | allocation.nBytes;
	return SIRScriptResult::ScriptOk;
}

void SIRScriptMemoryRouter::release( void *pContext, SIRScriptPayloadAllocation allocation ) noexcept
{
	if ( pContext == nullptr || allocation.pData == nullptr || allocation.nToken == 0 ) {
		return;
	}
	SIRAllocationRouter *pRouter = static_cast<SIRAllocationRouter *>( pContext );
	SIRRoutedAllocation routed = { allocation.pData, static_cast<uint32_t>( allocation.nToken ), static_cast<uint32_t>( allocation.nToken >> 32 ) };
	static_cast<void>( pRouter->free( &routed ) );
}
