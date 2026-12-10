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

#include <Resources/SIRFrameExecutionResources.h>
#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

SIRFrameExecutionResources::SIRFrameExecutionResources( SIRResourceGraph& rResources, const SIRContainerAllocator *pAllocator ) noexcept
	: m_resources( rResources ), m_grants( pAllocator ), m_readers( pAllocator ), m_publications( pAllocator ), m_historyOutputs( pAllocator ),
	  m_exportOutputs( pAllocator ), m_held( pAllocator ), m_freeHeld( pAllocator ),
	  m_completionQueues{ SIRPriorityQueue<CompletionEvent, CompletionEarlier>( pAllocator ), SIRPriorityQueue<CompletionEvent, CompletionEarlier>( pAllocator ),
						  SIRPriorityQueue<CompletionEvent, CompletionEarlier>( pAllocator ), SIRPriorityQueue<CompletionEvent, CompletionEarlier>( pAllocator ),
						  SIRPriorityQueue<CompletionEvent, CompletionEarlier>( pAllocator ), SIRPriorityQueue<CompletionEvent, CompletionEarlier>( pAllocator ) }
{
}

bool SIRFrameExecutionResources::initialize( const SIRFrameExecutionConfig& rConfig ) noexcept
{
	const uint32_t nAccesses = rConfig.accesses;
	if ( !m_grants.resize( nAccesses ) ) {
		return false;
	}
	if ( !m_readers.resize( nAccesses ) || !m_publications.resize( nAccesses ) ) {
		return false;
	}
	if ( rConfig.m_crossFrameVersions && ( !m_historyOutputs.resize( nAccesses ) || !m_exportOutputs.resize( nAccesses ) ) ) {
		return false;
	}
	const uint32_t nHeldCapacity = rConfig.frames * rConfig.gpuLeasesPerFrame;
	if ( !m_held.resize( nHeldCapacity ) || !m_freeHeld.reserve( nHeldCapacity ) ) {
		return false;
	}
	for ( uint32_t iDomain = 0; iDomain < DOMAIN_COUNT; ++iDomain ) {
		if ( !m_completionQueues[iDomain].reserve( nHeldCapacity ) ) {
			return false;
		}
	}
	for ( uint32_t iSlot = nHeldCapacity; iSlot > 0; --iSlot ) {
		m_freeHeld.emplace_back( iSlot - 1 );
	}
	return true;
}

void SIRFrameExecutionResources::reset( void ) noexcept
{
	for ( Grant& rGrant : m_grants ) {
		rGrant = Grant{};
	}
	resetHistory();
}

// Validate initial declarations under one shared guard. Reused plans check
// actual permissions at admission, without scanning inactive declarations.
bool SIRFrameExecutionResources::refresh( const Plan& rPlan ) noexcept
{
	SIRReadMostlyScopedLock lock( m_resources.m_mutex );
	for ( const Plan::Pass& p : rPlan.passes() ) {
		for ( uint32_t i = p.m_iFirstAccess; i < p.m_iFirstAccess + p.m_nAccesses; ++i ) {
			const Access& a = rPlan.accesses()[i];
			if ( a.isExclusive() ) {
				continue;
			}
			const SIRResourceAccess mode = a.mode() == Mode::Read ? SIRResourceAccess::Read : SIRResourceAccess::Write;
			if ( !m_resources.validateAccessLocked( a.m_handle, p.m_nGroup, mode, a.m_pTypeTag ) ) {
				return false;
			}
		}
	}
	return true;
}

// Frame-entry snapshots are acquired before any callback in this frame runs.
// This is deliberately earlier than ordinary read acquisition: the lease
// preserves the selected representation even if another pass publishes a newer
// version. A failed pin rolls back all snapshot leases acquired by this attempt.
bool SIRFrameExecutionResources::pinSnapshots( const Plan& rPlan, SIRSpan<const uint8_t> rActive ) noexcept
{
	for ( uint32_t iPass = 0; iPass < rPlan.passes().size(); ++iPass ) {
		const Plan::Pass& rPass = rPlan.passes()[iPass];
		for ( uint32_t iAccess = rPass.m_iFirstAccess; iAccess < rPass.m_iFirstAccess + rPass.m_nAccesses; ++iAccess ) {
			const Access& rAccess = rPlan.accesses()[iAccess];
			if ( !rActive[iPass] || !rAccess.isSnapshot() ) {
				continue;
			}

			Grant& rGrant = m_grants[iAccess];
			if ( rAccess.isPrevious() ) {
				if ( m_previousBound && rGrant.lease ) {
					continue;
				}
			} else if ( m_resources.lease( rAccess.m_handle, rPass.m_nGroup, rAccess.version(), rGrant.lease, &rGrant.m_pReadData ) == SIRResourceResult::Ok ) {
				continue;
			}

			// No pass has started yet. Release all frame-entry pins on failure.
			for ( Grant& rPinned : m_grants ) {
				rPinned.lease.reset();
				rPinned.m_pReadData = nullptr;
			}
			return false;
		}
	}

	return true;
}

