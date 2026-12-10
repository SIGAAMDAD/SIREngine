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

#ifndef __SIR_IO_REQUEST_PLANNER_H__
#define __SIR_IO_REQUEST_PLANNER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/IO/SIRIOTypes.h>

class SIRIORequestPlanner final
{
public:
	SIRIORequestPlanner( void ) noexcept;
	SIRIOResult initialize( const SIRIOPlannerConfig& config ) noexcept;
	SIRIOResult enqueue( const SIRIOPlanInput& input ) noexcept;
	SIRIOResult buildBatch( const SIRIOBatchBudget& budget, SIRIOPlannedBatch *pBatch ) noexcept;
	SIRIOResult commitBatch( SIRIOHandle handle ) noexcept;
	SIRIOResult discardBatch( SIRIOHandle handle ) noexcept;
	void reset( void ) noexcept;

private:
	SIRIOPlanInput *m_pPending;
	uint32_t m_nCount, m_nCapacity, m_nNextGeneration, m_nBuiltCount;
	uint32_t m_nMergeGap;
	uint64_t m_nMaxMerged;
	bool m_bInitialized, m_bBuilt;
	// Track selected indices for commitBatch
	uint32_t m_aSelectedIndices[256]; // Max batch size
};

#endif // __SIR_IO_REQUEST_PLANNER_H__
