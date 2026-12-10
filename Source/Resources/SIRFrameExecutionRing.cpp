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

#include <Resources/SIRFrameExecutionRing.h>
#include <Core/Platform/Shared/System/SIRPlatformTime.h>
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <new>
#include <stdlib.h>

SIRFrameExecutionRing::SIRFrameExecutionRing( SIRResourceGraph& rResources, const SIRContainerAllocator *pAllocator, SIRTimelineCoordinator& rTimeline ) noexcept
	: m_resources( rResources ), m_allocator( pAllocator ), m_timeline( rTimeline ), m_history( pAllocator )
{
}

SIRFrameExecutionRing::~SIRFrameExecutionRing( void ) noexcept
{
	if ( m_pending || m_openTimelineTicket ) {
		SIR_CHECK( false );
		abort();
	}
	for ( uint32_t i = 0; i < m_capacity; ++i ) {
		m_slots[i].~Slot();
	}
	SIRRawStorage::deallocate( m_allocator, m_slots, size_t( m_capacity ) * sizeof( Slot ), alignof( Slot ) );
}

bool SIRFrameExecutionRing::initialize( const SIRFrameExecutionGraph::Config& rConfig, uint32_t nContexts ) noexcept
{
	return initializeStorage( rConfig, nContexts, nullptr );
}

bool SIRFrameExecutionRing::initializeShared( const SIRFrameExecutionGraph::Config& rConfig, uint32_t nContexts, SIRFrameExecutionGraph& rSource ) noexcept
{
	return initializeStorage( rConfig, nContexts, &rSource );
}

// Each context owns its scratch arena, execution state and outstanding completion
// leases. A shared initialization borrows only the immutable root plan. Destroy
// all previously constructed slots on failure, including the partially initialized
// slot, before returning the backing storage.
bool SIRFrameExecutionRing::initializeStorage( const SIRFrameExecutionGraph::Config& rConfig, uint32_t nContexts, SIRFrameExecutionGraph *pSource ) noexcept
{
	SIRTimelineSnapshot snapshot{};
	if ( m_slots || !nContexts || uint64_t( nContexts ) * sizeof( Slot ) > SIZE_MAX ) {
		return false;
	}
	if ( m_timeline.isFrameOpen() || !m_timeline.getSnapshot( &snapshot ) ) {
		return false;
	}
	SIRFrameExecutionGraph::Config config = rConfig;
	// A shared plan can derive the opt-in directly from its declarations.
	if ( pSource ) {
		for ( const SIRCompiledFrameResourceAccess& rAccess : pSource->plan().accesses() ) {
			config.m_crossFrameVersions |= rAccess.isPrevious();
		}
	}
	if ( config.m_crossFrameVersions && !m_history.resize( config.accesses ) ) {
		return false;
	}
	void *pMemory = nullptr;
	if ( !SIRRawStorage::tryAllocate( m_allocator, size_t( nContexts ) * sizeof( Slot ), alignof( Slot ), &pMemory ) ) {
		return false;
	}
	m_slots = static_cast<Slot *>( pMemory );
	for ( uint32_t i = 0; i < nContexts; ++i ) {
		new ( m_slots + i ) Slot( m_resources, m_allocator );
		const bool bInitialized = pSource ? m_slots[i].m_graph.initializeShared( config, *pSource ) : m_slots[i].m_graph.initialize( config );
		if ( !bInitialized ) {
			for ( uint32_t j = 0; j <= i; ++j ) {
				m_slots[j].~Slot();
			}
			SIRRawStorage::deallocate( m_allocator, m_slots, size_t( nContexts ) * sizeof( Slot ), alignof( Slot ) );
			m_slots = nullptr;
			return false;
		}
	}
	m_capacity = nContexts;
	m_sharedPlan = pSource != nullptr;
	m_lastFrameTime = snapshot.nFrameTimeNs;
	return true;
}

uint32_t SIRFrameExecutionRing::findIndex( uint64_t nTicket ) const noexcept
{
	if ( !nTicket ) {
		return UINT32_MAX;
	}

	for ( uint32_t iSlot = 0; iSlot < m_capacity; ++iSlot ) {
		if ( m_slots[iSlot].m_ticket == nTicket ) {
			return iSlot;
		}
	}

	return UINT32_MAX;
}

const SIRFrameExecutionRing::Slot *SIRFrameExecutionRing::find( uint64_t nTicket ) const noexcept
{
	const uint32_t iSlot = findIndex( nTicket );
	return iSlot != UINT32_MAX ? m_slots + iSlot : nullptr;
}