// Admission reserves every declared resource before the callback is invoked.
// Ordinary reads pin the requested published version; writes reserve exclusive
// staging storage. Frame-entry and producer-specific reads already own a lease
// and must not be rebound to the current version. Busy is retryable backpressure,
// whereas other errors cause failure. All ordinary acquisitions are unwound on
// failed admission to avoid holding part of a multi-resource request indefinitely.
SIRResourceResult SIRFrameExecutionResources::acquire( const Plan& rPlan, uint32_t iPass, BlockedResource& rBlocked ) noexcept
{
	const Plan::Pass& rPass = rPlan.passes()[iPass];
	if ( !rPass.m_nAccesses ) {
		return SIRResourceResult::Ok;
	}
	// Capture invalidation before acquiring any of the producer's input leases.
	for ( uint32_t iAccess = rPass.m_iFirstAccess; rPass.m_bRegenerate && iAccess < rPass.m_iFirstAccess + rPass.m_nAccesses; ++iAccess ) {
		const Access& rAccess = rPlan.accesses()[iAccess];
		if ( rAccess.m_bRegenerateOutput ) {
			m_grants[iAccess].m_expectedInvalidation = m_resources.invalidationRevision( rAccess.m_handle );
		}
	}

	bool bWrites = false;
	SIRResourceResult e = acquireReads( rPlan, rPass, bWrites );
	if ( e == SIRResourceResult::Ok && bWrites ) {
		e = acquireWrites( rPlan, rPass, rBlocked );
	}
	if ( e != SIRResourceResult::Ok ) {
		rollback( rPlan, iPass );
	}
	return e;
}

// Ordinary versioned reads are pinned as a batch under one shared guard.
// Existing snapshot/producer grants are not reacquired or changed.
SIRResourceResult SIRFrameExecutionResources::acquireReads( const Plan& rPlan, const Plan::Pass& rPass, bool& bWrites ) noexcept
{
	SIRReadMostlyScopedLock lock( m_resources.m_mutex );
	for ( uint32_t i = rPass.m_iFirstAccess; i < rPass.m_iFirstAccess + rPass.m_nAccesses; ++i ) {
		const Access& a = rPlan.accesses()[i];
		Grant& g = m_grants[i];
		if ( a.isExclusive() ) {
			if ( a.mode() == Mode::Read ) {
				g.m_pReadData = rPlan.auxiliary()[a.m_nSelector].m_exclusive.m_pData;
			} else {
				g.m_pWriteData = rPlan.auxiliary()[a.m_nSelector].m_exclusive.m_pData;
			}
		} else if ( a.isSnapshot() || a.producer() != UINT32_MAX ) {
			if ( !g.lease ) {
				return SIRResourceResult::Invalid;
			}
		} else if ( a.mode() == Mode::Write ) {
			bWrites = true;
		} else {
			const SIRResourceResult e = m_resources.leaseLocked( { a.m_handle, rPass.m_nGroup, SIRResourceAccess::Read }, a.version(), g.lease, &g.m_pReadData );
			if ( e != SIRResourceResult::Ok ) {
				return e;
			}
		}
	}
	return SIRResourceResult::Ok;
}

// Caller owns the exclusive registry guard. Only not-yet-prepared entries
// are cancelled here; completed factories are rolled back after unlocking.
void SIRFrameExecutionResources::cancelPreparing( const Plan& rPlan, const Plan::Pass& rPass, uint32_t iFirst ) noexcept
{
	for ( uint32_t i = iFirst; i < rPass.m_iFirstAccess + rPass.m_nAccesses; ++i ) {
		Grant& g = m_grants[i];
		if ( g.reserved ) {
			m_resources.cancelLocked( rPlan.accesses()[i].m_handle, g.reservation, rPass.m_nGroup, true );
			g.reserved = false;
			g.reservation = {};
		}
	}
}

