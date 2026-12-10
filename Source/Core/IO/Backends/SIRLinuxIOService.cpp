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

#include <Core/IO/Backends/SIRLinuxIOService.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>

#include <dlfcn.h>
#include <liburing.h>
#include <sys/uio.h>

struct SIRLinuxIOService::SIRRecord
{
	SIRIORequest request;
	SIRIOCompletion completion;
	uint32_t generation;
	bool active;
	bool delivered;
	int nUserData; // Used to track the record index in io_uring
};

SIRLinuxIOService::SIRLinuxIOService( void ) noexcept
	: m_pLibUringHandle( nullptr ),
	  m_fnQueueInit( nullptr ),
	  m_fnQueueExit( nullptr ),
	  m_fnGetSQE( nullptr ),
	  m_fnSubmit( nullptr ),
	  m_fnSubmitAndWait( nullptr ),
	  m_fnWaitCQE( nullptr ),
	  m_fnPeekCQE( nullptr ),
	  m_fnCQESeen( nullptr ),
	  m_fnPrepRead( nullptr ),
	  m_fnPrepReadv( nullptr ),
	  m_pRing( nullptr ),
	  m_pRecords( nullptr ),
	  m_nCapacity( 0 ),
	  m_bOwnsRing( false ),
	  m_bInitialized( false )
{
}

static void *resolveSymbol( void *pHandle, const char *pszName )
{
	void *pSymbol = dlsym( pHandle, pszName );
	return pSymbol;
}

SIRIOResult SIRLinuxIOService::initialize( const SIRLinuxIOConfig& config ) noexcept
{
	if ( m_bInitialized || config.pRecordStorage == nullptr || config.nRecordCapacity == 0 )
		return SIRIOResult::InvalidArgument;

	// Try to load liburing dynamically
	m_pLibUringHandle = dlopen( "liburing.so.2", RTLD_LAZY | RTLD_LOCAL );
	if ( m_pLibUringHandle == nullptr ) {
		m_pLibUringHandle = dlopen( "liburing.so.1", RTLD_LAZY | RTLD_LOCAL );
	}
	if ( m_pLibUringHandle == nullptr ) {
		m_pLibUringHandle = dlopen( "liburing.so", RTLD_LAZY | RTLD_LOCAL );
	}

	if ( m_pLibUringHandle != nullptr ) {
		m_fnQueueInit = reinterpret_cast<io_uring_queue_init_t>( resolveSymbol( m_pLibUringHandle, "io_uring_queue_init" ) );
		m_fnQueueExit = reinterpret_cast<io_uring_queue_exit_t>( resolveSymbol( m_pLibUringHandle, "io_uring_queue_exit" ) );
		m_fnGetSQE = reinterpret_cast<io_uring_get_sqe_t>( resolveSymbol( m_pLibUringHandle, "io_uring_get_sqe" ) );
		m_fnSubmit = reinterpret_cast<io_uring_submit_t>( resolveSymbol( m_pLibUringHandle, "io_uring_submit" ) );
		m_fnSubmitAndWait = reinterpret_cast<io_uring_submit_and_wait_t>( resolveSymbol( m_pLibUringHandle, "io_uring_submit_and_wait" ) );
		m_fnWaitCQE = reinterpret_cast<io_uring_wait_cqe_t>( resolveSymbol( m_pLibUringHandle, "io_uring_wait_cqe" ) );
		m_fnPeekCQE = reinterpret_cast<io_uring_peek_cqe_t>( resolveSymbol( m_pLibUringHandle, "io_uring_peek_cqe" ) );
		m_fnCQESeen = reinterpret_cast<io_uring_cqe_seen_t>( resolveSymbol( m_pLibUringHandle, "io_uring_cqe_seen" ) );
		m_fnPrepRead = reinterpret_cast<io_uring_prep_read_t>( resolveSymbol( m_pLibUringHandle, "io_uring_prep_read" ) );
		m_fnPrepReadv = reinterpret_cast<io_uring_prep_readv_t>( resolveSymbol( m_pLibUringHandle, "io_uring_prep_readv" ) );

		if ( m_fnQueueInit == nullptr || m_fnQueueExit == nullptr || m_fnGetSQE == nullptr ||
			 m_fnSubmit == nullptr || m_fnSubmitAndWait == nullptr || m_fnWaitCQE == nullptr ||
			 m_fnPeekCQE == nullptr || m_fnCQESeen == nullptr || m_fnPrepRead == nullptr ) {
			// Incomplete symbols, fall back
			dlclose( m_pLibUringHandle );
			m_pLibUringHandle = nullptr;
		}
	}

	// Create or use existing io_uring
	struct io_uring *pRing = nullptr;
	if ( config.nExistingRingFd >= 0 && m_fnQueueInit != nullptr ) {
		// Attach to existing ring - not directly supported, create new
		pRing = static_cast<struct io_uring *>( config.pIOUringStorage );
		if ( pRing == nullptr ) {
			return SIRIOResult::InvalidArgument;
		}
		m_bOwnsRing = false;
	} else if ( m_fnQueueInit != nullptr ) {
		// Create new ring
		pRing = static_cast<struct io_uring *>( config.pIOUringStorage );
		if ( pRing == nullptr || config.nIOUringStorageBytes < sizeof( struct io_uring ) ) {
			return SIRIOResult::InvalidArgument;
		}

		int nResult = m_fnQueueInit( 256, pRing, 0 );
		if ( nResult < 0 ) {
			return SIRIOResult::Failed;
		}
		m_bOwnsRing = true;
	} else {
		// liburing not available
		return SIRIOResult::Unsupported;
	}

	m_pRing = pRing;
	m_pRecords = static_cast<SIRRecord *>( config.pRecordStorage );
	m_nCapacity = config.nRecordCapacity;

	for ( uint32_t i = 0; i < m_nCapacity; ++i )
		m_pRecords[i] = {};

	m_bInitialized = true;
	return SIRIOResult::Ok;
}