SIRFrameExecutionRing::Slot *SIRFrameExecutionRing::find( uint64_t nTicket ) noexcept
{
	const uint32_t iSlot = findIndex( nTicket );
	return iSlot != UINT32_MAX ? m_slots + iSlot : nullptr;
}

SIRFrameExecutionRing::Result SIRFrameExecutionRing::beginFrame( const SIRFrameRequest& rRequest, uint64_t& rTicket ) noexcept
{
	if ( !m_slots || m_nextTicket == UINT64_MAX || rRequest.m_frameTimeNs < m_lastFrameTime ) {
		return Result::Invalid;
	}
	if ( !m_sharedPlan && rRequest.m_reuse && rRequest.m_contextIndex >= m_capacity ) {
		return Result::Invalid;
	}
	if ( m_pending == m_capacity || !m_timeline.canQueueFrames( m_pending + 1 ) ) {
		++m_stats.m_admissionStalls;
		return Result::Deferred;
	}
	for ( uint32_t i = 0; i < m_capacity; ++i ) {
		Slot& rSlot = m_slots[i];
		if ( rSlot.m_state != State::Free || ( rRequest.m_contextIndex != UINT32_MAX && rRequest.m_contextIndex != i ) ) {
			continue;
		}
		const bool bReuse = m_sharedPlan || rRequest.m_reuse;
		const Result eResult = rSlot.m_graph.beginFrame( bReuse );
		if ( eResult != Result::Ok ) {
			continue;
		}
		rSlot.m_ticket = m_nextTicket++;
		rSlot.m_historyConsumed = false;
		rSlot.m_admittedNs = rSlot.m_graph.profilingEnabled() ? SIRPlatformTime::getMonotonicNanoseconds() : 0;
		rSlot.m_request = rRequest;
		rSlot.m_request.m_reuse = bReuse;
		rSlot.m_state = State::Building;
		rSlot.m_result = Result::Deferred;
		m_lastFrameTime = rRequest.m_frameTimeNs;
		++m_pending;
		if ( m_pending > m_stats.m_peakPending ) {
			m_stats.m_peakPending = m_pending;
		}
		rTicket = rSlot.m_ticket;
		return Result::Ok;
	}
	return Result::Capacity;
}

SIRFrameExecutionGraph *SIRFrameExecutionRing::getGraph( uint64_t nTicket ) noexcept
{
	Slot *pSlot = find( nTicket );
	return pSlot && pSlot->m_state == State::Building ? &pSlot->m_graph : nullptr;
}

uint32_t SIRFrameExecutionRing::getContextIndex( uint64_t nTicket ) const noexcept
{
	const Slot *pSlot = find( nTicket );
	return pSlot ? static_cast<uint32_t>( pSlot - m_slots ) : UINT32_MAX;
}

SIRFrameExecutionRing::Result SIRFrameExecutionRing::submit( uint64_t nTicket ) noexcept
{
	Slot *pSlot = find( nTicket );
	if ( !pSlot || pSlot->m_state != State::Building ) {
		return Result::Invalid;
	}
	const Result eResult = pSlot->m_request.m_reuse ? Result::Ok : pSlot->m_graph.compile();
	if ( eResult == Result::Ok ) {
		pSlot->m_state = State::Ready;
	}
	return eResult;
}

SIRFrameExecutionRing::Result SIRFrameExecutionRing::discard( uint64_t nTicket ) noexcept
{
	Slot *pSlot = find( nTicket );
	if ( !pSlot || pSlot->m_state != State::Building ) {
		return Result::Invalid;
	}
	const Result eResult = pSlot->m_graph.discardFrame();
	if ( eResult == Result::Ok ) {
		pSlot->m_result = Result::Failed;
		pSlot->m_state = State::Finished;
	}
	return eResult;
}

SIRFrameExecutionRing::Result SIRFrameExecutionRing::cancel( uint64_t nTicket ) noexcept
{
	Slot *pSlot = find( nTicket );
	if ( !pSlot ) {
		return Result::Invalid;
	}
	if ( pSlot->m_state == State::Building || pSlot->m_state == State::Ready ) {
		const Result eResult = pSlot->m_graph.discardFrame();
		if ( eResult == Result::Ok ) {
			pSlot->m_result = Result::Cancelled;
			pSlot->m_state = State::Finished;
		}
		return eResult;
	}
	return pSlot->m_state == State::Running ? pSlot->m_graph.cancelFrame() : Result::Invalid;
}