SIRResourceResult SIRFrameExecutionResources::acquireWrites( const Plan& rPlan, const Plan::Pass& rPass, BlockedResource& rBlocked ) noexcept
{
	const uint32_t iEnd = rPass.m_iFirstAccess + rPass.m_nAccesses;
	{
		SIRScopedLock<SIRReadMostlyMutex> lock( m_resources.m_mutex );
		for ( uint32_t i = rPass.m_iFirstAccess; i < iEnd; ++i ) {
			const Access& a = rPlan.accesses()[i];
			if ( a.isExclusive() || a.mode() != Mode::Write ) {
				continue;
			}
			Grant& g = m_grants[i];
			const SIRResourceGraph::Factory factory = a.m_nSelector == UINT64_MAX ? nullptr : rPlan.auxiliary()[a.m_nSelector].m_factory.m_pFactory;
			uint64_t nObserved = 0;
			const SIRResourceResult e = m_resources.beginReservation( { a.m_handle, rPass.m_nGroup, SIRResourceAccess::Write }, a.m_pTypeTag, factory, g.reservation, &nObserved );
			if ( e != SIRResourceResult::Ok ) {
				cancelPreparing( rPlan, rPass, rPass.m_iFirstAccess );
				if ( e == SIRResourceResult::Busy ) {
					rBlocked.m_handle = a.m_handle;
					rBlocked.m_nRevision = nObserved;
				}
				return e;
			}
			g.reserved = true;
		}
	}
	// All preparing entries pin their source and staging metadata until the
	// batch finishes. Factories and copies run without the registry guard.
	uint32_t iBuiltEnd = rPass.m_iFirstAccess;
	for ( ; iBuiltEnd < iEnd; ) {
		const uint32_t i = iBuiltEnd++;
		Grant& g = m_grants[i];
		if ( !g.reserved ) {
			continue;
		}
		const Access& a = rPlan.accesses()[i];
		const SIRFrameResourceAccess::FactoryData factory = a.m_nSelector == UINT64_MAX ? SIRFrameResourceAccess::FactoryData{ nullptr, nullptr } : rPlan.auxiliary()[a.m_nSelector].m_factory;
		g.m_pWriteData = m_resources.buildRepresentation( a.m_handle, g.reservation, factory.m_pFactory, factory.m_pContext, a.isModify() );
		if ( !g.m_pWriteData ) {
			break;
		}
	}
	SIRResourceResult e = SIRResourceResult::Ok;
	{
		SIRScopedLock<SIRReadMostlyMutex> lock( m_resources.m_mutex );
		for ( uint32_t i = rPass.m_iFirstAccess; i < iBuiltEnd; ++i ) {
			Grant& g = m_grants[i];
			if ( !g.reserved ) {
				continue;
			}
			const SIRResourceResult eBuilt = m_resources.finishReservationLocked( rPlan.accesses()[i].m_handle, g.reservation, rPass.m_nGroup, g.m_pWriteData );
			if ( eBuilt != SIRResourceResult::Ok ) {
				g.reserved = false;
				g.reservation = {};
				if ( e == SIRResourceResult::Ok ) {
					e = eBuilt;
				}
			}
		}
		if ( e != SIRResourceResult::Ok ) {
			cancelPreparing( rPlan, rPass, iBuiltEnd );
		}
	}
	return e;
}

// Undo only the resources acquired for this admission attempt. Snapshot and
// producer leases have a longer lifetime and must survive a Busy retry; otherwise
// a later attempt could read a different version or lose the producer's output.
void SIRFrameExecutionResources::rollback( const Plan& rPlan, uint32_t index ) noexcept
{
	const Plan::Pass& p = rPlan.passes()[index];
	for ( uint32_t i = p.m_iFirstAccess; i < p.m_iFirstAccess + p.m_nAccesses; ++i ) {
		const Access& a = rPlan.accesses()[i];
		if ( a.isSnapshot() || a.producer() != UINT32_MAX ) {
			continue;
		}
		Grant& g = m_grants[i];
		if ( g.reserved ) {
			m_resources.cancel( a.m_handle, g.reservation, p.m_nGroup );
		}
		g = Grant{};
	}
}

