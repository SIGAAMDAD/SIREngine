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

#include <Core/IO/Backends/SIRWindowsIOService.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>

struct SIRWindowsIOService::SIRRecord
{
	SIRIORequest request;
	SIRIOCompletion completion;
	OVERLAPPED *pOverlapped;
	uint32_t generation;
	bool active;
	bool delivered;
};

SIRWindowsIOService::SIRWindowsIOService( void ) noexcept
	: m_pRecords( nullptr ),
	  m_nCapacity( 0 ),
	  m_pOverlapped( nullptr ),
	  m_nOverlappedCapacity( 0 ),
	  m_bInitialized( false )
{
}

SIRIOResult SIRWindowsIOService::initialize( const SIRWindowsIOConfig& config ) noexcept
{
	if ( m_bInitialized || config.pRecordStorage == nullptr || config.nRecordCapacity == 0 ||
		 config.pOverlappedStorage == nullptr || config.nOverlappedCapacity == 0 )
		return SIRIOResult::InvalidArgument;

	m_pRecords = static_cast<SIRRecord *>( config.pRecordStorage );
	m_nCapacity = config.nRecordCapacity;
	m_pOverlapped = static_cast<OVERLAPPED *>( config.pOverlappedStorage );
	m_nOverlappedCapacity = config.nOverlappedCapacity;

	for ( uint32_t i = 0; i < m_nCapacity; ++i )
		m_pRecords[i] = {};

	for ( uint32_t i = 0; i < m_nOverlappedCapacity; ++i ) {
		m_pOverlapped[i] = {};
		m_pOverlapped[i].hEvent = CreateEventW( nullptr, TRUE, FALSE, nullptr );
		if ( m_pOverlapped[i].hEvent == nullptr ) {
			// Clean up on failure
			for ( uint32_t j = 0; j < i; ++j )
				CloseHandle( m_pOverlapped[j].hEvent );
			return SIRIOResult::Failed;
		}
	}

	m_bInitialized = true;
	return SIRIOResult::Ok;
}

SIRIOResult SIRWindowsIOService::submit( const SIRIORequest& request, SIRIOHandle *pHandle ) noexcept
{
	if ( !m_bInitialized || pHandle == nullptr || request.pSource == nullptr || request.destination.pData == nullptr || request.nBytes == 0 )
		return SIRIOResult::InvalidArgument;

	const SIRScopedLock<SIRMutex> lock( m_Mutex );

	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		SIRRecord& record = m_pRecords[i];
		if ( record.active )
			continue;

		// Find a free overlapped structure
		OVERLAPPED *pOverlapped = nullptr;
		for ( uint32_t j = 0; j < m_nOverlappedCapacity; ++j ) {
			if ( m_pOverlapped[j].hEvent != nullptr && WaitForSingleObject( m_pOverlapped[j].hEvent, 0 ) == WAIT_OBJECT_0 ) {
				pOverlapped = &m_pOverlapped[j];
				break;
			}
		}
		if ( pOverlapped == nullptr )
			return SIRIOResult::OutOfCapacity;

		const uint32_t generation = record.generation + 1;
		record = {};
		record.generation = generation;
		record.request = request;
		record.active = true;
		record.pOverlapped = pOverlapped;
		record.completion.handle = { i, record.generation };

		// Set up the overlapped structure
		pOverlapped->Offset = static_cast<DWORD>( request.nOffset );
		pOverlapped->OffsetHigh = static_cast<DWORD>( request.nOffset >> 32 );
		pOverlapped->Internal = 0;
		pOverlapped->InternalHigh = 0;
		// hEvent already set during initialization

		// Get the file handle from the source (SIRPlatformFile)
		SIRPlatformFile *pPlatformFile = static_cast<SIRPlatformFile *>( request.pSource );
		HANDLE hFile = pPlatformFile->getNativeHandle();

		BOOL bSuccess = ReadFile(
			hFile,
			request.destination.pData,
			static_cast<DWORD>( request.nBytes ),
			nullptr,
			pOverlapped
		);

		if ( !bSuccess ) {
			DWORD nError = GetLastError();
			if ( nError != ERROR_IO_PENDING ) {
				record.active = false;
				return SIRIOResult::Failed;
			}
		}

		*pHandle = record.completion.handle;
		return SIRIOResult::Ok;
	}
	return SIRIOResult::OutOfCapacity;
}