// Only the oldest pending ticket can advance fixed simulation time. Later frames
// may execute early when their compiled resource conflict sets permit it, but an
// uncompiled earlier frame is an unknown access set and therefore blocks admission.
// A finished earlier frame no longer participates in CPU access conflict checks.
bool SIRFrameExecutionRing::canDispatch( const Slot& rSlot ) const noexcept
{
	if ( rSlot.m_ticket == m_headTicket ) {
		return true;
	}
	if ( rSlot.m_request.m_fixedSteps ) {
		return false;
	}
	for ( uint64_t nTicket = m_headTicket; nTicket < rSlot.m_ticket; ++nTicket ) {
		const Slot *pEarlier = find( nTicket );
		if ( !pEarlier || pEarlier->m_state == State::Finished ) {
			continue;
		}
		if ( pEarlier->m_state == State::Building || !canFollow( rSlot.m_graph, pEarlier->m_graph ) ) {
			return false;
		}
	}
	return true;
}

// The timeline has exactly one open frame even when several execution contexts
// are running. Reject an inadmissible fixed-step request before its simulation
// callbacks can modify state; ticket retirement handles the resulting failure.
bool SIRFrameExecutionRing::openTimeline( Slot& rSlot ) noexcept
{
	if ( m_openTimelineTicket == rSlot.m_ticket ) {
		return true;
	}
	if ( m_openTimelineTicket || !m_timeline.beginFrame( rSlot.m_request.m_frameTimeNs, rSlot.m_request.m_deltaNs ) ) {
		return false;
	}
	m_openTimelineTicket = rSlot.m_ticket;
	if ( rSlot.m_request.m_fixedSteps > m_timeline.availableFixedSteps() ) {
		// No simulation callback may execute for an unadmitted fixed step.
		rSlot.m_graph.discardFrame();
		rSlot.m_result = Result::Invalid;
		rSlot.m_state = State::Finished;
	}
	return true;
}

// Execution completion and timeline publication are distinct. Retire only the
// head ticket to preserve frame order even if a younger frame finished first.
// A failed head cancels its open timeline rather than publishing a revision.
bool SIRFrameExecutionRing::retireHead( void ) noexcept
{
	Slot *pSlot = find( m_headTicket );
	if ( !pSlot || pSlot->m_state != State::Finished ) {
		return false;
	}
	if ( pSlot->m_result == Result::Ok ) {
		if ( !openTimeline( *pSlot ) ) {
			return false;
		}
		for ( uint32_t i = 0; i < pSlot->m_request.m_fixedSteps; ++i ) {
			if ( !m_timeline.completeFixedStep() ) {
				SIR_CHECK( false );
				abort();
			}
		}
		if ( !m_timeline.publishFrame() ) {
			SIR_CHECK( false );
			abort();
		}
	} else if ( m_openTimelineTicket == pSlot->m_ticket ) {
		m_timeline.cancelFrame();
	}
	m_openTimelineTicket = 0;
	retainHistory( *pSlot );
	pSlot->m_state = State::Retired;
	--m_pending;
	++m_stats.m_retired;
	if ( pSlot->m_admittedNs ) {
		m_stats.m_totalRetirementNs += SIRPlatformTime::getMonotonicNanoseconds() - pSlot->m_admittedNs;
	}
	++m_headTicket;
	return true;
}

SIRFrameExecutionRing::Result SIRFrameExecutionRing::pump( uint32_t nRetirementBudget ) noexcept
{
	for ( uint64_t nTicket = m_headTicket; nTicket < m_nextTicket; ++nTicket ) {
		Slot *pSlot = find( nTicket );
		if ( !pSlot ) {
			continue;
		}
		if ( pSlot->m_state == State::Ready ) {
			if ( !canDispatch( *pSlot ) ) {
				++m_stats.m_dispatchStalls;
				continue;
			}
			if ( nTicket == m_headTicket && !openTimeline( *pSlot ) ) {
				break;
			}
			if ( pSlot->m_state == State::Ready ) {
				const Result eBind = bindPrevious( *pSlot );
				if ( eBind == Result::Deferred ) {
					continue;
				}
				if ( eBind != Result::Ok ) {
					pSlot->m_graph.discardFrame();
					pSlot->m_result = eBind;
					pSlot->m_state = State::Finished;
				} else {
					pSlot->m_state = State::Running;
					if ( pSlot->m_admittedNs ) {
						m_stats.m_totalDispatchWaitNs += SIRPlatformTime::getMonotonicNanoseconds() - pSlot->m_admittedNs;
					}
				}
			}
		}
		if ( pSlot->m_state == State::Running ) {
			const Result eResult = pSlot->m_graph.execute();
			if ( eResult != Result::Deferred ) {
				pSlot->m_result = eResult;
				if ( pSlot->m_graph.endFrame( nRetirementBudget ) != Result::Ok ) {
					SIR_CHECK( false );
					abort();
				}
				pSlot->m_state = State::Finished;
			}
		}
		while ( retireHead() ) {
		}
	}
	return m_pending ? Result::Deferred : Result::Ok;
}

