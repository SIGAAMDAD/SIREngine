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

#include <Streaming/SIRStreamingProviderBridge.h>

#include <limits.h>
#include <new>

struct SIRStreamingBridgeSlot
{
	uint32_t nTicketGeneration;
	bool bPrepareOutstanding;
	bool bCancelSent;
	bool bActivateOutstanding;
	bool bRetireOutstanding;
};

SIRStreamingProviderBridge::SIRStreamingProviderBridge( void ) noexcept
	: m_pCoordinator( nullptr ),
	  m_pSlots( nullptr ),
	  m_Callbacks{},
	  m_nCapacity( 0 ),
	  m_iNextSlot( 0 ),
	  m_bInitialized( false )
{
}

uint64_t SIRStreamingProviderBridge::requiredBytes( uint32_t nCapacity ) noexcept
{
	return static_cast<uint64_t>( nCapacity ) * sizeof( SIRStreamingBridgeSlot );
}

SIRStreamingResult SIRStreamingProviderBridge::initialize(
	SIRStreamingCoordinator *pCoordinator,
	void *pStorage,
	uint64_t nStorageBytes,
	const SIRStreamingProviderCallbacks& callbacks
) noexcept
{
	if ( m_bInitialized || pCoordinator == nullptr || pStorage == nullptr ) {
		return SIRStreamingResult::StreamingInvalidArgument;
	}
	if ( callbacks.pBeginPrepare == nullptr || callbacks.pCancelPrepare == nullptr ) {
		return SIRStreamingResult::StreamingInvalidArgument;
	}
	if ( callbacks.pBeginActivate == nullptr || callbacks.pBeginRetire == nullptr ) {
		return SIRStreamingResult::StreamingInvalidArgument;
	}

	const SIRStreamingStats stats = pCoordinator->getStats();
	const bool bRunning = stats.nPreparing != 0 || stats.nPrepared != 0 || stats.nActive != 0;
	const bool bRetiring = stats.nRetiring != 0 || stats.nFailed != 0;
	if ( stats.nCapacity == 0 || bRunning || bRetiring ) {
		return SIRStreamingResult::StreamingInvalidArgument;
	}

	const uint64_t nRequired = requiredBytes( stats.nCapacity );
	if ( nRequired > SIZE_MAX || nStorageBytes < nRequired || ( reinterpret_cast<uintptr_t>( pStorage ) % alignof( SIRStreamingBridgeSlot ) ) != 0 ) {
		return SIRStreamingResult::StreamingInvalidArgument;
	}

	m_pSlots = static_cast<SIRStreamingBridgeSlot *>( pStorage );
	for ( uint32_t iSlot = 0; iSlot < stats.nCapacity; ++iSlot ) {
		new ( m_pSlots + iSlot ) SIRStreamingBridgeSlot{};
	}

	m_pCoordinator = pCoordinator;
	m_Callbacks = callbacks;
	m_nCapacity = stats.nCapacity;
	m_iNextSlot = 0;
	m_bInitialized = true;
	return SIRStreamingResult::StreamingOk;
}

SIRStreamingResult SIRStreamingProviderBridge::shutdown( void ) noexcept
{
	if ( !m_bInitialized ) {
		return SIRStreamingResult::StreamingNotReady;
	}
	if ( m_pCoordinator->getStats().nOccupied != 0 ) {
		return SIRStreamingResult::StreamingBusy;
	}
	for ( uint32_t iSlot = 0; iSlot < m_nCapacity; ++iSlot ) {
		const SIRStreamingBridgeSlot& slot = m_pSlots[iSlot];
		if ( slot.bPrepareOutstanding || slot.bActivateOutstanding || slot.bRetireOutstanding ) {
			return SIRStreamingResult::StreamingBusy;
		}
	}

	m_pCoordinator = nullptr;
	m_pSlots = nullptr;
	m_Callbacks = {};
	m_nCapacity = 0;
	m_iNextSlot = 0;
	m_bInitialized = false;
	return SIRStreamingResult::StreamingOk;
}

bool SIRStreamingProviderBridge::hasValidEntry( SIRStreamingTicket ticket ) const noexcept
{
	if ( !m_bInitialized || ticket.nSlot >= m_nCapacity ) {
		return false;
	}
	return m_pSlots[ticket.nSlot].nTicketGeneration == ticket.nGeneration && ticket.nGeneration != 0;
}