SIRIOResult SIRLinuxIOService::submit( const SIRIORequest& request, SIRIOHandle *pHandle ) noexcept
{
	if ( !m_bInitialized || pHandle == nullptr || request.pSource == nullptr || request.destination.pData == nullptr || request.nBytes == 0 )
		return SIRIOResult::InvalidArgument;

	if ( m_fnGetSQE == nullptr || m_fnSubmit == nullptr || m_fnPrepRead == nullptr )
		return SIRIOResult::Unsupported;

	const SIRScopedLock<SIRMutex> lock( m_Mutex );

	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		SIRRecord& record = m_pRecords[i];
		if ( record.active )
			continue;

		struct io_uring_sqe *pSQE = m_fnGetSQE( m_pRing );
		if ( pSQE == nullptr )
			return SIRIOResult::OutOfCapacity;

		const uint32_t generation = record.generation + 1;
		record = {};
		record.generation = generation;
		record.request = request;
		record.active = true;
		record.nUserData = static_cast<int>( i );
		record.completion.handle = { i, record.generation };

		// Get file descriptor from source (SIRPlatformFile)
		SIRPlatformFile *pPlatformFile = static_cast<SIRPlatformFile *>( request.pSource );
		int nFd = pPlatformFile->getNativeHandle();

		// Prepare read operation
		m_fnPrepRead( pSQE, nFd, request.destination.pData, static_cast<unsigned>( request.nBytes ), static_cast<off_t>( request.nOffset ) );
		pSQE->user_data = record.nUserData;

		// Submit
		int nResult = m_fnSubmit( m_pRing );
		if ( nResult < 0 ) {
			record.active = false;
			return SIRIOResult::Failed;
		}

		*pHandle = record.completion.handle;
		return SIRIOResult::Ok;
	}
	return SIRIOResult::OutOfCapacity;
}

SIRIOResult SIRLinuxIOService::submitBatch( const SIRIOBatch& batch, SIRIOHandle *pHandles ) noexcept
{
	if ( !m_bInitialized || batch.pRequests == nullptr || pHandles == nullptr || batch.nCount == 0 )
		return SIRIOResult::InvalidArgument;

	if ( m_fnGetSQE == nullptr || m_fnSubmit == nullptr || m_fnPrepRead == nullptr )
		return SIRIOResult::Unsupported;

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

	// Reserve SQEs
	struct io_uring_sqe *aSQEs[256];
	for ( uint32_t i = 0; i < batch.nCount; ++i ) {
		aSQEs[i] = m_fnGetSQE( m_pRing );
		if ( aSQEs[i] == nullptr ) {
			// Rollback - not straightforward with io_uring, but we can note the failure
			return SIRIOResult::OutOfCapacity;
		}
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
		record.nUserData = static_cast<int>( nSlot );
		record.completion.handle = { nSlot, record.generation };
		pHandles[i] = record.completion.handle;
	}

	// Prepare all reads
	for ( uint32_t i = 0; i < batch.nCount; ++i ) {
		const uint32_t nSlot = aReservedIndices[i];
		SIRRecord& record = m_pRecords[nSlot];
		struct io_uring_sqe *pSQE = aSQEs[i];

		SIRPlatformFile *pPlatformFile = static_cast<SIRPlatformFile *>( record.request.pSource );
		int nFd = pPlatformFile->getNativeHandle();

		m_fnPrepRead( pSQE, nFd, record.request.destination.pData, static_cast<unsigned>( record.request.nBytes ), static_cast<off_t>( record.request.nOffset ) );
		pSQE->user_data = record.nUserData;
	}

	// Submit batch
	int nResult = m_fnSubmit( m_pRing );
	if ( nResult < 0 ) {
		// Rollback
		for ( uint32_t i = 0; i < batch.nCount; ++i ) {
			const uint32_t nSlot = aReservedIndices[i];
			m_pRecords[nSlot].active = false;
		}
		return SIRIOResult::Failed;
	}

	return SIRIOResult::Ok;
}