SIRFrameExecutionRing::Result SIRFrameExecutionRing::getResult( uint64_t nTicket ) const noexcept
{
	const Slot *pSlot = find( nTicket );
	return !pSlot ? Result::Invalid : ( pSlot->m_state == State::Retired ? pSlot->m_result : Result::Deferred );
}

bool SIRFrameExecutionRing::release( uint64_t nTicket ) noexcept
{
	Slot *pSlot = find( nTicket );
	if ( !pSlot || pSlot->m_state != State::Retired ) {
		return false;
	}
	pSlot->m_ticket = 0;
	pSlot->m_state = State::Free;
	return true;
}

// Forward each monotonically increasing domain value to every context, including
// retired contexts: an external read lease can survive CPU frame retirement and
// must still observe its fence before the representation is recycled.
bool SIRFrameExecutionRing::complete( SIRCompletionDomain eDomain, uint64_t nValue ) noexcept
{
	const uint32_t nDomain = static_cast<uint32_t>( eDomain );
	if ( !m_slots || nDomain >= static_cast<uint32_t>( SIRCompletionDomain::Count ) || nValue < m_completed[nDomain] ) {
		return false;
	}
	for ( uint32_t i = 0; i < m_capacity; ++i ) {
		if ( !m_slots[i].m_graph.complete( eDomain, nValue ) ) {
			return false;
		}
	}
	m_completed[nDomain] = nValue;
	return true;
}

// A ticket may use the immediate predecessor while it is still running, or
// the most recently retired predecessor after its context has been released.
// The producing output pin prevents a newer publication from recycling it
// before the consumer can acquire its own authorization-checked lease.
SIRFrameExecutionRing::Result SIRFrameExecutionRing::bindPrevious( Slot& rSlot ) noexcept
{
	SIRFrameExecutionGraph& rGraph = rSlot.m_graph;
	for ( const SIRFrameExecutionPlan::Pass& rPass : rGraph.plan().passes() ) {
		for ( uint32_t i = rPass.m_iFirstAccess; i < rPass.m_iFirstAccess + rPass.m_nAccesses; ++i ) {
			const SIRCompiledFrameResourceAccess& rAccess = rGraph.plan().accesses()[i];
			if ( !rAccess.isPrevious() || rGraph.hasPreviousLease( i ) ) {
				continue;
			}
			if ( !rGraph.crossFrameVersionsEnabled() ) {
				return Result::Invalid;
			}
			uint64_t nVersion = 0;
			if ( rSlot.m_ticket > 1 ) {
				const uint64_t nPrevious = rSlot.m_ticket - 1;
				if ( m_historyTicket == nPrevious ) {
					for ( const SIRFrameExecutionResources::HistoryOutput& rOutput : m_history ) {
						if ( rOutput.m_handle == rAccess.m_handle && rOutput.m_lease ) {
							nVersion = rOutput.m_lease.version();
							break;
						}
					}
					if ( !nVersion ) {
						return Result::Failed;
					}
				} else {
					const Slot *pPrevious = find( nPrevious );
					if ( !pPrevious ) {
						return Result::Invalid;
					}
					const Result eResult = pPrevious->m_graph.previousVersion( rAccess.m_handle, nVersion );
					if ( eResult != Result::Ok ) {
						return eResult;
					}
				}
			}
			if ( !rGraph.bindPreviousVersion( i, nVersion ) ) {
				return Result::Failed;
			}
		}
	}
	// The immediate successor now owns all necessary pins. Do not retain a
	// second history lease until retirement: a two-slot ring would otherwise
	// remain saturated even after the consumer releases its read.
	if ( rSlot.m_ticket > 1 ) {
		const uint64_t nPrevious = rSlot.m_ticket - 1;
		if ( m_historyTicket == nPrevious ) {
			for ( SIRFrameExecutionResources::HistoryOutput& rOutput : m_history ) {
				rOutput.m_lease.reset();
			}
		}
		Slot *pPrevious = find( nPrevious );
		if ( pPrevious ) {
			pPrevious->m_historyConsumed = true;
			pPrevious->m_graph.releaseCompletedHistory();
		}
	}
	rGraph.markPreviousBound();
	return Result::Ok;
}