// Clear the pass-local grants and their RAII leases. Failure/cancellation also
// returns any unpublished write reservations; success has already committed
// them. A read moved into the external held pool has no local lease to release.
void SIRFrameExecutionResources::release( const Plan& rPlan, uint32_t index, bool cancel ) noexcept
{
	const Plan::Pass& p = rPlan.passes()[index];
	for ( uint32_t i = p.m_iFirstAccess; i < p.m_iFirstAccess + p.m_nAccesses; ++i ) {
		Grant& g = m_grants[i];
		if ( cancel && g.reserved ) {
			m_resources.cancel( rPlan.accesses()[i].m_handle, g.reservation, p.m_nGroup );
		}
		g = Grant{};
	}
}

bool SIRFrameExecutionResources::hasExternalCompletion( const Plan& rPlan, uint32_t index ) const noexcept
{
	const Plan::Pass& rPass = rPlan.passes()[index];
	for ( uint32_t i = rPass.m_iFirstAccess; i < rPass.m_iFirstAccess + rPass.m_nAccesses; ++i ) {
		for ( uint32_t iDomain = 0; iDomain < DOMAIN_COUNT; ++iDomain ) {
			if ( m_grants[i].m_completion[iDomain] ) {
				return true;
			}
		}
	}
	return false;
}

// Do not publish external writes until every declared completion is satisfied.
// Reserve enough held slots before transferring read leases, so capacity failure
// can defer the entire finalize attempt. Publication descriptors are grouped by
// pass; the registry validates the batch before committing any write.
// Exact producer-reader leases are attached during publication, then their data
// addresses are installed before finish releases dependency edges. This prevents
// subsequent writers from recycling a version before its consumers can run.
// The caller holds the execution lock for external-completion work only.
bool SIRFrameExecutionResources::finalize( const Plan& rPlan, uint32_t index, SIRSpan<const uint8_t> rActive, bool& rSuccess ) noexcept
{
	const Plan::Pass& p = rPlan.passes()[index];
	// External completion is the only path requiring the retained-lease lock.
	// Every ordinary pass has a disjoint publication scratch slice.
	const bool bExternal = hasExternalCompletion( rPlan, index );
	if ( bExternal ) {
		uint32_t nNeeded = 0;
		for ( uint32_t i = p.m_iFirstAccess; i < p.m_iFirstAccess + p.m_nAccesses; ++i ) {
			Grant& g = m_grants[i];
			if ( completed( g ) ) {
				continue;
			}
			if ( g.reserved ) {
				return false;
			}
			if ( g.lease ) {
				++nNeeded;
			}
		}
		if ( nNeeded > m_freeHeld.size() ) {
			return false;
		}
	}
	uint32_t nPublications = 0;
	for ( uint32_t i = p.m_iFirstAccess; i < p.m_iFirstAccess + p.m_nAccesses; ++i ) {
		Grant& g = m_grants[i];
		if ( bExternal && g.lease && !completed( g ) ) {
			holdLease( g );
		}
		if ( rSuccess && g.reserved ) {
			const SIRFrameExecutionPlan::ReaderRange& rRange = rPlan.readerRange( i );
			uint32_t iReader = rRange.m_first;
			for ( uint32_t reader = rPlan.readerHead( i ); reader != UINT32_MAX; reader = rPlan.readerNext( reader ) ) {
				if ( rActive[rPlan.readerOwner( reader )] ) {
					m_readers[iReader++] = { { rPlan.accesses()[reader].m_handle, rPlan.passes()[rPlan.readerOwner( reader )].m_nGroup, SIRResourceAccess::Read }, &m_grants[reader].lease };
				}
			}
			SIRResourceLease *pHistory = nullptr;
			if ( !m_historyOutputs.empty() && m_exportOutputs[i] ) {
				pHistory = &m_historyOutputs[i].m_lease;
			}
			m_publications[p.m_iFirstAccess + nPublications++] = {
				rPlan.accesses()[i].m_handle, g.reservation, p.m_nGroup, pHistory, iReader != rRange.m_first ? m_readers.data() + rRange.m_first : nullptr, iReader - rRange.m_first,
				g.m_expectedInvalidation };
		}
	}
	if ( nPublications && m_resources.publishBatch( SIRSpan<const SIRResourceGraph::Publication>( m_publications.data() + p.m_iFirstAccess, nPublications ) ) != SIRResourceResult::Ok ) {
		rSuccess = false;
	}
	if ( rSuccess ) {
		for ( uint32_t i = p.m_iFirstAccess; i < p.m_iFirstAccess + p.m_nAccesses; ++i ) {
			if ( !m_grants[i].reserved ) {
				continue;
			}
			for ( uint32_t reader = rPlan.readerHead( i ); reader != UINT32_MAX; reader = rPlan.readerNext( reader ) ) {
				if ( rActive[rPlan.readerOwner( reader )] ) {
					m_grants[reader].m_pReadData = m_grants[i].m_pWriteData;
				}
			}
		}
	}
	release( rPlan, index, !rSuccess );
	return true;
}

