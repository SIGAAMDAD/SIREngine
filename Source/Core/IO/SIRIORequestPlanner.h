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

/**
 * @brief A request planner for batching I/O requests.
 */
class SIRIORequestPlanner final
{
public:
	SIRIORequestPlanner( void ) noexcept;
	SIRIORequestPlanner( const SIRIORequestPlanner& ) = delete;
	SIRIORequestPlanner( SIRIORequestPlanner&& ) = delete;
	~SIRIORequestPlanner( void ) noexcept = default;

	/**
	 * @brief Initialize the request planner.
	 * @param config The configuration to use for initialization.
	 * @return A result indicating the success or failure of the operation.
	 */
	SIRIOResult initialize( const SIRIOPlannerConfig& config ) noexcept;

	/**
	 * @brief Enqueue a request for processing.
	 * @param input The input data for the request.
	 * @return A result indicating the success or failure of the operation.
	 */
	SIRIOResult enqueue( const SIRIOPlanInput& input ) noexcept;

	/**
	 * @brief Build a batch of requests.
	 * @param budget The budget for the batch.
	 * @param pBatch A pointer to the batch to be filled in.
	 * @return A result indicating the success or failure of the operation.
	 */
	SIRIOResult buildBatch( const SIRIOBatchBudget& budget, SIRIOPlannedBatch *pBatch ) noexcept;

	/**
	 * @brief Commit a batch of requests.
	 * @param handle The handle of the batch to commit.
	 * @return A result indicating the success or failure of the operation.
	 */
	SIRIOResult commitBatch( SIRIOHandle handle ) noexcept;

	/**
	 * @brief Discard a batch of requests.
	 * @param handle The handle of the batch to discard.
	 * @return A result indicating the success or failure of the operation.
	 */
	SIRIOResult discardBatch( SIRIOHandle handle ) noexcept;

	/**
	 * @brief Reset the request planner.
	 */
	void reset( void ) noexcept;

private:
	SIRIOPlanInput *m_pPending;

	uint32_t m_nCount;
	uint32_t m_nCapacity;
	uint32_t m_nNextGeneration;
	uint32_t m_nBuiltCount;

	uint32_t m_nMergeGap;
	uint64_t m_nMaxMerged;
	bool m_bInitialized;
	bool m_bBuilt;

	// Track selected indices for commitBatch
	uint32_t m_aSelectedIndices[256]; // Max batch size
};

#endif // __SIR_IO_REQUEST_PLANNER_H__
