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

#ifndef __SIR_FRAME_EXECUTION_RESOURCES_H__
#define __SIR_FRAME_EXECUTION_RESOURCES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on
#include <Resources/SIRFrameExecutionPlan.h>
#include <Resources/SIRResourceLease.h>
#include <Core/Containers/Adaptors/SIRPriorityQueue.h>

// One immutable read lease or unpublished write reservation for a declared access.
// Only the owning pass and its producer may populate the grant. A published read
// never exposes a mutable address; completion values extend the backing lifetime.
struct SIRFrameResourceGrant
{
	SIRResourceLease lease;
	const void *m_pReadData = nullptr;
	void *m_pWriteData = nullptr;
	SIRResourceReservation reservation{};
	bool reserved = false;
	uint64_t m_expectedInvalidation = UINT64_MAX;
	uint64_t m_completion[static_cast<uint32_t>( SIRCompletionDomain::Count )]{};
};

// Owns per-execution grants, publication scratch, history pins and externally
// retained read leases. It does not schedule passes or resolve dependencies.
// Independent passes use disjoint grant/publication slices. The execution owner
// serializes operations that modify the shared external-completion queues.
class SIRFrameExecutionResources
{
public:
	using Access = SIRCompiledFrameResourceAccess;
	using Mode = SIRFrameExecutionPass::SIRExecutionMode;
	using Grant = SIRFrameResourceGrant;
	using Plan = SIRFrameExecutionPlan;
	static constexpr uint32_t DOMAIN_COUNT = static_cast<uint32_t>( SIRCompletionDomain::Count );

	// Values of all completion domains required by an unpublished write.
	struct Completion
	{
		uint64_t values[DOMAIN_COUNT]{};
	};
	// Pin handed from a producing frame to the next frame ticket.
	struct HistoryOutput
	{
		SIRResourceHandle m_handle{};
		SIRResourceLease m_lease;
	};
	// Describes the resource whose unavailable version prevented admission.
	struct BlockedResource
	{
		SIRResourceHandle m_handle{};
		uint64_t m_nRevision = 0;
	};

	SIRFrameExecutionResources( SIRResourceGraph& rResources, const SIRContainerAllocator *pAllocator ) noexcept;
	bool initialize( const SIRFrameExecutionConfig& rConfig ) noexcept;
	void reset( void ) noexcept;
	bool refresh( const Plan& rPlan ) noexcept;
	bool pinSnapshots( const Plan& rPlan, SIRSpan<const uint8_t> rActive ) noexcept;
	SIRResourceResult acquire( const Plan& rPlan, uint32_t iPass, BlockedResource& rBlocked ) noexcept;
	void rollback( const Plan& rPlan, uint32_t iPass ) noexcept;
	void release( const Plan& rPlan, uint32_t iPass, bool bCancel ) noexcept;
	bool finalize( const Plan& rPlan, uint32_t iPass, SIRSpan<const uint8_t> rActive, bool& rSuccess ) noexcept;
	bool hasExternalCompletion( const Plan& rPlan, uint32_t iPass ) const noexcept;
	Completion requiredWrites( const Plan& rPlan, uint32_t iPass ) const noexcept;
	bool advance( SIRCompletionDomain eDomain, uint64_t nValue ) noexcept;
	uint64_t completedValue( uint32_t iDomain ) const noexcept;
	bool hasRetained( void ) const noexcept;
	bool prepareHistory( const Plan& rPlan, SIRSpan<const uint8_t> rActive ) noexcept;
	void resetHistory( void ) noexcept;
	bool isExported( uint32_t iAccess ) const noexcept;
	SIRSpan<HistoryOutput> history( void ) noexcept;
	SIRSpan<const HistoryOutput> history( void ) const noexcept;
	bool hasLease( uint32_t iAccess ) const noexcept;
	bool bindPrevious( const Access& rAccess, SIRResourceGraph::Group nGroup, uint32_t iAccess, uint64_t nVersion ) noexcept;
	void markPreviousBound( void ) noexcept;
	void bindContext( SIRFrameExecutionPass::SIRExecutionContext& rContext, const Plan& rPlan, uint32_t iPass, void *pScratch ) noexcept;

private:
	// A read pin that survives CPU retirement until every required domain advances.
	struct Held
	{
		SIRResourceLease m_lease;
		uint32_t m_pendingDomains = 0;
	};
	struct CompletionEvent
	{
		uint64_t m_value;
		uint32_t m_slot;
	};
	struct CompletionEarlier
	{
		bool operator()( const CompletionEvent& rLeft, const CompletionEvent& rRight ) const noexcept;
	};
	bool completed( const Grant& rGrant ) const noexcept;
	void holdLease( Grant& rGrant ) noexcept;
	SIRResourceResult acquireReads( const Plan& rPlan, const Plan::Pass& rPass, bool& bWrites ) noexcept;
	SIRResourceResult acquireWrites( const Plan& rPlan, const Plan::Pass& rPass, BlockedResource& rBlocked ) noexcept;
	void cancelPreparing( const Plan& rPlan, const Plan::Pass& rPass, uint32_t iFirst ) noexcept;

	SIRResourceGraph& m_resources;
	SIRVector<Grant> m_grants;
	SIRVector<SIRResourceGraph::PublicationReader> m_readers;
	SIRVector<SIRResourceGraph::Publication> m_publications;
	SIRVector<HistoryOutput> m_historyOutputs;
	SIRVector<uint8_t> m_exportOutputs;
	SIRVector<Held> m_held;
	SIRVector<uint32_t> m_freeHeld;
	SIRPriorityQueue<CompletionEvent, CompletionEarlier> m_completionQueues[DOMAIN_COUNT];
	Completion m_completed;
	uint32_t m_heldCount = 0;
	bool m_previousBound = false;
};

#endif // __SIR_FRAME_EXECUTION_RESOURCES_H__