// Transfer ownership of an existing lease into a fixed held slot. Insert one
// ordered event per outstanding completion domain. The slot is recycled only
// after the final domain bit is cleared; CPU-frame retirement alone cannot
// invalidate the externally retained representation.
void SIRFrameExecutionResources::holdLease( Grant& rGrant ) noexcept
{
	const uint32_t iSlot = m_freeHeld.back();
	m_freeHeld.pop_back();
	Held& rHeld = m_held[iSlot];
	rHeld.m_lease = std::move( rGrant.lease );
	rHeld.m_pendingDomains = 0;
	for ( uint32_t iDomain = 0; iDomain < DOMAIN_COUNT; ++iDomain ) {
		const uint64_t nValue = rGrant.m_completion[iDomain];
		if ( nValue <= m_completed.values[iDomain] ) {
			continue;
		}
		rHeld.m_pendingDomains |= uint32_t( 1 ) << iDomain;
		// Each domain can hold at most one event per retained lease slot.
		if ( !m_completionQueues[iDomain].push( CompletionEvent{ nValue, iSlot } ) ) {
			SIR_CHECK( false );
			std::abort();
		}
	}
	++m_heldCount;
}

void SIRFrameExecutionResources::resetHistory( void ) noexcept
{
	m_previousBound = false;
	for ( HistoryOutput& rOutput : m_historyOutputs ) {
		rOutput.m_lease.reset();
		rOutput.m_handle = {};
	}
}

// Export only resources declared as previous-frame inputs by this plan. The
// last active writer is the frame's output; earlier intermediate versions can
// be reclaimed normally. Publication transfers a pin directly into that slot.
bool SIRFrameExecutionResources::prepareHistory( const Plan& rPlan, SIRSpan<const uint8_t> rActive ) noexcept
{
	if ( m_historyOutputs.empty() ) {
		return true;
	}
	for ( uint8_t& rExport : m_exportOutputs ) {
		rExport = 0;
	}
	for ( const Access& rInput : rPlan.accesses() ) {
		if ( !rInput.isPrevious() ) {
			continue;
		}
		uint32_t iOutput = UINT32_MAX;
		for ( uint32_t iPass = 0; iPass < rPlan.passes().size(); ++iPass ) {
			const Plan::Pass& rPass = rPlan.passes()[iPass];
			if ( !rActive[iPass] ) {
				continue;
			}
			for ( uint32_t i = rPass.m_iFirstAccess; i < rPass.m_iFirstAccess + rPass.m_nAccesses; ++i ) {
				const Access& rAccess = rPlan.accesses()[i];
				if ( rAccess.mode() == Mode::Write && rAccess.m_handle == rInput.m_handle ) {
					iOutput = i;
				}
			}
		}
		if ( iOutput == UINT32_MAX ) {
			return false;
		}
		m_exportOutputs[iOutput] = 1;
		m_historyOutputs[iOutput].m_handle = rInput.m_handle;
	}
	return true;
}

bool SIRFrameExecutionResources::completed( const Grant& rGrant ) const noexcept
{
	for ( uint32_t iDomain = 0; iDomain < DOMAIN_COUNT; ++iDomain ) {
		if ( rGrant.m_completion[iDomain] > m_completed.values[iDomain] ) {
			return false;
		}
	}
	return true;
}

