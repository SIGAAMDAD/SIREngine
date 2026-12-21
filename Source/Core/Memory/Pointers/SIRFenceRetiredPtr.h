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

#ifndef __SIR_FENCERETIREDPTR_H__
#define __SIR_FENCERETIREDPTR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRProviderCompletion.h>
#include <Core/Memory/Pointers/SIRDeferredPtr.h>
#include <Core/Memory/Pointers/SIRPointerHeap.h>
#include <stdint.h>
#include <stdlib.h>

struct SIRFenceRetiredEntry
{
	void *pObject;
	void *pContext;
	void ( *pDestroy )( void *pContext, void *pObject ) noexcept;
	SIRProviderCompletionSet required;
};

struct SIRFenceRetirementPolicy
{
	void *pContext;
	void ( *pDestroy )( void *pContext, void *pObject ) noexcept;
	SIRProviderCompletionSet required;
};

// Completion-aware selection; only the provider reports observed fence values.
class SIRFenceRetirementQueue : public SIRRetirementQueueStorage<SIRFenceRetiredEntry>
{
public:
	using SIRRetirementQueueStorage::SIRRetirementQueueStorage;

	bool enqueue( const SIRFenceRetiredEntry& rEntry ) noexcept
	{
		return SIRRetirementQueueStorage::enqueue( rEntry );
	}

	bool try_enqueue( const SIRFenceRetiredEntry& rEntry ) noexcept
	{
		return enqueue( rEntry );
	}

	uint32_t collect( const SIRProviderCompletionSet& rObserved, uint32_t nMaximum ) noexcept
	{
		return collectSelected<16>( nMaximum, Selection{ rObserved } );
	}

private:
	struct Selection
	{
		const SIRProviderCompletionSet& rObserved;

		uint32_t select( SIRFenceRetiredEntry *pEntries, uint32_t& nCount, SIRFenceRetiredEntry *pBatch, uint32_t nLimit ) const noexcept;
	};
};

inline uint32_t SIRFenceRetirementQueue::Selection::select( SIRFenceRetiredEntry *pEntries, uint32_t& nCount, SIRFenceRetiredEntry *pBatch, uint32_t nLimit ) const noexcept
{
	uint32_t nSelected = 0;
	uint32_t i = 0;
	while ( i < nCount && nSelected < nLimit ) {
		if ( rObserved.satisfies( pEntries[i].required ) ) {
			pBatch[nSelected++] = pEntries[i];
			pEntries[i] = pEntries[--nCount];
		} else {
			++i;
		}
	}
	return nSelected;
}

template <typename T>
class SIRFenceRetiredPtr : public SIRRetiredPointer<T, SIRFenceRetirementQueue, SIRFenceRetiredEntry>
{
public:
	SIRFenceRetiredPtr( void ) noexcept = default;

	SIRFenceRetiredPtr( T *pObject, SIRFenceRetirementQueue& rQueue, const SIRFenceRetirementPolicy& rPolicy ) noexcept
		: Base( rQueue, { pObject, rPolicy.pContext, rPolicy.pDestroy, rPolicy.required } )
	{
	}

private:
	using Base = SIRRetiredPointer<T, SIRFenceRetirementQueue, SIRFenceRetiredEntry>;
};

template <typename T, typename... TArgs>
bool SIRTryMakeFenceRetiredInHeap( SIRGeneralHeap& rHeap, SIRFenceRetirementQueue& rQueue,
	const SIRProviderCompletionSet& rRequired, SIRFenceRetiredPtr<T>& rOutput, TArgs&&...rArgs ) noexcept
{
	if ( rQueue.capacity() == 0 ) {
		return false;
	}
	T *pObject = sirConstructHeapObject<T>( rHeap, std::forward<TArgs>( rArgs )... );
	if ( pObject == nullptr ) {
		return false;
	}
	if ( !rOutput.try_reset() ) {
		sirDestroyHeapObject<T>( &rHeap, pObject );
		return false;
	}
	SIRFenceRetiredPtr<T> result( pObject, rQueue, { &rHeap, sirDestroyHeapObject<T>, rRequired } );
	rOutput.swap( result );
	return true;
}

template <typename T, typename... TArgs>
bool SIRTryMakeFenceRetired( SIRFenceRetirementQueue& rQueue, const SIRProviderCompletionSet& rRequired,
	SIRFenceRetiredPtr<T>& rOutput, TArgs&&...rArgs ) noexcept
{
	return SIRTryMakeFenceRetiredInHeap( getDefaultHeap(), rQueue, rRequired, rOutput, std::forward<TArgs>( rArgs )... );
}

#endif // __SIR_FENCERETIREDPTR_H__
