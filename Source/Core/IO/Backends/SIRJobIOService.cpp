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

#include <Core/IO/Backends/SIRJobIOService.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>

struct SIRJobIOService::SIRRecord
{
	SIRIORequest request;
	SIRIOCompletion completion;
	SIRTaskHandle task;
	uint32_t generation;
	bool active;
	bool delivered;
};

SIRJobIOService::SIRJobIOService( void ) noexcept
	: m_pScheduler( nullptr ),
	  m_pRecords( nullptr ),
	  m_nCapacity( 0 ),
	  m_bInitialized( false )
{
}

SIRTaskResult SIRJobIOService::run( void *pContext, SIRTaskHandle ) noexcept
{
	SIRRecord *pRecord = static_cast<SIRRecord *>( pContext );
	pRecord->completion.nTransferred = 0;
	if ( pRecord->request.pSource == nullptr || pRecord->request.pReadAt == nullptr ) {
		pRecord->completion.eResult = SIRIOResult::InvalidArgument;
		return SIRTaskResult::TaskResultFailure;
	}

	SIRIOBytes destination = pRecord->request.destination;
	destination.nSize = pRecord->request.nBytes;

	uint64_t nTransferred = 0;
	const SIRIOResult result = pRecord->request.pReadAt( pRecord->request.pSource, pRecord->request.nOffset, destination, &nTransferred );
	pRecord->completion.nTransferred = nTransferred;
	pRecord->completion.eResult = result;

	return result == SIRIOResult::Ok ? SIRTaskResult::TaskResultSuccess : SIRTaskResult::TaskResultFailure;
}

SIRIOResult SIRJobIOService::initialize( const SIRJobIOConfig& config ) noexcept
{
	if ( m_bInitialized || config.pScheduler == nullptr || config.pRecordStorage == nullptr || config.nRecordCapacity == 0 ) {
		return SIRIOResult::InvalidArgument;
	}

	m_pScheduler = config.pScheduler;
	m_pRecords = static_cast<SIRRecord *>( config.pRecordStorage );
	m_nCapacity = config.nRecordCapacity;
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		m_pRecords[i] = {};
	}

	m_bInitialized = true;

	return SIRIOResult::Ok;
}

SIRIOResult SIRJobIOService::submit( const SIRIORequest& request, SIRIOHandle *pHandle ) noexcept
{
	if ( !m_bInitialized || pHandle == nullptr || request.pSource == nullptr || request.destination.pData == nullptr || request.nBytes == 0 ) {
		return SIRIOResult::InvalidArgument;
	}

	const SIRScopedLock<SIRMutex> lock( m_Mutex );

	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		SIRRecord& record = m_pRecords[i];
		if ( record.active ) {
			continue;
		}

		const uint32_t generation = record.generation + 1;
		record = {};
		record.generation = generation;
		record.request = request;
		record.active = true;
		record.completion.handle = { i, record.generation };

		SIRTaskBatchTask task{ &run, &record, SIRTaskPriority::TaskPriorityNormal, SIRTaskExecutor::TaskExecCpu };
		if ( !m_pScheduler->submit( task, &record.task ) ) {
			record.active = false;
			return SIRIOResult::OutOfCapacity;
		}

		*pHandle = record.completion.handle;
		return SIRIOResult::Ok;
	}
	return SIRIOResult::OutOfCapacity;
}

