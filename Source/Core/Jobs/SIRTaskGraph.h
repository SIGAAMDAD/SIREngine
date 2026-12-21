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

#ifndef __SIR_TASKGRAPH_H__
#define __SIR_TASKGRAPH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Jobs/SIRTaskTypes.h>
#include <Core/Base/SIRSpan.h>

struct SIRContainerAllocator;
class SIRMemoryManager;
class SIRTaskScheduler;
struct SIRTaskGraphAccessRecord;
struct SIRTaskGraphResourceBucket;
struct SIRTaskGraphPassRecord;

enum class SIRTaskGraphAccessMode : uint8_t
{
	TaskGraphRead = 0,
	TaskGraphWrite = 1
};

// Caller supplies a canonical 128-bit generation-checked resource identity.
// All accesses to the same logical resource must use the same identity.
// The interval is [nOffset, nOffset + nBytes), with checked arithmetic.
struct SIRTaskGraphResourceKey
{
	uint64_t nLow;
	uint64_t nHigh;
};

struct SIRTaskGraphAccess
{
	SIRTaskGraphResourceKey keyResource;
	uint64_t nOffset;
	uint64_t nBytes;
	SIRTaskGraphAccessMode eMode;
};

struct SIRTaskGraphPass
{
	sirTaskFunction_t pFunction;
	void *pContext;
	SIRTaskPriority ePriority;
	SIRTaskExecutor eExecutor;
	bool bMaySuspend = false;
	// Optional owner binding for passes whose suspension is serviced externally.
	const SIRTaskScheduler *pRequiredScheduler = nullptr;
};

struct SIRTaskGraphEdge
{
	uint32_t nBefore;
	uint32_t nAfter;
};

struct SIRTaskGraphConfig
{
	uint32_t nPassCapacity;
	uint32_t nAccessCapacity;
	uint32_t nEdgeCapacity;
	bool bTopologyOnly = false;
};
enum class SIRTaskGraphStatus : uint8_t
{
	TaskGraphOk = 0,
	TaskGraphInvalid = 1,
	TaskGraphCapacity = 2,
	TaskGraphCycle = 3
};

// A resource publication owner may publish only after SUCCEEDED; PENDING also
// covers deferred provider work. Summaries scan live handles and are not an
// atomic snapshot across multiple concurrently completing tasks.
enum class SIRTaskGraphExecutionState : uint8_t
{
	TaskGraphExecInvalid = 0,
	TaskGraphExecPending = 1,
	TaskGraphExecSucceeded = 2,
	TaskGraphExecFailed = 3,
	TaskGraphExecCancelled = 4
};

struct SIRTaskGraphExecutionSummary
{
	uint32_t nTotal;
	uint32_t nPending;
	uint32_t nSucceeded;
	uint32_t nFailed;
	uint32_t nCancelled;
	SIRTaskGraphExecutionState eState;
};

// Single-threaded graph builder; generated edge and task arrays are bounded.
// Hazard edges represent RAW/WAR/WAW overlaps; read/read is unrestricted.
// SIRActive access frontiers prune obsolete fully-overwritten intervals.
// The persistent resource graph and publication authority remain in GRDG.
class SIRTaskGraph
{
public:
	SIRTaskGraph( void ) noexcept;
	~SIRTaskGraph();
	SIRTaskGraph( const SIRTaskGraph& ) = delete;
	SIRTaskGraph& operator=( const SIRTaskGraph& ) = delete;

	bool init( SIRMemoryManager *pMemory, const SIRTaskGraphConfig& config ) noexcept;
	bool init( const SIRContainerAllocator& allocator, const SIRTaskGraphConfig& config ) noexcept;
	bool reset( void ) noexcept;
	bool addPass( const SIRTaskGraphPass& pass, const SIRTaskGraphAccess *pAccesses, uint32_t nAccesses, uint32_t *pnPassIndex ) noexcept;
	bool addDependency( uint32_t nBefore, uint32_t nAfter ) noexcept;
	SIRTaskGraphStatus compile( void ) noexcept;
	uint32_t getPassCount( void ) const noexcept;
	uint32_t getEdgeCount( void ) const noexcept;
	bool getEdge( uint32_t nIndex, SIRTaskGraphEdge *pEdge ) const noexcept;
	uint32_t firstOutgoing( uint32_t pass ) const noexcept;
	uint32_t nextOutgoing( uint32_t edge ) const noexcept;
	bool getTopologicalPass( uint32_t nIndex, uint32_t *pnPass ) const noexcept;
	SIRSpan<const uint32_t> topologicalPasses( void ) const noexcept;
	SIRSpan<const SIRTaskBatchEdge> batchEdges( void ) const noexcept;
	bool externalConflict( uint32_t iBefore, uint32_t iAfter ) const noexcept;

	// Submit is an all-or-nothing scheduler transaction. All pass contexts
	// must remain valid until releaseSubmitted() succeeds. After submission,
	// the caller pumps owner-affine tasks and/or waits for CPU completion.
	bool submit( SIRTaskScheduler *pScheduler ) noexcept;
	bool getSubmittedHandle( uint32_t nPass, SIRTaskHandle *pHandle ) const noexcept;
	// Nonblocking observation for the GRDG writer. A failed/cancelled batch
	// remains PENDING until all callbacks, including providers, are terminal.
	bool queryExecution( SIRTaskGraphExecutionSummary *pSummary ) const noexcept;
	// SIRRequest cancellation of all unfinished passes without invalidating their
	// contexts. Deferred providers retain ownership until acknowledgement.
	bool cancelExecution( void ) noexcept;
	bool releaseSubmitted( void ) noexcept;

private:
	bool initializeStorage( SIRMemoryManager *memory, const SIRContainerAllocator *allocator, const SIRTaskGraphConfig& config ) noexcept;
	bool appendEdge( uint32_t nBefore, uint32_t nAfter ) noexcept;
	bool overlaps( const SIRTaskGraphAccessRecord& prior, const SIRTaskGraphAccessRecord& current ) const noexcept;
	uint32_t findResourceBucket( SIRTaskGraphResourceKey keyResource ) noexcept;

	const SIRContainerAllocator *m_allocator = nullptr;
	void *m_storage = nullptr;
	size_t m_storageBytes = 0;
	SIRMemoryManager *m_pMemory;
	SIRTaskScheduler *m_pScheduler;
	SIRTaskGraphPassRecord *m_pPasses;
	SIRTaskGraphPass *m_pTaskDescriptors = nullptr;
	SIRTaskGraphAccessRecord *m_pAccesses;
	SIRTaskGraphResourceBucket *m_pBuckets;
	SIRTaskGraphEdge *m_pExplicitEdges;
	SIRTaskGraphEdge *m_pEdges;
	uint32_t *m_pFirstOut;
	uint32_t *m_pEdgeNext;
	uint32_t *m_pIndegrees;
	uint32_t *m_pQueue; // Kahn queue, then logical-to-batch index.
	uint32_t *m_pTopological;
	SIRTaskBatchTask *m_pBatchTasks;
	SIRTaskBatchEdge *m_pBatchEdges;
	SIRTaskHandle *m_pBatchHandles;
	uint32_t m_nPassCapacity;
	uint32_t m_nAccessCapacity;
	uint32_t m_nEdgeCapacity;
	uint32_t m_nBucketCapacity;
	uint32_t m_nPassCount;
	uint32_t m_nAccessCount;
	uint32_t m_nExplicitEdgeCount;
	uint32_t m_nEdgeCount;
	bool m_bInitialized;
	bool m_bCompiled;
	bool m_bSubmitted;
};

#endif // __SIR_TASKGRAPH_H__