void SIRFrameExecutionRing::retainHistory( Slot& rSlot ) noexcept
{
	if ( m_history.empty() ) {
		return;
	}
	for ( SIRFrameExecutionResources::HistoryOutput& rOutput : m_history ) {
		rOutput.m_lease.reset();
		rOutput.m_handle = {};
	}
	uint32_t iHistory = 0;
	for ( SIRFrameExecutionResources::HistoryOutput& rOutput : rSlot.m_graph.historyOutputs() ) {
		if ( rSlot.m_historyConsumed ) {
			rOutput.m_lease.reset();
			continue;
		}
		if ( rOutput.m_lease ) {
			m_history[iHistory].m_handle = rOutput.m_handle;
			m_history[iHistory].m_lease = std::move( rOutput.m_lease );
			++iHistory;
		}
	}
	m_historyTicket = rSlot.m_ticket;
}

// Directional admission for a younger ticket. An older pass that still has
// implicit hazards must finish before a younger conflicting pass can run.
// Frame-entry and produced-version readers are separately pinned; after their
// producers finish they do not block a subsequent version's writer.
bool SIRFrameExecutionRing::canFollow( const SIRFrameExecutionGraph& rYounger, const SIRFrameExecutionGraph& rEarlier ) const noexcept
{
	if ( rYounger.plan().canOverlap( rEarlier.plan() ) ) {
		return true;
	}
	if ( !rYounger.plan().isCompiled() || !rEarlier.plan().isCompiled() || !rEarlier.hasStarted() ) {
		return false;
	}
	if ( rYounger.plan().hasSimulationPasses() || rEarlier.plan().hasSimulationPasses() ) {
		return false;
	}
	const SIRSpan<const SIRFrameExecutionPlan::Pass> passes = rEarlier.plan().passes();
	for ( uint32_t iPass = 0; iPass < passes.size(); ++iPass ) {
		const SIRFrameExecutionPlan::Pass& rPass = passes[iPass];
		if ( rEarlier.isPassTerminal( iPass ) ) {
			continue;
		}
		for ( uint32_t i = rPass.m_iFirstAccess; i < rPass.m_iFirstAccess + rPass.m_nAccesses; ++i ) {
			const SIRCompiledFrameResourceAccess& rOld = rEarlier.plan().accesses()[i];
			if ( !rOld.isExclusive() && ( rOld.isSnapshot() || rOld.producer() != UINT32_MAX ) ) {
				continue;
			}
			for ( const SIRCompiledFrameResourceAccess& rNew : rYounger.plan().accesses() ) {
				if ( rOld.mode() == SIRFrameExecutionGraph::Mode::Read && rNew.mode() == SIRFrameExecutionGraph::Mode::Read ) {
					continue;
				}
				if ( rOld.isExclusive() && rNew.isExclusive() ) {
					if ( rEarlier.plan().auxiliary()[rOld.m_nSelector].m_exclusive.m_key.nLow != rYounger.plan().auxiliary()[rNew.m_nSelector].m_exclusive.m_key.nLow ||
						 rEarlier.plan().auxiliary()[rOld.m_nSelector].m_exclusive.m_key.nHigh != rYounger.plan().auxiliary()[rNew.m_nSelector].m_exclusive.m_key.nHigh ) {
						continue;
					}
					if ( rEarlier.plan().auxiliary()[rOld.m_nSelector].m_exclusive.m_range.m_offset <
							 rYounger.plan().auxiliary()[rNew.m_nSelector].m_exclusive.m_range.m_offset +
								 rYounger.plan().auxiliary()[rNew.m_nSelector].m_exclusive.m_range.m_size &&
						 rYounger.plan().auxiliary()[rNew.m_nSelector].m_exclusive.m_range.m_offset <
							 rEarlier.plan().auxiliary()[rOld.m_nSelector].m_exclusive.m_range.m_offset +
								 rEarlier.plan().auxiliary()[rOld.m_nSelector].m_exclusive.m_range.m_size ) {
						return false;
					}
				} else if ( !rOld.isExclusive() && !rNew.isExclusive() && !rNew.isPrevious() ) {
					if ( rOld.m_handle == rNew.m_handle ) {
						return false;
					}
				}
			}
		}
	}
	return true;
}