SIRIOResult SIRWindowsIOService::submitBatch( const SIRIOBatch& batch, SIRIOHandle *pHandles ) noexcept
{
	if ( !m_bInitialized || batch.pRequests == nullptr || pHandles == nullptr || batch.nCount == 0 )
		return SIRIOResult::InvalidArgument;

	const SIRScopedLock<SIRMutex> lock( m_Mutex );

	// All-or-nothing admission
	uint32_t aReservedIndices[256];
	uint32_t nReserved = 0;
	for ( uint32_t i = 0; i < m_nCapacity && nReserved < batch.nCount; ++i ) {
		if ( !m_pRecords[i].active ) {
			aReservedIndices[nReserved++] = i;
		}
	}
	if ( nReserved < batch.nCount )
		return SIRIOResult::OutOfCapacity;

	// Reserve overlapped structures
	OVERLAPPED *aReservedOverlapped[256];
	uint32_t nOverlappedReserved = 0;
	for ( uint32_t i = 0; i < m_nOverlappedCapacity && nOverlappedReserved < batch.nCount; ++i ) {
		if ( WaitForSingleObject( m_pOverlapped[i].hEvent, 0 ) == WAIT_OBJECT_0 ) {
			aReservedOverlapped[nOverlappedReserved++] = &m_pOverlapped[i];
		}
	}
	if ( nOverlappedReserved < batch.nCount ) {
		// Reset the overlapped events we reserved
		for ( uint32_t i = 0; i < nOverlappedReserved; ++i )
			ResetEvent( aReservedOverlapped[i]->hEvent );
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
		record.pOverlapped = aReservedOverlapped[i];
		record.completion.handle = { nSlot, record.generation };
		pHandles[i] = record.completion.handle;
	}

	// Submit all reads
	for ( uint32_t i = 0; i < batch.nCount; ++i ) {
		const uint32_t nSlot = aReservedIndices[i];
		SIRRecord& record = m_pRecords[nSlot];
		OVERLAPPED *pOverlapped = aReservedOverlapped[i];

		pOverlapped->Offset = static_cast<DWORD>( record.request.nOffset );
		pOverlapped->OffsetHigh = static_cast<DWORD>( record.request.nOffset >> 32 );
		pOverlapped->Internal = 0;
		pOverlapped->InternalHigh = 0;
		ResetEvent( pOverlapped->hEvent );

		SIRPlatformFile *pPlatformFile = static_cast<SIRPlatformFile *>( record.request.pSource );
		HANDLE hFile = pPlatformFile->getNativeHandle();

		BOOL bSuccess = ReadFile(
			hFile,
			record.request.destination.pData,
			static_cast<DWORD>( record.request.nBytes ),
			nullptr,
			pOverlapped
		);

		if ( !bSuccess ) {
			DWORD nError = GetLastError();
			if ( nError != ERROR_IO_PENDING ) {
				// Rollback on failure
				for ( uint32_t j = 0; j <= i; ++j ) {
					const uint32_t nRollbackSlot = aReservedIndices[j];
					m_pRecords[nRollbackSlot].active = false;
					ResetEvent( aReservedOverlapped[j]->hEvent );
				}
				return SIRIOResult::Failed;
			}
		}
	}

	return SIRIOResult::Ok;
}

SIRIOResult SIRWindowsIOService::cancel( SIRIOHandle handle ) noexcept
{
	if ( !m_bInitialized || handle.nSlot >= m_nCapacity )
		return SIRIOResult::StaleHandle;

	const SIRScopedLock<SIRMutex> lock( m_Mutex );

	SIRRecord& record = m_pRecords[handle.nSlot];
	if ( !record.active || record.generation != handle.nGeneration )
		return SIRIOResult::StaleHandle;

	if ( record.delivered )
		return SIRIOResult::NotReady;

	// Cancel the I/O operation
	SIRPlatformFile *pPlatformFile = static_cast<SIRPlatformFile *>( record.request.pSource );
	HANDLE hFile = pPlatformFile->getNativeHandle();
	if ( CancelIoEx( hFile, record.pOverlapped ) ) {
		record.completion.eResult = SIRIOResult::Cancelled;
		return SIRIOResult::Cancelled;
	}

	DWORD nError = GetLastError();
	if ( nError == ERROR_NOT_FOUND ) {
		// Already completed
		return SIRIOResult::NotReady;
	}

	return SIRIOResult::Failed;
}

uint32_t SIRWindowsIOService::collect( SIRIOCompletion *pCompletions, uint32_t nCapacity ) noexcept
{
	if ( !m_bInitialized || pCompletions == nullptr )
		return 0;

	const SIRScopedLock<SIRMutex> lock( m_Mutex );

	uint32_t nCollected = 0;
	for ( uint32_t i = 0; i < m_nCapacity && nCollected < nCapacity; ++i ) {
		SIRRecord& record = m_pRecords[i];
		if ( !record.active || record.delivered )
			continue;

		DWORD nTransferred = 0;
		SIRPlatformFile *pPlatformFile = static_cast<SIRPlatformFile *>( record.request.pSource );
		HANDLE hFile = pPlatformFile->getNativeHandle();

		BOOL bSuccess = GetOverlappedResult(
			hFile,
			record.pOverlapped,
			&nTransferred,
			FALSE // Don't wait
		);

		if ( !bSuccess ) {
			DWORD nError = GetLastError();
			if ( nError == ERROR_IO_INCOMPLETE ) {
				continue; // Still in progress
			}
			if ( nError == ERROR_OPERATION_ABORTED ) {
				record.completion.eResult = SIRIOResult::Cancelled;
			} else {
				record.completion.eResult = SIRIOResult::Failed;
			}
		} else {
			record.completion.eResult = SIRIOResult::Ok;
		}

		record.completion.nTransferred = nTransferred;
		pCompletions[nCollected++] = record.completion;
		record.delivered = true;
		record.active = false;
		ResetEvent( record.pOverlapped->hEvent );
	}

	return nCollected;
}

SIRIOResult SIRWindowsIOService::shutdown( void ) noexcept
{
	if ( !m_bInitialized )
		return SIRIOResult::Ok;

	const SIRScopedLock<SIRMutex> lock( m_Mutex );

	// Check for active operations
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		if ( m_pRecords[i].active )
			return SIRIOResult::Busy;
	}

	// Clean up overlapped events
	for ( uint32_t i = 0; i < m_nOverlappedCapacity; ++i ) {
		if ( m_pOverlapped[i].hEvent != nullptr ) {
			CloseHandle( m_pOverlapped[i].hEvent );
			m_pOverlapped[i].hEvent = nullptr;
		}
	}

	m_hIOCP = nullptr;
	m_pRecords = nullptr;
	m_nCapacity = 0;
	m_pOverlapped = nullptr;
	m_nOverlappedCapacity = 0;
	m_bInitialized = false;

	return SIRIOResult::Ok;
}