SIRStreamingResult SIRStreamingProviderBridge::beginRetirement(
	SIRStreamingTicket ticket,
	SIRStreamingBridgeSlot& slot,
	SIRStreamingBridgeStats& stats
) noexcept
{
	if ( slot.bActivateOutstanding || slot.bPrepareOutstanding ) {
		++stats.nDeferred;
		return SIRStreamingResult::StreamingBusy;
	}
	if ( !m_Callbacks.pBeginRetire( m_Callbacks.pContext, ticket ) ) {
		++stats.nDeferred;
		return SIRStreamingResult::StreamingBusy;
	}

	const SIRStreamingResult eResult = m_pCoordinator->advance( ticket, SIRStreamingStage::StreamingStageRetiring );
	if ( eResult == SIRStreamingResult::StreamingOk ) {
		slot.bRetireOutstanding = true;
		++stats.nRetirementDispatched;
	}
	return eResult;
}

void SIRStreamingProviderBridge::processSlot( SIRStreamingTicket ticket, const SIRStreamingSnapshot& snapshot, SIRStreamingBridgeStats& stats ) noexcept
{
	SIRStreamingBridgeSlot& slot = m_pSlots[ticket.nSlot];
	if ( slot.nTicketGeneration != ticket.nGeneration ) {
		// A caller that bypasses this bridge cannot erase outstanding provider
		// ownership merely by recycling a coordinator ticket.
		if ( slot.bPrepareOutstanding || slot.bActivateOutstanding || slot.bRetireOutstanding ) {
			++stats.nDeferred;
			return;
		}
		slot = {};
		slot.nTicketGeneration = ticket.nGeneration;
	}

	if ( snapshot.eStage == SIRStreamingStage::StreamingStageQueued ) {
		if ( !m_Callbacks.pBeginPrepare( m_Callbacks.pContext, ticket, &snapshot.demand ) ) {
			++stats.nDeferred;
			return;
		}
		if ( m_pCoordinator->advance( ticket, SIRStreamingStage::StreamingStagePreparing ) == SIRStreamingResult::StreamingOk ) {
			slot.bPrepareOutstanding = true;
			++stats.nPrepareDispatched;
		}
		return;
	}

	if ( snapshot.eStage == SIRStreamingStage::StreamingStagePreparing ) {
		if ( snapshot.bCancellationRequested && !slot.bCancelSent ) {
			if ( m_Callbacks.pCancelPrepare( m_Callbacks.pContext, ticket ) ) {
				slot.bCancelSent = true;
				++stats.nCancellationDispatched;
			} else {
				++stats.nDeferred;
			}
		}
		return;
	}

	if ( snapshot.eStage == SIRStreamingStage::StreamingStagePrepared ) {
		if ( snapshot.bCancellationRequested ) {
			beginRetirement( ticket, slot, stats );
			return;
		}
		if ( snapshot.demand.eTarget == SIRStreamingTarget::StreamingTargetActive && !slot.bActivateOutstanding ) {
			if ( m_Callbacks.pBeginActivate( m_Callbacks.pContext, ticket ) ) {
				slot.bActivateOutstanding = true;
				++stats.nActivationDispatched;
			} else {
				++stats.nDeferred;
			}
		}
		return;
	}

	if ( snapshot.eStage == SIRStreamingStage::StreamingStageActive && snapshot.bCancellationRequested ) {
		beginRetirement( ticket, slot, stats );
		return;
	}
	if ( snapshot.eStage == SIRStreamingStage::StreamingStageFailed ) {
		beginRetirement( ticket, slot, stats );
	}
}

SIRStreamingResult SIRStreamingProviderBridge::pump( uint32_t nMaximumSlots, SIRStreamingBridgeStats *pStats ) noexcept
{
	if ( !m_bInitialized ) {
		return SIRStreamingResult::StreamingNotReady;
	}
	if ( nMaximumSlots == 0 || pStats == nullptr ) {
		return SIRStreamingResult::StreamingInvalidArgument;
	}

	SIRStreamingBridgeStats stats{};
	const uint32_t nVisits = nMaximumSlots < m_nCapacity ? nMaximumSlots : m_nCapacity;
	for ( uint32_t iVisit = 0; iVisit < nVisits; ++iVisit ) {
		SIRStreamingTicket ticket{};
		SIRStreamingSnapshot snapshot{};
		const SIRStreamingResult eQuery = m_pCoordinator->querySlot( m_iNextSlot, &ticket, &snapshot );
		m_iNextSlot = m_iNextSlot + 1U == m_nCapacity ? 0U : m_iNextSlot + 1U;
		++stats.nVisited;
		if ( eQuery == SIRStreamingResult::StreamingOk ) {
			processSlot( ticket, snapshot, stats );
		}
	}

	*pStats = stats;
	return SIRStreamingResult::StreamingOk;
}

