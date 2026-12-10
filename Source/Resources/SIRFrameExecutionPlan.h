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

#ifndef __SIR_FRAME_EXECUTION_PLAN_H__
#define __SIR_FRAME_EXECUTION_PLAN_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on
#include <Resources/SIRFrameExecutionPass.h>
#include <Core/Jobs/SIRTaskGraph.h>
#include <Core/Scheduling/SIRSimulationSchedule.h>
#include <Core/Memory/SIRMemoryLayoutPlanner.h>
#include <Core/Containers/Sequences/SIRVector.h>

enum class SIRFrameExecutionResult : uint8_t
{
	Ok,
	Invalid,
	Capacity,
	Cycle,
	Deferred,
	Failed,
	Cancelled
};

struct SIRFrameExecutionConfig
{
	uint32_t passes = 0;
	uint32_t accesses = 0;
	uint32_t edges = 0;
	uint32_t frames = 0;
	uint32_t gpuLeasesPerFrame = 0;
	uint64_t scratchBytes = 0;
	SIRTaskScheduler *scheduler = nullptr;
	bool m_ownerAssistsCPU = false;
	bool m_workerBatches = true;
	bool m_profilePasses = false;
	uint32_t m_workerBatchLimit = 0;
	// Bounded idle retention while another pass is executing. Zero disables spinning.
	uint32_t m_workerSpinLimit = 64;
	// Reserve storage for ring-owned previous-frame output pins.
	bool m_crossFrameVersions = false;
	bool m_enableReadinessWait = false;
};

// Owns the immutable pass declarations, resource references and compiled dependency
// topology. Compilation, scratch alias placement and producer-reader indexing occur
// here. A plan has no worker queues, resource leases, completion fences or frame state.
// The owner cannot rebuild it while another execution context borrows it.
class SIRFrameExecutionPlan
{
public:
	using Access = SIRFrameResourceAccess;
	using CompiledAccess = SIRCompiledFrameResourceAccess;
	using Mode = SIRFrameExecutionPass::SIRExecutionMode;
	using Result = SIRFrameExecutionResult;

	// Compact immutable execution record. Scratch alignment is validated at
	// registration; callback data is held in the execution context, not here.
	struct Pass
	{
		SIRFrameFunction m_pFunction = nullptr;
		sirTaskFunction_t m_pSimulation = nullptr;
		uint64_t m_nScratchBytes = 0;
		uint64_t m_nScratchOffset = 0;
		uint32_t m_iFirstAccess = 0;
		uint32_t m_nAccesses = 0;
		uint32_t m_nPrerequisites = 0;
		SIRResourceGroup m_nGroup = 0;
		uint8_t m_nScratchAlignment = 16;
		SIRTaskExecutor m_eExecutor = SIRTaskExecutor::TaskExecCpu;
		SIRTaskPriority m_ePriority = SIRTaskPriority::TaskPriorityNormal;
		bool m_bCullable = false;
		bool m_bRegenerate = false;
	};

	// Slice of the per-execution publication-reader scratch array for one write.
	struct ReaderRange
	{
		uint32_t m_first = 0;
		uint32_t m_count = 0;
	};

	SIRFrameExecutionPlan( SIRResourceGraph& rResources, const SIRContainerAllocator *pAllocator ) noexcept;
	~SIRFrameExecutionPlan( void ) noexcept;
	Result addPass( const SIRFrameExecutionPass& rPass, SIRSpan<const Access> rAccesses, uint32_t& rId ) noexcept;
	Result addSimulationPass( const SIRSimulationPassDesc& rPass, uint32_t& rId ) noexcept;
	Result addDependency( uint32_t iBefore, uint32_t iAfter ) noexcept;
	Result setProducer( SIRResourceHandle handle, uint32_t iPass ) noexcept;
	bool canOverlap( const SIRFrameExecutionPlan& rOther ) const noexcept;
	bool isBorrowed( void ) const noexcept;
	bool isCompiled( void ) const noexcept;
	bool hasSimulationPasses( void ) const noexcept;
	bool hasRegeneration( void ) const noexcept;
	uint64_t scratchUsage( void ) const noexcept;
	const SIRTaskGraph& topology( void ) const noexcept;
	SIRSpan<const Pass> passes( void ) const noexcept;
	SIRSpan<const CompiledAccess> accesses( void ) const noexcept;
	SIRSpan<const Access::Payload> auxiliary( void ) const noexcept;
	uint32_t initialRemaining( uint32_t iPass ) const noexcept;
	uint32_t readerHead( uint32_t iAccess ) const noexcept;
	uint32_t readerNext( uint32_t iAccess ) const noexcept;
	uint32_t readerOwner( uint32_t iAccess ) const noexcept;
	const ReaderRange& readerRange( uint32_t iAccess ) const noexcept;

private:
	friend class SIRFrameExecutionGraph;
	void releaseBorrow( void ) noexcept;
	bool borrow( void ) noexcept;
	void reset( void ) noexcept;
	bool initialize( const SIRFrameExecutionConfig& rConfig ) noexcept;
	Result compile( void ) noexcept;
	// Sorted resource key used for conservative inter-frame conflict checks.
	struct Conflict
	{
		SIRTaskGraphResourceKey m_key;
		bool m_write;
	};
	struct ConflictLess
	{
		bool operator()( const Conflict& rLeft, const Conflict& rRight ) const noexcept;
	};

