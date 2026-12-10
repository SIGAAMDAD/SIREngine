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

#include <Scripting/Core/SIRScriptOptimizationCoordinator.h>

SIRScriptOptimizationCoordinator::SIRScriptOptimizationCoordinator( void ) noexcept
	: m_Transport{},
	  m_pSource( nullptr ),
	  m_pManager( nullptr ),
	  m_OwnerThread( SIRThread::currentThreadId() ),
	  m_nNextJobId( 0 ),
	  m_nNextSequence( 0 ),
	  m_szJobs{},
	  m_bConfigured( false ),
	  m_bRunning( false ),
	  m_bInCallback( false )
{
}

SIRScriptOptimizationCoordinator::~SIRScriptOptimizationCoordinator( void ) noexcept
{
	static_cast<void>( shutdown() );
}

uint32_t SIRScriptOptimizationCoordinator::nextGeneration( uint32_t nGeneration ) noexcept
{
	++nGeneration;
	return nGeneration == 0 ? 1 : nGeneration;
}

bool SIRScriptOptimizationCoordinator::isOwnerThread( void ) const noexcept
{
	return SIRThread::isCurrentThread( m_OwnerThread );
}

int32_t SIRScriptOptimizationCoordinator::resolve( SIRScriptOptimizationJobHandle handle ) const noexcept
{
	if ( handle.nSlot == 0 || handle.nSlot > MAX_JOBS ) {
		return -1;
	}
	const SIRScriptOptimizationJobSlot& slot = m_szJobs[handle.nSlot - 1];
	return slot.bOccupied && slot.nGeneration == handle.nGeneration ? static_cast<int32_t>( handle.nSlot - 1 ) : -1;
}

int32_t SIRScriptOptimizationCoordinator::findByJobId( uint64_t nJobId ) const noexcept
{
	for ( uint32_t i = 0; i < MAX_JOBS; ++i ) {
		if ( m_szJobs[i].bOccupied && m_szJobs[i].info.nJobId == nJobId && m_szJobs[i].info.bAwaitingReply ) {
			return static_cast<int32_t>( i );
		}
	}
	return -1;
}

