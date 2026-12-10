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

#ifndef __SIR_FRAME_EXECUTION_RING_H__
#define __SIR_FRAME_EXECUTION_RING_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Scheduling/SIRTimelineCoordinator.h>
#include <Resources/SIRFrameExecutionGraph.h>

struct SIRFrameRequest
{
	uint64_t m_frameTimeNs = 0;
	uint64_t m_deltaNs = 0;
	uint32_t m_fixedSteps = 0;
	bool m_reuse = false;
	uint32_t m_contextIndex = UINT32_MAX;
};

// Single control-plane owner. Each context has independent pass metadata,
// scratch and retained leases. Logical simulation and presentation retire in
// admission order; conflicting resource plans cannot execute out of order.
class SIRFrameExecutionRing
{
public:
	using Result = SIRFrameExecutionGraph::Result;

	SIRFrameExecutionRing( SIRResourceGraph& rResources, const SIRContainerAllocator *pAllocator, SIRTimelineCoordinator& rTimeline ) noexcept;
	~SIRFrameExecutionRing( void ) noexcept;
	SIRFrameExecutionRing( const SIRFrameExecutionRing& ) = delete;
	SIRFrameExecutionRing& operator=( const SIRFrameExecutionRing& ) = delete;

	bool initialize( const SIRFrameExecutionGraph::Config& rConfig, uint32_t nContexts ) noexcept;
	// Source must outlive the ring and remain compiled for its entire lifetime.
	bool initializeShared( const SIRFrameExecutionGraph::Config& rConfig, uint32_t nContexts, SIRFrameExecutionGraph& rSource ) noexcept;
	Result beginFrame( const SIRFrameRequest& rRequest, uint64_t& rTicket ) noexcept;
	SIRFrameExecutionGraph *getGraph( uint64_t nTicket ) noexcept;
	uint32_t getContextIndex( uint64_t nTicket ) const noexcept;
	Result submit( uint64_t nTicket ) noexcept;
	Result discard( uint64_t nTicket ) noexcept;
	Result cancel( uint64_t nTicket ) noexcept;
	Result pump( uint32_t nRetirementBudget = 64 ) noexcept;
	Result getResult( uint64_t nTicket ) const noexcept;
	// Release a retired ticket for reuse; retained external leases remain owned
	// by its context until the corresponding completion domain advances.
	bool release( uint64_t nTicket ) noexcept;
	bool complete( SIRCompletionDomain eDomain, uint64_t nValue ) noexcept;
	uint32_t pendingFrames( void ) const noexcept
	{
		return m_pending;
	}
	// Aggregate admission and retirement diagnostics for the ring owner.
	struct Stats
	{
		uint32_t m_peakPending = 0;
		uint64_t m_admissionStalls = 0;
		uint64_t m_retired = 0;
		uint64_t m_dispatchStalls = 0;
		uint64_t m_totalDispatchWaitNs = 0;
		uint64_t m_totalRetirementNs = 0;
	};
	Stats getStats( void ) const noexcept
	{
		return m_stats;
	}

private:
	enum class State : uint8_t
	{
		Free,
		Building,
		Ready,
		Running,
		Finished,
		Retired
	};
	// Owns one reusable execution context and its current admission ticket.
	struct Slot
	{
		Slot( SIRResourceGraph& rResources, const SIRContainerAllocator *pAllocator ) noexcept : m_graph( rResources, pAllocator )
		{
		}
		SIRFrameExecutionGraph m_graph;
		SIRFrameRequest m_request{};
		uint64_t m_ticket = 0;
		State m_state = State::Free;
		bool m_historyConsumed = false;
		uint64_t m_admittedNs = 0;
		Result m_result = Result::Deferred;
	};

	bool initializeStorage( const SIRFrameExecutionGraph::Config& rConfig, uint32_t nContexts, SIRFrameExecutionGraph *pSource ) noexcept;
	uint32_t findIndex( uint64_t nTicket ) const noexcept;
	Slot *find( uint64_t nTicket ) noexcept;
	const Slot *find( uint64_t nTicket ) const noexcept;
	bool canDispatch( const Slot& rSlot ) const noexcept;
	bool canFollow( const SIRFrameExecutionGraph& rYounger, const SIRFrameExecutionGraph& rEarlier ) const noexcept;
	Result bindPrevious( Slot& rSlot ) noexcept;
	void retainHistory( Slot& rSlot ) noexcept;
	bool openTimeline( Slot& rSlot ) noexcept;
	bool retireHead( void ) noexcept;

	SIRResourceGraph& m_resources;
	const SIRContainerAllocator *m_allocator;
	SIRTimelineCoordinator& m_timeline;
	SIRVector<SIRFrameExecutionResources::HistoryOutput> m_history;
	uint64_t m_historyTicket = 0;
	Slot *m_slots = nullptr;
	uint32_t m_capacity = 0;
	uint32_t m_pending = 0;
	Stats m_stats{};
	bool m_sharedPlan = false;
	uint64_t m_nextTicket = 1;
	uint64_t m_headTicket = 1;
	uint64_t m_openTimelineTicket = 0;
	uint64_t m_lastFrameTime = 0;
	uint64_t m_completed[static_cast<uint32_t>( SIRCompletionDomain::Count )]{};
};

#endif // __SIR_FRAME_EXECUTION_RING_H__