	bool buildVersionEdges( void ) noexcept;
	bool planScratch( void ) noexcept;
	bool buildInitialCounts( void ) noexcept;
	void buildConflictSummary( void ) noexcept;
	Result validateExclusiveAccess( const Access& rAccess, SIRSpan<const Access> rEarlier, const SIRFrameExecutionPass& rPass ) noexcept;
	struct AccessIndexLess
	{
		const Access *m_pAccesses;
		bool operator()( uint32_t iLeft, uint32_t iRight ) const noexcept;
	};
	bool validateVersionedDuplicates( SIRSpan<const Access> rAccesses ) noexcept;
	Result validateVersionedAccess( const Access& rAccess, const SIRFrameExecutionPass& rPass ) noexcept;
	bool retainAccesses( SIRSpan<const Access> rAccesses ) noexcept;
	void releaseAccesses( SIRSpan<const Access> rAccesses ) noexcept;

	SIRResourceGraph& m_resources;
	const SIRContainerAllocator *m_pAllocator;
	SIRTaskGraphConfig m_capacity{};
	uint64_t m_nScratchCapacity = 0;
	SIRTaskGraph m_graph;
	SIRVector<Pass> m_passes;
	SIRVector<void *> m_contexts;
	SIRVector<CompiledAccess> m_accesses;
	SIRVector<Access::Payload> m_auxiliary;
	SIRVector<uint32_t> m_readerHeads;
	SIRVector<uint32_t> m_readerNext;
	SIRVector<uint32_t> m_readerOwner;
	SIRVector<ReaderRange> m_readerRanges;
	SIRVector<SIRTaskGraphAccess> m_compileAccesses;
	SIRVector<Conflict> m_conflicts;
	SIRVector<SIRLifetimeLayoutEntry> m_lifetimes;
	SIRVector<uint64_t> m_offsets;
	SIRVector<uint32_t> m_scratchPasses;
	SIRVector<uint32_t> m_levels;
	uint32_t m_nBorrowers = 0;
	uint64_t m_nScratchUsage = 0;
	bool m_bSchedulerAvailable = false;
	bool m_bCompiled = false;
	bool m_bHasSimulation = false;
	bool m_bHasRegeneration = false;
};

SIR_FORCEINLINE bool SIRFrameExecutionPlan::isBorrowed( void ) const noexcept
{
	return m_nBorrowers != 0;
}

SIR_FORCEINLINE bool SIRFrameExecutionPlan::isCompiled( void ) const noexcept
{
	return m_bCompiled;
}

SIR_FORCEINLINE bool SIRFrameExecutionPlan::hasSimulationPasses( void ) const noexcept
{
	return m_bHasSimulation;
}

SIR_FORCEINLINE bool SIRFrameExecutionPlan::hasRegeneration( void ) const noexcept
{
	return m_bHasRegeneration;
}

SIR_FORCEINLINE uint64_t SIRFrameExecutionPlan::scratchUsage( void ) const noexcept
{
	return m_nScratchUsage;
}

SIR_FORCEINLINE const SIRTaskGraph& SIRFrameExecutionPlan::topology( void ) const noexcept
{
	return m_graph;
}

SIR_FORCEINLINE SIRSpan<const SIRFrameExecutionPlan::Pass> SIRFrameExecutionPlan::passes( void ) const noexcept
{
	return SIRSpan<const Pass>( m_passes.data(), m_passes.size() );
}

SIR_FORCEINLINE SIRSpan<const SIRFrameExecutionPlan::CompiledAccess> SIRFrameExecutionPlan::accesses( void ) const noexcept
{
	return SIRSpan<const CompiledAccess>( m_accesses.data(), m_accesses.size() );
}

SIR_FORCEINLINE SIRSpan<const SIRFrameResourceAccess::Payload> SIRFrameExecutionPlan::auxiliary( void ) const noexcept
{
	return SIRSpan<const Access::Payload>( m_auxiliary.data(), m_auxiliary.size() );
}

SIR_FORCEINLINE uint32_t SIRFrameExecutionPlan::initialRemaining( uint32_t iIndex ) const noexcept
{
	return m_passes[iIndex].m_nPrerequisites;
}

SIR_FORCEINLINE uint32_t SIRFrameExecutionPlan::readerHead( uint32_t iIndex ) const noexcept
{
	return m_readerHeads[iIndex];
}

SIR_FORCEINLINE uint32_t SIRFrameExecutionPlan::readerNext( uint32_t iIndex ) const noexcept
{
	return m_readerNext[iIndex];
}

SIR_FORCEINLINE uint32_t SIRFrameExecutionPlan::readerOwner( uint32_t iIndex ) const noexcept
{
	return m_readerOwner[iIndex];
}

SIR_FORCEINLINE const SIRFrameExecutionPlan::ReaderRange& SIRFrameExecutionPlan::readerRange( uint32_t iIndex ) const noexcept
{
	return m_readerRanges[iIndex];
}

#endif // __SIR_FRAME_EXECUTION_PLAN_H__
