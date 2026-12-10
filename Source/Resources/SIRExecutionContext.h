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

#ifndef __SIR_EXECUTION_CONTEXT_H__
#define __SIR_EXECUTION_CONTEXT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on
#include <Resources/SIRFrameResourceAccess.h>

class SIRFrameExecutionResources;
struct SIRFrameResourceGrant;

// Non-owning callback-local slice of acquired grants and scratch. The context
// cannot reach the graph or scheduler. Immutable reads and staging writes use
// distinct pointer types; every access index is relative to this pass.
class SIRExecutionContext
{
public:
	template <class T>
	const T *read( uint32_t iIndex ) const noexcept;
	template <class T>
	T *write( uint32_t iIndex ) noexcept;
	SIRSpan<const uint8_t> readRange( uint32_t iIndex ) const noexcept;
	SIRSpan<uint8_t> writeRange( uint32_t iIndex ) noexcept;
	uint32_t accessCount( void ) const noexcept;
	// Check that this access owns a versioned lease or staging reservation.
	bool canRetain( uint32_t iIndex, SIRFrameAccessMode eMode ) const noexcept;
	bool isReplacementWrite( uint32_t iIndex ) const noexcept;
	bool retainForGPU( uint32_t iIndex, uint64_t nCompletion ) noexcept;
	bool retainUntil( uint32_t iIndex, SIRCompletionDomain eDomain, uint64_t nCompletion ) noexcept;
	void *scratch( void ) noexcept;

private:
	friend class SIRFrameExecutionResources;
	const void *lookupRead( uint32_t iIndex, const void *pTag ) const noexcept;
	void *lookupWrite( uint32_t iIndex, const void *pTag ) noexcept;
	const SIRCompiledFrameResourceAccess *m_pAccesses = nullptr;
	SIRFrameResourceGrant *m_pGrants = nullptr;
	const SIRFrameResourceAccess::Payload *m_pAuxiliary = nullptr;
	uint32_t m_nAccesses = 0;
	void *m_pScratch = nullptr;
};

template <class T>
SIR_FORCEINLINE const T *SIRExecutionContext::read( uint32_t iIndex ) const noexcept
{
	return static_cast<const T *>( lookupRead( iIndex, SIRResourceGraph::typeTag<T>() ) );
}

template <class T>
SIR_FORCEINLINE T *SIRExecutionContext::write( uint32_t iIndex ) noexcept
{
	return static_cast<T *>( lookupWrite( iIndex, SIRResourceGraph::typeTag<T>() ) );
}

#endif // __SIR_EXECUTION_CONTEXT_H__