SIRScriptResult SIRScriptOptimizationCoordinator::configure(
	const SIRScriptOptimizationTransportAPI& transport,
	SIRScriptCachedProgramSource *pSource,
	SIRScriptCodeManager *pManager
) noexcept
{
	if ( !isOwnerThread() || m_bInCallback ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( m_bConfigured ) {
		return SIRScriptResult::ScriptWrongState;
	}
	if ( transport.nABIRevision != SIR_SCRIPT_OPT_TRANSPORT_ABI_REVISION || transport.pStart == nullptr || transport.pStop == nullptr ||
		 transport.pSend == nullptr || transport.pReceive == nullptr || pSource == nullptr || pManager == nullptr ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	m_Transport = transport;
	m_pSource = pSource;
	m_pManager = pManager;
	m_bConfigured = true;
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptOptimizationCoordinator::start( void ) noexcept
{
	if ( !isOwnerThread() || m_bInCallback ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( !m_bConfigured || m_bRunning ) {
		return SIRScriptResult::ScriptWrongState;
	}
	m_bInCallback = true;
	const SIRScriptResult eResult = m_Transport.pStart( m_Transport.pUser );
	m_bInCallback = false;
	if ( eResult == SIRScriptResult::ScriptOk ) {
		m_bRunning = true;
	}
	return eResult;
}

SIRScriptResult SIRScriptOptimizationCoordinator::submit(
	const SIRScriptOptimizationRequest& request,
	bool bActivate,
	SIRScriptOptimizationJobHandle *pHandle
) noexcept
{
	if ( !isOwnerThread() || m_bInCallback ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( !m_bConfigured || !m_bRunning ) {
		return SIRScriptResult::ScriptWrongState;
	}
	if ( pHandle == nullptr || request.nJobId != 0 || m_nNextJobId == UINT64_MAX || m_nNextSequence == UINT64_MAX ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	int32_t iFree = -1;
	for ( uint32_t i = 0; i < MAX_JOBS; ++i ) {
		if ( !m_szJobs[i].bOccupied ) {
			iFree = static_cast<int32_t>( i );
			break;
		}
	}
	if ( iFree < 0 ) {
		return SIRScriptResult::ScriptCapacityExceeded;
	}
	SIRScriptOptimizationRequest prepared = request;
	prepared.nJobId = m_nNextJobId + 1;
	uint8_t szWire[SIRScriptOptimizationProtocol::REQUEST_BYTES];
	memset( szWire, 0, sizeof( szWire ) );
	const SIRScriptResult eValid = SIRScriptOptimizationProtocol::encodeRequest( prepared, szWire );
	if ( eValid != SIRScriptResult::ScriptOk ) {
		return eValid;
	}
	m_nNextJobId = prepared.nJobId;
	SIRScriptOptimizationJobSlot& slot = m_szJobs[iFree];
	slot.nGeneration = nextGeneration( slot.nGeneration );
	slot.nSequence = ++m_nNextSequence;
	slot.request = prepared;
	slot.info = { prepared.nJobId, SIRScriptOptimizationJobState::ScriptJobQueued, SIRScriptResult::ScriptBusy, {}, {}, false };
	slot.bOccupied = true;
	slot.bActivate = bActivate;
	*pHandle = { static_cast<uint32_t>( iFree ) + 1, slot.nGeneration };
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptOptimizationCoordinator::cancel( SIRScriptOptimizationJobHandle handle ) noexcept
{
	if ( !isOwnerThread() || m_bInCallback ) {
		return SIRScriptResult::ScriptBusy;
	}
	const int32_t iSlot = resolve( handle );
	if ( iSlot < 0 ) {
		return SIRScriptResult::ScriptInvalidHandle;
	}
	SIRScriptOptimizationJobInfo& info = m_szJobs[iSlot].info;
	if ( info.eState != SIRScriptOptimizationJobState::ScriptJobQueued && info.eState != SIRScriptOptimizationJobState::ScriptJobInFlight ) {
		return SIRScriptResult::ScriptWrongState;
	}
	// A dispatched cancellation is a tombstone until its late reply is drained
	// or the worker terminates. Never recycle that slot/id prematurely.
	info.eState = SIRScriptOptimizationJobState::ScriptJobCanceled;
	info.eResult = SIRScriptResult::ScriptBusy;
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptOptimizationCoordinator::query( SIRScriptOptimizationJobHandle handle, SIRScriptOptimizationJobInfo *pInfo ) const noexcept
{
	if ( !isOwnerThread() || m_bInCallback ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( pInfo == nullptr ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	const int32_t iSlot = resolve( handle );
	if ( iSlot < 0 ) {
		return SIRScriptResult::ScriptInvalidHandle;
	}
	*pInfo = m_szJobs[iSlot].info;
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptOptimizationCoordinator::release( SIRScriptOptimizationJobHandle handle ) noexcept
{
	if ( !isOwnerThread() || m_bInCallback ) {
		return SIRScriptResult::ScriptBusy;
	}
	const int32_t iSlot = resolve( handle );
	if ( iSlot < 0 ) {
		return SIRScriptResult::ScriptInvalidHandle;
	}
	SIRScriptOptimizationJobSlot& slot = m_szJobs[iSlot];
	if ( slot.info.bAwaitingReply || slot.info.eState == SIRScriptOptimizationJobState::ScriptJobQueued ||
		 slot.info.eState == SIRScriptOptimizationJobState::ScriptJobInFlight ) {
		return SIRScriptResult::ScriptWrongState;
	}
	// Successful artifact ownership was transferred into source/code manager.
	// The caller owns their published code handle, not the job record.
	slot.request = {};
	slot.info = {};
	slot.bOccupied = false;
	return SIRScriptResult::ScriptOk;
}

void SIRScriptOptimizationCoordinator::failJob( SIRScriptOptimizationJobSlot& slot, SIRScriptResult eResult ) noexcept
{
	slot.info.eResult = eResult;
	slot.info.eState = SIRScriptOptimizationJobState::ScriptJobFailed;
	slot.info.bAwaitingReply = false;
}

void SIRScriptOptimizationCoordinator::failWorker( void ) noexcept
{
	if ( m_bRunning ) {
		m_bInCallback = true;
		m_Transport.pStop( m_Transport.pUser );
		m_bInCallback = false;
		m_bRunning = false;
	}
	for ( uint32_t i = 0; i < MAX_JOBS; ++i ) {
		SIRScriptOptimizationJobSlot& slot = m_szJobs[i];
		if ( !slot.bOccupied ) {
			continue;
		}
		if ( slot.info.eState == SIRScriptOptimizationJobState::ScriptJobInFlight ) {
			failJob( slot, SIRScriptResult::ScriptBackendFailure );
		} else if ( slot.info.eState == SIRScriptOptimizationJobState::ScriptJobCanceled ) {
			slot.info.bAwaitingReply = false;
		}
	}
}

SIRScriptResult SIRScriptOptimizationCoordinator::workerFailed( void ) noexcept
{
	if ( !isOwnerThread() || m_bInCallback ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( !m_bConfigured ) {
		return SIRScriptResult::ScriptWrongState;
	}
	failWorker();
	return SIRScriptResult::ScriptOk;
}

// Explicit retries must happen after the old transport is stopped. Its
// previous receive queue is discarded on stop, and wire IDs never repeat.
SIRScriptResult SIRScriptOptimizationCoordinator::retryFailed( SIRScriptOptimizationJobHandle handle ) noexcept
{
	if ( !isOwnerThread() || m_bInCallback ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( !m_bConfigured || m_bRunning ) {
		return SIRScriptResult::ScriptWrongState;
	}
	const int32_t iSlot = resolve( handle );
	if ( iSlot < 0 ) {
		return SIRScriptResult::ScriptInvalidHandle;
	}
	SIRScriptOptimizationJobSlot& slot = m_szJobs[iSlot];
	if ( slot.info.eState != SIRScriptOptimizationJobState::ScriptJobFailed || slot.info.eResult != SIRScriptResult::ScriptBackendFailure ||
		 slot.info.bAwaitingReply ) {
		return SIRScriptResult::ScriptWrongState;
	}
	if ( m_nNextJobId == UINT64_MAX || m_nNextSequence == UINT64_MAX ) {
		return SIRScriptResult::ScriptCapacityExceeded;
	}
	SIRScriptOptimizationRequest prepared = slot.request;
	prepared.nJobId = m_nNextJobId + 1;
	uint8_t szWire[SIRScriptOptimizationProtocol::REQUEST_BYTES];
	memset( szWire, 0, sizeof( szWire ) );
	const SIRScriptResult eValid = SIRScriptOptimizationProtocol::encodeRequest( prepared, szWire );
	if ( eValid != SIRScriptResult::ScriptOk ) {
		return eValid;
	}
	m_nNextJobId = prepared.nJobId;
	slot.request = prepared;
	slot.nSequence = ++m_nNextSequence;
	slot.info = { prepared.nJobId, SIRScriptOptimizationJobState::ScriptJobQueued, SIRScriptResult::ScriptBusy, {}, {}, false };
	return SIRScriptResult::ScriptOk;
}

void SIRScriptOptimizationCoordinator::processReply( const SIRScriptOptimizationReply& reply, SIRScriptOptimizationPumpStats *pStats ) noexcept
{
	const int32_t iSlot = findByJobId( reply.nJobId );
	if ( iSlot < 0 ) {
		failWorker();
		return;
	}
	SIRScriptOptimizationJobSlot& slot = m_szJobs[iSlot];
	slot.info.bAwaitingReply = false;
	if ( slot.info.eState == SIRScriptOptimizationJobState::ScriptJobCanceled ) {
		++pStats->nIgnoredCanceled;
		return;
	}
	const SIRScriptResult eValidated = SIRScriptOptimizationProtocol::validateCompletion( slot.request, reply );
	if ( eValidated != SIRScriptResult::ScriptOk ) {
		failJob( slot, eValidated );
		++pStats->nFailed;
		return;
	}
	// Register first, acquire from verified disk through the code manager,
	// and roll back every partially acquired owner if staging/activation fails.
	SIRScriptCachedEntryHandle entry{};
	m_bInCallback = true;
	SIRScriptResult eResult = m_pSource->registerArtifact( reply.cached, &entry );
	if ( eResult != SIRScriptResult::ScriptOk ) {
		m_bInCallback = false;
		failJob( slot, eResult );
		++pStats->nFailed;
		return;
	}
	SIRScriptCodeHandle code{};
	eResult = m_pManager->stage( reply.cached.artifact, &code );
	if ( eResult == SIRScriptResult::ScriptOk && slot.bActivate ) {
		eResult = m_pManager->activate( code );
	}
	if ( eResult != SIRScriptResult::ScriptOk ) {
		if ( code.nSlot != 0 ) {
			static_cast<void>( m_pManager->discard( code ) );
		}
		static_cast<void>( m_pSource->unregisterArtifact( entry ) );
		m_bInCallback = false;
		failJob( slot, eResult );
		++pStats->nFailed;
		return;
	}
	m_bInCallback = false;
	slot.info.code = code;
	slot.info.entry = entry;
	slot.info.eState = SIRScriptOptimizationJobState::ScriptJobCompleted;
	slot.info.eResult = SIRScriptResult::ScriptOk;
	++pStats->nCompleted;
}

SIRScriptResult SIRScriptOptimizationCoordinator::pump( uint32_t nSendBudget, uint32_t nReceiveBudget, SIRScriptOptimizationPumpStats *pStats ) noexcept
{
	if ( !isOwnerThread() || m_bInCallback ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( !m_bConfigured || !m_bRunning ) {
		return SIRScriptResult::ScriptWrongState;
	}
	if ( pStats == nullptr ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	*pStats = {};
	if ( nSendBudget > MAX_JOBS ) {
		nSendBudget = MAX_JOBS;
	}
	if ( nReceiveBudget > MAX_JOBS ) {
		nReceiveBudget = MAX_JOBS;
	}
	// SIRSnapshot bounds new submissions to a later pump, even if slots recycle.
	const uint64_t nHighWater = m_nNextSequence;
	for ( uint32_t iSend = 0; iSend < nSendBudget; ++iSend ) {
		int32_t iNext = -1;
		uint64_t nFirstSequence = UINT64_MAX;
		for ( uint32_t i = 0; i < MAX_JOBS; ++i ) {
			const SIRScriptOptimizationJobSlot& slot = m_szJobs[i];
			if ( slot.bOccupied && slot.info.eState == SIRScriptOptimizationJobState::ScriptJobQueued && slot.nSequence <= nHighWater &&
				 slot.nSequence < nFirstSequence ) {
				iNext = static_cast<int32_t>( i );
				nFirstSequence = slot.nSequence;
			}
		}
		if ( iNext < 0 ) {
			break;
		}
		SIRScriptOptimizationJobSlot& slot = m_szJobs[iNext];
		uint8_t szWire[SIRScriptOptimizationProtocol::REQUEST_BYTES];
		memset( szWire, 0, sizeof( szWire ) );
		if ( SIRScriptOptimizationProtocol::encodeRequest( slot.request, szWire ) != SIRScriptResult::ScriptOk ) {
			failJob( slot, SIRScriptResult::ScriptTypeMismatch );
			++pStats->nFailed;
			continue;
		}
		m_bInCallback = true;
		const SIRScriptResult eSend = m_Transport.pSend( m_Transport.pUser, szWire, sizeof( szWire ) );
		m_bInCallback = false;
		if ( eSend == SIRScriptResult::ScriptBusy ) {
			break;
		}
		if ( eSend != SIRScriptResult::ScriptOk ) {
			failWorker();
			return SIRScriptResult::ScriptBackendFailure;
		}
		slot.info.eState = SIRScriptOptimizationJobState::ScriptJobInFlight;
		slot.info.bAwaitingReply = true;
		++pStats->nSent;
	}
	for ( uint32_t iReply = 0; iReply < nReceiveBudget; ++iReply ) {
		uint8_t szWire[SIRScriptOptimizationProtocol::REPLY_BYTES];
		memset( szWire, 0, sizeof( szWire ) );
		uint32_t nBytes = 0;
		m_bInCallback = true;
		const SIRScriptResult eReceive = m_Transport.pReceive( m_Transport.pUser, szWire, sizeof( szWire ), &nBytes );
		m_bInCallback = false;
		if ( eReceive == SIRScriptResult::ScriptBusy ) {
			break;
		}
		if ( eReceive != SIRScriptResult::ScriptOk || nBytes != sizeof( szWire ) ) {
			failWorker();
			return SIRScriptResult::ScriptBackendFailure;
		}
		SIRScriptOptimizationReply reply{};
		if ( SIRScriptOptimizationProtocol::decodeReply( szWire, nBytes, &reply ) != SIRScriptResult::ScriptOk ) {
			failWorker();
			return SIRScriptResult::ScriptTypeMismatch;
		}
		++pStats->nReceived;
		processReply( reply, pStats );
		if ( !m_bRunning ) {
			return SIRScriptResult::ScriptTypeMismatch;
		}
	}
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptOptimizationCoordinator::shutdown( void ) noexcept
{
	if ( !isOwnerThread() || m_bInCallback ) {
		return SIRScriptResult::ScriptBusy;
	}
	failWorker();
	// The caller retains completed code handles and explicitly owns the code
	// manager / cache source. Shutdown only drops coordinator job bookkeeping.
	for ( uint32_t i = 0; i < MAX_JOBS; ++i ) {
		m_szJobs[i].bOccupied = false;
		m_szJobs[i].info = {};
		m_szJobs[i].request = {};
	}
	return SIRScriptResult::ScriptOk;
}