SIRFrameExecutionResources::Completion SIRFrameExecutionResources::requiredWrites( const Plan& rPlan, uint32_t iPass ) const noexcept
{
	const Plan::Pass& rPass = rPlan.passes()[iPass];
	Completion required{};
	for ( uint32_t i = rPass.m_iFirstAccess; i < rPass.m_iFirstAccess + rPass.m_nAccesses; ++i ) {
		const Grant& rGrant = m_grants[i];
		if ( !rGrant.reserved ) {
			continue;
		}
		for ( uint32_t iDomain = 0; iDomain < DOMAIN_COUNT; ++iDomain ) {
			required.values[iDomain] = std::max( required.values[iDomain], rGrant.m_completion[iDomain] );
		}
	}
	return required;
}

// Advance one observed timeline and release only pins whose last requirement
// has completed. The graph separately wakes deferred write publications.
bool SIRFrameExecutionResources::advance( SIRCompletionDomain domain, uint64_t value ) noexcept
{
	const uint32_t iDomain = static_cast<uint32_t>( domain );
	if ( iDomain >= DOMAIN_COUNT || value < m_completed.values[iDomain] ) {
		return false;
	}
	m_completed.values[iDomain] = value;
	SIRPriorityQueue<CompletionEvent, CompletionEarlier>& rQueue = m_completionQueues[iDomain];
	while ( !rQueue.empty() ) {
		const CompletionEvent event = *rQueue.top();
		if ( event.m_value > value ) {
			break;
		}
		rQueue.pop();
		Held& rHeld = m_held[event.m_slot];
		rHeld.m_pendingDomains &= ~( uint32_t( 1 ) << iDomain );
		if ( !rHeld.m_pendingDomains ) {
			rHeld.m_lease.reset();
			m_freeHeld.emplace_back( event.m_slot );
			--m_heldCount;
		}
	}
	return true;
}

bool SIRFrameExecutionResources::CompletionEarlier::operator()( const CompletionEvent& rLeft, const CompletionEvent& rRight ) const noexcept
{
	return rLeft.m_value > rRight.m_value;
}

uint64_t SIRFrameExecutionResources::completedValue( uint32_t iDomain ) const noexcept
{
	return m_completed.values[iDomain];
}

bool SIRFrameExecutionResources::hasRetained( void ) const noexcept
{
	return m_heldCount != 0;
}

bool SIRFrameExecutionResources::isExported( uint32_t iAccess ) const noexcept
{
	return iAccess < m_exportOutputs.size() && m_exportOutputs[iAccess];
}

SIRSpan<SIRFrameExecutionResources::HistoryOutput> SIRFrameExecutionResources::history( void ) noexcept
{
	return SIRSpan<HistoryOutput>( m_historyOutputs.data(), m_historyOutputs.size() );
}

SIRSpan<const SIRFrameExecutionResources::HistoryOutput> SIRFrameExecutionResources::history( void ) const noexcept
{
	return SIRSpan<const HistoryOutput>( m_historyOutputs.data(), m_historyOutputs.size() );
}

bool SIRFrameExecutionResources::hasLease( uint32_t iAccess ) const noexcept
{
	return bool( m_grants[iAccess].lease );
}

bool SIRFrameExecutionResources::bindPrevious( const Access& rAccess, SIRResourceGraph::Group nGroup, uint32_t iAccess, uint64_t nVersion ) noexcept
{
	Grant& rGrant = m_grants[iAccess];
	return m_resources.lease( rAccess.m_handle, nGroup, nVersion, rGrant.lease, &rGrant.m_pReadData ) == SIRResourceResult::Ok;
}

void SIRFrameExecutionResources::markPreviousBound( void ) noexcept
{
	m_previousBound = true;
}

void SIRFrameExecutionResources::bindContext( SIRExecutionContext& rContext, const Plan& rPlan, uint32_t iPass, void *pScratch ) noexcept
{
	const Plan::Pass& rPass = rPlan.passes()[iPass];
	rContext.m_pAccesses = rPass.m_nAccesses ? rPlan.accesses().data() + rPass.m_iFirstAccess : nullptr;
	rContext.m_pAuxiliary = rPlan.auxiliary().data();
	rContext.m_pGrants = rPass.m_nAccesses ? m_grants.data() + rPass.m_iFirstAccess : nullptr;
	rContext.m_nAccesses = rPass.m_nAccesses;
	rContext.m_pScratch = rPass.m_nScratchBytes ? static_cast<uint8_t *>( pScratch ) + rPass.m_nScratchOffset : nullptr;
}