SIRStreamingResult SIRStreamingProviderBridge::acknowledgePrepared( SIRStreamingTicket ticket, bool bSucceeded ) noexcept
{
	if ( !hasValidEntry( ticket ) ) {
		return SIRStreamingResult::StreamingStaleTicket;
	}
	SIRStreamingBridgeSlot& slot = m_pSlots[ticket.nSlot];
	if ( !slot.bPrepareOutstanding ) {
		return SIRStreamingResult::StreamingInvalidTransition;
	}

	SIRStreamingSnapshot snapshot{};
	if ( m_pCoordinator->query( ticket, &snapshot ) != SIRStreamingResult::StreamingOk ) {
		return SIRStreamingResult::StreamingStaleTicket;
	}
	if ( snapshot.eStage != SIRStreamingStage::StreamingStagePreparing ) {
		return SIRStreamingResult::StreamingInvalidTransition;
	}

	const SIRStreamingStage eNext = bSucceeded ? SIRStreamingStage::StreamingStagePrepared : SIRStreamingStage::StreamingStageFailed;
	const SIRStreamingResult eResult = m_pCoordinator->advance( ticket, eNext );
	if ( eResult == SIRStreamingResult::StreamingOk ) {
		slot.bPrepareOutstanding = false;
	}
	return eResult;
}

SIRStreamingResult SIRStreamingProviderBridge::acknowledgeActivated( SIRStreamingTicket ticket, bool bSucceeded ) noexcept
{
	if ( !hasValidEntry( ticket ) ) {
		return SIRStreamingResult::StreamingStaleTicket;
	}
	SIRStreamingBridgeSlot& slot = m_pSlots[ticket.nSlot];
	if ( !slot.bActivateOutstanding ) {
		return SIRStreamingResult::StreamingInvalidTransition;
	}

	SIRStreamingSnapshot snapshot{};
	if ( m_pCoordinator->query( ticket, &snapshot ) != SIRStreamingResult::StreamingOk ) {
		return SIRStreamingResult::StreamingStaleTicket;
	}
	if ( snapshot.eStage != SIRStreamingStage::StreamingStagePrepared ) {
		return SIRStreamingResult::StreamingInvalidTransition;
	}

	// An activation may finish after cancellation or target downgrade.
	// The backend must retire its activated representation before this unit
	// can be prepared again at the weaker target state.
	if ( bSucceeded && snapshot.demand.eTarget != SIRStreamingTarget::StreamingTargetActive ) {
		const SIRStreamingResult eCancel = m_pCoordinator->cancel( ticket );
		if ( eCancel != SIRStreamingResult::StreamingOk ) {
			return eCancel;
		}
		slot.bActivateOutstanding = false;
		return SIRStreamingResult::StreamingOk;
	}
	if ( bSucceeded && snapshot.bCancellationRequested ) {
		slot.bActivateOutstanding = false;
		return SIRStreamingResult::StreamingOk;
	}
	const SIRStreamingStage eNext = bSucceeded ? SIRStreamingStage::StreamingStageActive : SIRStreamingStage::StreamingStageFailed;
	const SIRStreamingResult eResult = m_pCoordinator->advance( ticket, eNext );
	if ( eResult == SIRStreamingResult::StreamingOk ) {
		slot.bActivateOutstanding = false;
	}
	return eResult;
}

SIRStreamingResult SIRStreamingProviderBridge::acknowledgeRetired( SIRStreamingTicket ticket ) noexcept
{
	if ( !hasValidEntry( ticket ) ) {
		return SIRStreamingResult::StreamingStaleTicket;
	}
	SIRStreamingBridgeSlot& slot = m_pSlots[ticket.nSlot];
	if ( !slot.bRetireOutstanding ) {
		return SIRStreamingResult::StreamingInvalidTransition;
	}

	SIRStreamingSnapshot snapshot{};
	if ( m_pCoordinator->query( ticket, &snapshot ) != SIRStreamingResult::StreamingOk ) {
		return SIRStreamingResult::StreamingStaleTicket;
	}
	if ( snapshot.eStage != SIRStreamingStage::StreamingStageRetiring ) {
		return SIRStreamingResult::StreamingInvalidTransition;
	}

	const SIRStreamingResult eResult = m_pCoordinator->advance( ticket, SIRStreamingStage::StreamingStageEmpty );
	if ( eResult == SIRStreamingResult::StreamingOk ) {
		slot = {};
	}
	return eResult;
}
