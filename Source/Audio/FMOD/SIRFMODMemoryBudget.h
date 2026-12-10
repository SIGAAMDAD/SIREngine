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

#ifndef __SIR_FMOD_MEMORY_BUDGET_H__
#define __SIR_FMOD_MEMORY_BUDGET_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Audio/SIRAudioTypes.h>
#include <Core/Containers/SIRContainerResult.h>
#include <atomic>

// Memory charged to the audio domain includes alignment padding and headers.
// The caller's NMD allocator remains the actual source of resident memory.
struct SIRFMODMemoryBudgetStats
{
	uint64_t nBudgetBytes;
	uint64_t nCurrentBytes;
	uint64_t nPeakBytes;
	uint64_t nAllocations;
	uint64_t nFailedAllocations;
};

class SIRFMODMemoryBudget
{
private:
	struct SIRFMODMemoryHeader
	{
		void *pBase;
		size_t nCharge;
	};

	const SIRContainerAllocator *m_pUpstream = nullptr;
	SIRContainerAllocator m_Allocator{};
	std::atomic<uint64_t> m_nCurrent = std::atomic<uint64_t>( 0 );
	std::atomic<uint64_t> m_nPeak = std::atomic<uint64_t>( 0 );
	std::atomic<uint64_t> m_nAllocations = std::atomic<uint64_t>( 0 );
	std::atomic<uint64_t> m_nFailures = std::atomic<uint64_t>( 0 );
	uint64_t m_nBudgetBytes = 0;

	static void *allocateCallback( void *pContext, size_t nBytes, size_t nAlignment ) noexcept;
	static void deallocateCallback( void *pContext, void *pMemory, size_t nBytes, size_t nAlignment ) noexcept;

public:
	SIRFMODMemoryBudget( void ) noexcept = default;
	~SIRFMODMemoryBudget( void ) noexcept;
	SIRFMODMemoryBudget( const SIRFMODMemoryBudget& ) = delete;
	SIRFMODMemoryBudget& operator=( const SIRFMODMemoryBudget& ) = delete;

	SIRAudioResult configure( const SIRContainerAllocator *pUpstream, uint64_t nBudgetBytes ) noexcept;
	SIRAudioResult shutdown( void ) noexcept;
	const SIRContainerAllocator *getAllocator( void ) const noexcept;
	SIRFMODMemoryBudgetStats getStats( void ) const noexcept;
};

#endif // __SIR_FMOD_MEMORY_BUDGET_H__
