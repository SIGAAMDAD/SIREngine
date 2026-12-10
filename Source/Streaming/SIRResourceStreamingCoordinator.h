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

#ifndef __SIR_RESOURCE_STREAMING_COORDINATOR_H__
#define __SIR_RESOURCE_STREAMING_COORDINATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Resources/SIRResourceGraph.h>
#include <Streaming/Pack/SIRPackMountService.h>
#include <Streaming/Pack/SIRCompressionRegistry.h>
#include <Core/IO/SIRAsyncIOService.h>
#include <Core/IO/SIRIOBufferPool.h>
#include <Streaming/SIRStreamingUnitResolver.h>
#include <Streaming/SIRStreamingCoordinator.h>

struct SIRStreamingBudget
{
	uint64_t nIoBytes;
	uint32_t nTransfers;
	uint32_t nDecodeJobs;
	uint64_t nDecodeBytes;
	uint32_t nPublicationOperations;
	uint32_t nRetirementOperations;
	uint64_t nTick;
	uint64_t nMaximumPrefetchedBytes;
};
struct SIRResourceStreamingOperation;

struct SIRResourceStreamingConfig
{
	SIRResourceGraph *pGraph;
	SIRTaskScheduler *pScheduler;
	SIRPackMountService *pMount;
	SIRStreamingUnitResolver *pResolver;
	SIRAsyncIOService *pIo;
	SIRIOBufferPool *pBufferPool;
	SIRCompressionRegistry *pCodecs;
	SIRStreamingCoordinator *pCoordinator;
	SIRResourceStreamingOperation *pOperations;
	uint32_t nOperationCapacity;
	SIRStreamingChunkDemand *pPlanChunks;
	uint32_t nPlanChunkCapacity;
	SIRResourceVerifiedChunk *pPublicationChunks;
	uint32_t nPublicationChunkCapacity;
	SIRResourceDependency *pPublicationDependencies;
	uint32_t nPublicationDependencyCapacity;
	uint32_t nResidentDomain;
};

class SIRResourceStreamingCoordinator final
{
public:
	SIRResourceStreamingCoordinator( void ) noexcept;
	~SIRResourceStreamingCoordinator( void ) noexcept;
	SIRResourceStreamingCoordinator( const SIRResourceStreamingCoordinator& ) = delete;
	SIRResourceStreamingCoordinator& operator=( const SIRResourceStreamingCoordinator& ) = delete;

	sirStreamingResult_t initialize( const SIRResourceStreamingConfig& config ) noexcept;
	sirStreamingResult_t prepare( SIRStreamingTicket ticket, const SIRStreamingDemand& demand ) noexcept;
	sirStreamingResult_t activate( SIRStreamingTicket ticket ) noexcept;
	sirStreamingResult_t retire( SIRStreamingTicket ticket ) noexcept;
	sirStreamingResult_t cancel( SIRStreamingTicket ticket ) noexcept;
	sirStreamingResult_t update( const SIRStreamingBudget& budget ) noexcept;
	sirStreamingResult_t shutdown( void ) noexcept;

private:
	SIRResourceStreamingOperation *m_pOperations;
	uint32_t m_nCapacity;
	SIRResourceStreamingConfig *m_pConfig;
	bool m_bInitialized;
	bool m_bStopping;

	sirStreamingResult_t materialize( SIRResourceStreamingOperation& operation, const SIRStreamingBudget& budget ) noexcept;
	void fail( SIRResourceStreamingOperation& operation ) noexcept;
};

#endif // __SIR_RESOURCE_STREAMING_COORDINATOR_H__