SIRIOResult SIRJobIOService::submitBatch( const SIRIOBatch& batch, SIRIOHandle *pHandles ) noexcept
{
	if ( !m_bInitialized || pHandles == nullptr || !batch.isValid() ) {
		return SIRIOResult::InvalidArgument;
	}

	const SIRScopedLock<SIRMutex> lock( m_Mutex );

	// All-or-nothing admission: reserve all records first
	uint32_t aReservedIndices[256];
	uint32_t nReserved = 0;
	for ( uint32_t i = 0; i < m_nCapacity && nReserved < batch.nCount; ++i ) {
		if ( !m_pRecords[i].active ) {
			aReservedIndices[nReserved++] = i;
		}
	}
	if ( nReserved < batch.nCount ) {
		return SIRIOResult::OutOfCapacity;
	}

	// Initialize all reserved records
	for ( uint32_t i = 0; i < batch.nCount; ++i ) {
		const uint32_t nSlot = aReservedIndices[i];
		SIRRecord& record = m_pRecords[nSlot];
		const uint32_t generation = record.generation + 1;
		record = {};
		record.generation = generation;
		record.request = batch.pRequests[i];
		record.active = true;
		record.completion.handle = { nSlot, record.generation };
		pHandles[i] = record.completion.handle;
	}

	// Submit all tasks atomically using scheduler's batch submit
	SIRTaskBatchTask aTasks[256];
	for ( uint32_t i = 0; i < batch.nCount; ++i ) {
		const uint32_t nSlot = aReservedIndices[i];
		SIRRecord& record = m_pRecords[nSlot];
		aTasks[i] = { &run, &record, SIRTaskPriority::TaskPriorityNormal, SIRTaskExecutor::TaskExecCpu };
	}

	SIRTaskBatchDesc batchDesc;
	batchDesc.pTasks = aTasks;
	batchDesc.nTasks = batch.nCount;
	batchDesc.pEdges = nullptr;
	batchDesc.nEdges = 0;

	SIRTaskHandle aOutHandles[256];
	if ( !m_pScheduler->submitBatch( batchDesc, aOutHandles ) ) {
		// Rollback on failure
		for ( uint32_t i = 0; i < batch.nCount; ++i ) {
			const uint32_t nSlot = aReservedIndices[i];
			m_pRecords[nSlot].active = false;
		}
		return SIRIOResult::OutOfCapacity;
	}

	// Store the task handles
	for ( uint32_t i = 0; i < batch.nCount; ++i ) {
		const uint32_t nSlot = aReservedIndices[i];
		m_pRecords[nSlot].task = aOutHandles[i];
	}

	return SIRIOResult::Ok;
}

SIRIOResult SIRJobIOService::cancel( SIRIOHandle handle ) noexcept
{
	if ( !m_bInitialized || handle.nSlot >= m_nCapacity )
		return SIRIOResult::StaleHandle;

	const SIRScopedLock<SIRMutex> lock( m_Mutex );

	SIRRecord& record = m_pRecords[handle.nSlot];
	if ( !record.active || record.generation != handle.nGeneration )
		return SIRIOResult::StaleHandle;

	// If task is already completed/failed/cancelled, we can't cancel it
	const SIRTaskState state = m_pScheduler->getState( record.task );
	if ( state == SIRTaskState::TaskCompleted || state == SIRTaskState::TaskFailed || state == SIRTaskState::TaskCancelled ) {
		return SIRIOResult::NotReady;
	}

	return m_pScheduler->cancel( record.task ) ? SIRIOResult::Cancelled : SIRIOResult::NotReady;
}

uint32_t SIRJobIOService::collect( SIRIOCompletion *pCompletions, uint32_t nCapacity ) noexcept
{
	if ( !m_bInitialized || pCompletions == nullptr ) {
		return 0;
	}

	const SIRScopedLock<SIRMutex> lock( m_Mutex );

	uint32_t nCollected = 0;
	for ( uint32_t i = 0; i < m_nCapacity && nCollected < nCapacity; ++i ) {
		SIRRecord& record = m_pRecords[i];
		if ( !record.active || record.delivered ) {
			continue;
		}
		const SIRTaskState state = m_pScheduler->getState( record.task );

		if ( state != SIRTaskState::TaskCompleted && state != SIRTaskState::TaskFailed && state != SIRTaskState::TaskCancelled ) {
			continue;
		}
		if ( state == SIRTaskState::TaskCancelled ) {
			record.completion.eResult = SIRIOResult::Cancelled;
		}

		pCompletions[nCollected++] = record.completion;
		record.delivered = true;
		m_pScheduler->releaseTask( record.task );
		record.active = false;
	}
	return nCollected;
}

SIRIOResult SIRJobIOService::shutdown( void ) noexcept
{
	if ( !m_bInitialized )
		return SIRIOResult::Ok;
	for ( uint32_t i = 0; i < m_nCapacity; ++i )
		if ( m_pRecords[i].active )
			return SIRIOResult::Busy;
	m_pScheduler = nullptr;
	m_pRecords = nullptr;
	m_nCapacity = 0;
	m_bInitialized = false;
	return SIRIOResult::Ok;
}