const void *SIRExecutionContext::lookupRead( uint32_t iIndex, const void *pTag ) const noexcept
{
	if ( iIndex >= m_nAccesses ) {
		return nullptr;
	}
	const SIRCompiledFrameResourceAccess& rAccess = m_pAccesses[iIndex];
	if ( rAccess.mode() != SIRFrameAccessMode::Read || rAccess.isRange() || rAccess.m_pTypeTag != pTag ) {
		return nullptr;
	}
	return m_pGrants[iIndex].m_pReadData;
}

void *SIRExecutionContext::lookupWrite( uint32_t iIndex, const void *pTag ) noexcept
{
	if ( iIndex >= m_nAccesses ) {
		return nullptr;
	}
	const SIRCompiledFrameResourceAccess& rAccess = m_pAccesses[iIndex];
	if ( rAccess.mode() != SIRFrameAccessMode::Write || rAccess.isRange() || rAccess.m_pTypeTag != pTag ) {
		return nullptr;
	}
	return m_pGrants[iIndex].m_pWriteData;
}

uint32_t SIRExecutionContext::accessCount( void ) const noexcept
{
	return m_nAccesses;
}

bool SIRExecutionContext::isReplacementWrite( uint32_t iIndex ) const noexcept
{
	return canRetain( iIndex, SIRFrameAccessMode::Write ) && !m_pAccesses[iIndex].isModify();
}

bool SIRExecutionContext::canRetain( uint32_t iIndex, SIRFrameAccessMode eMode ) const noexcept
{
	if ( iIndex >= m_nAccesses || m_pAccesses[iIndex].mode() != eMode ) {
		return false;
	}

	const SIRFrameResourceGrant& rGrant = m_pGrants[iIndex];
	return eMode == SIRFrameAccessMode::Read ? bool( rGrant.lease ) : rGrant.reserved;
}

bool SIRExecutionContext::retainForGPU( uint32_t iIndex, uint64_t nCompletion ) noexcept
{
	return retainUntil( iIndex, SIRCompletionDomain::Graphics, nCompletion );
}

bool SIRExecutionContext::retainUntil( uint32_t iIndex, SIRCompletionDomain eDomain, uint64_t nCompletion ) noexcept
{
	const uint32_t iDomain = static_cast<uint32_t>( eDomain );
	if ( iIndex >= m_nAccesses || iDomain >= static_cast<uint32_t>( SIRCompletionDomain::Count ) || !nCompletion ) {
		return false;
	}
	SIRFrameResourceGrant& rGrant = m_pGrants[iIndex];
	if ( !rGrant.lease && !rGrant.reserved ) {
		return false;
	}
	rGrant.m_completion[iDomain] = std::max( rGrant.m_completion[iDomain], nCompletion );
	return true;
}

void *SIRExecutionContext::scratch( void ) noexcept
{
	return m_pScratch;
}

SIRSpan<const uint8_t> SIRExecutionContext::readRange( uint32_t iIndex ) const noexcept
{
	if ( iIndex >= m_nAccesses ) {
		return {};
	}
	const SIRCompiledFrameResourceAccess& rAccess = m_pAccesses[iIndex];
	const void *pData = m_pGrants[iIndex].m_pReadData;
	if ( !rAccess.isRange() || rAccess.mode() != SIRFrameAccessMode::Read || !pData ) {
		return {};
	}
	return SIRSpan<const uint8_t>( static_cast<const uint8_t *>( pData ) + m_pAuxiliary[rAccess.m_nSelector].m_exclusive.m_range.m_offset,
								   m_pAuxiliary[rAccess.m_nSelector].m_exclusive.m_range.m_size );
}

SIRSpan<uint8_t> SIRExecutionContext::writeRange( uint32_t iIndex ) noexcept
{
	if ( iIndex >= m_nAccesses ) {
		return {};
	}
	const SIRCompiledFrameResourceAccess& rAccess = m_pAccesses[iIndex];
	void *pData = m_pGrants[iIndex].m_pWriteData;
	if ( !rAccess.isRange() || rAccess.mode() != SIRFrameAccessMode::Write || !pData ) {
		return {};
	}
	return SIRSpan<uint8_t>( static_cast<uint8_t *>( pData ) + m_pAuxiliary[rAccess.m_nSelector].m_exclusive.m_range.m_offset,
							 m_pAuxiliary[rAccess.m_nSelector].m_exclusive.m_range.m_size );
}
