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

#include <Audio/FMOD/SIRFMODRuntime.h>
#include <atomic>
#include <Core/Containers/Detail/SIRRawStorage.h>
#include <fmod.hpp>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// FMOD's callbacks are process-global and may run on streaming/mixer threads.
// Once installed they remain installed for process lifetime; never install
// them against an ephemeral per-runtime allocator or replace them mid-flight.
struct SIRFMODNativeAllocationHeader
{
	size_t nPayloadBytes;
	uint64_t nSignature;
};

static constexpr uint64_t SIR_FMOD_NATIVE_ALLOCATION_SIGNATURE = 0x534952464D4F4441ULL;
static_assert( sizeof( SIRFMODNativeAllocationHeader ) == 16, "Native FMOD allocation alignment contract" );
static SIRContainerAllocator s_FMODNativeUpstream{};
static SIRFMODMemoryBudget s_FMODNativeBudget;
static std::atomic<uint32_t> s_nFMODMemoryInstalled( 0 );
static uint64_t s_nFMODNativeBudgetBytes = 0;

static void *fmodNativeAllocate( unsigned int nBytes, FMOD_MEMORY_TYPE, const char * ) noexcept
{
	const SIRContainerAllocator *pAllocator = s_FMODNativeBudget.getAllocator();
	if ( pAllocator == nullptr ) {
		return nullptr;
	}
	size_t nTotal = 0;
	if ( !SIRRawStorage::checkedAdd( static_cast<size_t>( nBytes ), sizeof( SIRFMODNativeAllocationHeader ), &nTotal ) ) {
		return nullptr;
	}
	void *pBase = pAllocator->pfnAllocate( pAllocator->pContext, nTotal, 16 );
	if ( pBase == nullptr ) {
		return nullptr;
	}
	SIRFMODNativeAllocationHeader *pHeader = static_cast<SIRFMODNativeAllocationHeader *>( pBase );
	pHeader->nPayloadBytes = nBytes;
	pHeader->nSignature = SIR_FMOD_NATIVE_ALLOCATION_SIGNATURE;
	return pHeader + 1;
}

static void fmodNativeFree( void *pMemory, FMOD_MEMORY_TYPE, const char * ) noexcept
{
	if ( pMemory == nullptr ) {
		return;
	}
	SIRFMODNativeAllocationHeader *pHeader = static_cast<SIRFMODNativeAllocationHeader *>( pMemory ) - 1;
	if ( pHeader->nSignature != SIR_FMOD_NATIVE_ALLOCATION_SIGNATURE ) {
		abort();
	}
	const SIRContainerAllocator *pAllocator = s_FMODNativeBudget.getAllocator();
	if ( pAllocator == nullptr ) {
		abort();
	}
	pAllocator->pfnDeallocate( pAllocator->pContext, pHeader, pHeader->nPayloadBytes + sizeof( *pHeader ), 16 );
}

static void *fmodNativeReallocate( void *pMemory, unsigned int nBytes, FMOD_MEMORY_TYPE eType, const char *pszSource ) noexcept
{
	if ( pMemory == nullptr ) {
		return fmodNativeAllocate( nBytes, eType, pszSource );
	}
	if ( nBytes == 0 ) {
		fmodNativeFree( pMemory, eType, pszSource );
		return nullptr;
	}
	const SIRFMODNativeAllocationHeader *pHeader = static_cast<const SIRFMODNativeAllocationHeader *>( pMemory ) - 1;
	if ( pHeader->nSignature != SIR_FMOD_NATIVE_ALLOCATION_SIGNATURE ) {
		abort();
	}
	const size_t nOldBytes = pHeader->nPayloadBytes;
	void *pNew = fmodNativeAllocate( nBytes, eType, pszSource );
	if ( pNew == nullptr ) {
		return nullptr;
	}
	memcpy( pNew, pMemory, nOldBytes < nBytes ? nOldBytes : nBytes );
	fmodNativeFree( pMemory, eType, pszSource );
	return pNew;
}

// F_CALL is required by FMOD's C ABI on platforms using non-default
// callback calling conventions. Wrappers keep private storage format out
// of all portable SIREngine headers.
static void *F_CALL fmodNativeAllocateCallback( unsigned int nBytes, FMOD_MEMORY_TYPE eType, const char *pszSource )
{
	return fmodNativeAllocate( nBytes, eType, pszSource );
}

static void *F_CALL fmodNativeReallocateCallback( void *pMemory, unsigned int nBytes, FMOD_MEMORY_TYPE eType, const char *pszSource )
{
	return fmodNativeReallocate( pMemory, nBytes, eType, pszSource );
}

static void F_CALL fmodNativeFreeCallback( void *pMemory, FMOD_MEMORY_TYPE eType, const char *pszSource )
{
	fmodNativeFree( pMemory, eType, pszSource );
}

static SIRAudioResult sirInstallFMODNativeMemory( const SIRContainerAllocator *pAllocator, uint64_t nBudgetBytes ) noexcept
{
	if ( !SIRRawStorage::isValidAllocator( pAllocator ) || nBudgetBytes == 0 ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	uint32_t nExpected = 0;
	if ( !s_nFMODMemoryInstalled.compare_exchange_strong( nExpected, 1, std::memory_order_acq_rel ) ) {
		if ( nExpected == 2 && s_nFMODNativeBudgetBytes == nBudgetBytes && s_FMODNativeUpstream.pContext == pAllocator->pContext &&
			 s_FMODNativeUpstream.pfnAllocate == pAllocator->pfnAllocate && s_FMODNativeUpstream.pfnDeallocate == pAllocator->pfnDeallocate &&
			 s_FMODNativeUpstream.nDomainId == pAllocator->nDomainId && s_FMODNativeUpstream.nOwnerTag == pAllocator->nOwnerTag ) {
			return SIRAudioResult::AudioOk;
		}
		return SIRAudioResult::AudioBusy;
	}
	s_FMODNativeUpstream = *pAllocator;
	s_nFMODNativeBudgetBytes = nBudgetBytes;
	if ( s_FMODNativeBudget.configure( &s_FMODNativeUpstream, nBudgetBytes ) != SIRAudioResult::AudioOk ) {
		s_nFMODMemoryInstalled.store( 0, std::memory_order_release );
		return SIRAudioResult::AudioInvalidArgument;
	}
	// Must run before any Studio or Core System object exists.
	const FMOD_RESULT eResult =
		FMOD::Memory_Initialize( nullptr, 0, fmodNativeAllocateCallback, fmodNativeReallocateCallback, fmodNativeFreeCallback, FMOD_MEMORY_ALL );
	if ( eResult != FMOD_OK ) {
		s_FMODNativeBudget.shutdown();
		s_nFMODMemoryInstalled.store( 0, std::memory_order_release );
		return SIRAudioResult::AudioBackendError;
	}
	s_nFMODMemoryInstalled.store( 2, std::memory_order_release );
	return SIRAudioResult::AudioOk;
}

static SIRFMODMemoryBudgetStats sirGetFMODNativeMemoryStats( void ) noexcept
{
	return s_nFMODMemoryInstalled.load( std::memory_order_acquire ) == 2 ? s_FMODNativeBudget.getStats() : SIRFMODMemoryBudgetStats{};
}

SIRFMODRuntimeMemoryNativeOps sirGetFMODNativeMemoryOps( void ) noexcept
{
	return { 1, sirInstallFMODNativeMemory, sirGetFMODNativeMemoryStats };
}