SIRIOResult SIRLinuxIOService::cancel( SIRIOHandle handle ) noexcept
{
	if ( !m_bInitialized || handle.nSlot >= m_nCapacity )
		return SIRIOResult::StaleHandle;

	if ( m_fnGetSQE == nullptr || m_fnPrepRead == nullptr )
		return SIRIOResult::Unsupported;

	const SIRScopedLock<SIRMutex> lock( m_Mutex );

	SIRRecord& record = m_pRecords[handle.nSlot];
	if ( !record.active || record.generation != handle.nGeneration )
		return SIRIOResult::StaleHandle;

	if ( record.delivered )
		return SIRIOResult::NotReady;

	// io_uring cancellation requires IORING_ASYNC_CANCEL support
	// For simplicity, we mark as cancelled and let it complete naturally
	// A full implementation would use io_uring_prep_cancel
	record.completion.eResult = SIRIOResult::Cancelled;
	return SIRIOResult::Cancelled;
}

uint32_t SIRLinuxIOService::collect( SIRIOCompletion *pCompletions, uint32_t nCapacity ) noexcept
{
	if ( !m_bInitialized || pCompletions == nullptr )
		return 0;

	if ( m_fnPeekCQE == nullptr || m_fnCQESeen == nullptr )
		return 0;

	const SIRScopedLock<SIRMutex> lock( m_Mutex );

	uint32_t nCollected = 0;
	struct io_uring_cqe *pCQE = nullptr;

	while ( nCollected < nCapacity ) {
		int nResult = m_fnPeekCQE( m_pRing, &pCQE );
		if ( nResult == -EAGAIN ) {
			break; // No more completions
		}
		if ( nResult < 0 ) {
			break; // Error
		}

		if ( pCQE == nullptr ) {
			break;
		}

		int nUserData = static_cast<int>( pCQE->user_data );
		if ( nUserData >= 0 && static_cast<uint32_t>( nUserData ) < m_nCapacity ) {
			SIRRecord& record = m_pRecords[nUserData];
			if ( record.active && !record.delivered && record.nUserData == nUserData ) {
				if ( pCQE->res < 0 ) {
					if ( pCQE->res == -ECANCELED ) {
						record.completion.eResult = SIRIOResult::Cancelled;
					} else {
						record.completion.eResult = SIRIOResult::Failed;
					}
					record.completion.nTransferred = 0;
				} else {
					record.completion.eResult = SIRIOResult::Ok;
					record.completion.nTransferred = static_cast<uint64_t>( pCQE->res );
				}

				pCompletions[nCollected++] = record.completion;
				record.delivered = true;
				record.active = false;
			}
		}

		m_fnCQESeen( m_pRing, pCQE );
	}

	return nCollected;
}

SIRIOResult SIRLinuxIOService::shutdown( void ) noexcept
{
	if ( !m_bInitialized )
		return SIRIOResult::Ok;

	const SIRScopedLock<SIRMutex> lock( m_Mutex );

	// Check for active operations
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		if ( m_pRecords[i].active )
			return SIRIOResult::Busy;
	}

	if ( m_bOwnsRing && m_fnQueueExit != nullptr && m_pRing != nullptr ) {
		m_fnQueueExit( m_pRing );
	}

	if ( m_pLibUringHandle != nullptr ) {
		dlclose( m_pLibUringHandle );
		m_pLibUringHandle = nullptr;
	}

	m_pRing = nullptr;
	m_pRecords = nullptr;
	m_nCapacity = 0;
	m_bOwnsRing = false;
	m_bInitialized = false;

	return SIRIOResult::Ok;
}