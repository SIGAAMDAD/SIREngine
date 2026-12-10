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

#include <Graphics/Streaming/SIRGPUPageCache.h>
#include <stdint.h>

SIRGPUPageCache::SIRGPUPageCache( const SIRContainerAllocator *pAllocator ) noexcept
	: m_pAllocator( pAllocator ),
	  m_Table( pAllocator )
{
}

SIRGPUPageCache::~SIRGPUPageCache() noexcept
{
	clearAndRelease();
}

SIRContainerResult SIRGPUPageCache::tryInit( uint32_t nVirtualPages, uint32_t nPhysicalSlots, uint32_t nPageBytes ) noexcept
{
	if ( m_nPhysicalSlots != 0 ) {
		return SIRContainerResult::ContainerBusy;
	}
	if ( nPageBytes < 4 || ( nPageBytes & ( nPageBytes - 1u ) ) != 0 ) {
		return SIRContainerResult::ContainerInvalidArgument;
	}
	// The common Slang/ByteAddressBuffer path uses 32-bit byte offsets.
	const uint64_t nPhysicalBytes = static_cast<uint64_t>( nPageBytes ) * nPhysicalSlots;
	if ( nPhysicalBytes > static_cast<uint64_t>( UINT32_MAX ) + 1u ) {
		return SIRContainerResult::ContainerSizeOverflow;
	}
	SIRContainerResult eResult = m_Table.tryInit( nVirtualPages, nPhysicalSlots );
	if ( eResult != SIRContainerResult::Ok ) {
		return eResult;
	}
	m_nPhysicalSlots = nPhysicalSlots;
	eResult = SIRPageTableStorage<SIRGPUPhysicalPageSlot>::allocate( m_pAllocator, nPhysicalSlots, m_pSlots );
	if ( eResult != SIRContainerResult::Ok ) {
		clearAndRelease();
		return eResult;
	}
	eResult = SIRPageTableStorage<uint32_t>::allocate( m_pAllocator, nPhysicalSlots, m_pFreeIndices );
	if ( eResult != SIRContainerResult::Ok ) {
		clearAndRelease();
		return eResult;
	}
	eResult = SIRPageTableStorage<uint32_t>::allocate( m_pAllocator, nPhysicalSlots, m_pStagedSlotIndices );
	if ( eResult != SIRContainerResult::Ok ) {
		clearAndRelease();
		return eResult;
	}
	eResult = SIRPageTableStorage<uint32_t>::allocate( m_pAllocator, nPhysicalSlots, m_pRetiredSlotIndices );
	if ( eResult != SIRContainerResult::Ok ) {
		clearAndRelease();
		return eResult;
	}
	for ( uint32_t iSlot = 0; iSlot < nPhysicalSlots; ++iSlot ) {
		m_pFreeIndices[iSlot] = nPhysicalSlots - iSlot - 1u;
		m_pSlots[iSlot].iOwnerVirtual = UINT32_MAX;
		m_pSlots[iSlot].nRetireFence = 0;
		m_pSlots[iSlot].eState = SIRGPUPhysicalPageState::GpuPageFree;
		m_pSlots[iSlot].bUploaded = false;
	}
	m_nPhysicalSlots = nPhysicalSlots;
	m_nFreeCount = nPhysicalSlots;
	m_nPageBytes = nPageBytes;
	return SIRContainerResult::Ok;
}

SIRContainerResult SIRGPUPageCache::tryStagePage( uint32_t iVirtualPage, uint32_t& riPhysicalSlot ) noexcept
{
	if ( m_bSubmissionPending || iVirtualPage >= m_Table.getVirtualPageCount() ) {
		return SIRContainerResult::ContainerBusy;
	}
	if ( m_Table.getStagedEntry( iVirtualPage ) != m_Table.getPublishedEntry( iVirtualPage ) ) {
		return SIRContainerResult::ContainerBusy;
	}
	if ( m_nFreeCount == 0 ) {
		return SIRContainerResult::ContainerFull;
	}
	const uint32_t iSlot = m_pFreeIndices[m_nFreeCount - 1u];
	const SIRContainerResult eResult = m_Table.stageMap( iVirtualPage, iSlot );
	if ( eResult != SIRContainerResult::Ok ) {
		return eResult;
	}
	--m_nFreeCount;
	m_pStagedSlotIndices[m_nStagedCount] = iSlot;
	++m_nStagedCount;
	++m_nPendingUploads;
	m_pSlots[iSlot].iOwnerVirtual = iVirtualPage;
	m_pSlots[iSlot].eState = SIRGPUPhysicalPageState::GpuPageStaged;
	m_pSlots[iSlot].bUploaded = false;
	riPhysicalSlot = iSlot;
	return SIRContainerResult::Ok;
}

SIRContainerResult SIRGPUPageCache::tryStageEviction( uint32_t iVirtualPage ) noexcept
{
	if ( m_bSubmissionPending || iVirtualPage >= m_Table.getVirtualPageCount() ) {
		return SIRContainerResult::ContainerBusy;
	}
	const uint32_t iPublished = m_Table.getPublishedEntry( iVirtualPage );
	if ( iPublished == UINT32_MAX ) {
		return SIRContainerResult::ContainerInvalidHandle;
	}
	if ( m_Table.getStagedEntry( iVirtualPage ) != iPublished ) {
		return SIRContainerResult::ContainerBusy;
	}
	if ( !m_Table.stageUnmap( iVirtualPage ) ) {
		return SIRContainerResult::ContainerInvalidHandle;
	}
	return SIRContainerResult::Ok;
}

uint32_t SIRGPUPageCache::getFreeSlotCount( void ) const noexcept
{
	return m_nFreeCount;
}

uint32_t SIRGPUPageCache::getPageBytes( void ) const noexcept
{
	return m_nPageBytes;
}

uint32_t SIRGPUPageCache::getVirtualPageCount( void ) const noexcept
{
	return m_Table.getVirtualPageCount();
}

uint32_t SIRGPUPageCache::getPhysicalSlotCount( void ) const noexcept
{
	return m_nPhysicalSlots;
}

uint64_t SIRGPUPageCache::getPublishedVersion( void ) const noexcept
{
	return m_Table.getPublishedVersion();
}

const SIRGPUPageTable& SIRGPUPageCache::getTable( void ) const noexcept
{
	return m_Table;
}

const SIRGPUPhysicalPageSlot *SIRGPUPageCache::getSlot( uint32_t iPhysicalSlot ) const noexcept
{
	return iPhysicalSlot < m_nPhysicalSlots ? m_pSlots + iPhysicalSlot : nullptr;
}

SIRContainerResult SIRGPUPageCache::markUploaded( uint32_t iVirtualPage ) noexcept
{
	if ( m_bSubmissionPending || iVirtualPage >= m_Table.getVirtualPageCount() ) {
		return SIRContainerResult::ContainerBusy;
	}
	const uint32_t iSlot = m_Table.getStagedEntry( iVirtualPage );
	if ( iSlot >= m_nPhysicalSlots ) {
		return SIRContainerResult::ContainerInvalidHandle;
	}
	SIRGPUPhysicalPageSlot& rSlot = m_pSlots[iSlot];
	if ( rSlot.eState != SIRGPUPhysicalPageState::GpuPageStaged || rSlot.iOwnerVirtual != iVirtualPage ) {
		return SIRContainerResult::ContainerInvalidHandle;
	}
	if ( !rSlot.bUploaded ) {
		rSlot.bUploaded = true;
		--m_nPendingUploads;
	}
	return SIRContainerResult::Ok;
}

bool SIRGPUPageCache::canSubmit( void ) const noexcept
{
	if ( m_bSubmissionPending || !m_Table.hasChanges() ) {
		return false;
	}
	return m_nPendingUploads == 0 && m_Table.getPublishedVersion() != UINT64_MAX;
}

SIRContainerResult SIRGPUPageCache::commit( uint64_t nOldSnapshotLastUseFence ) noexcept
{
	if ( !m_bSubmissionPending ) {
		return SIRContainerResult::ContainerBusy;
	}
	// Cold path: no allocations, and all structural checks were completed
	// before directory submission. Every replaced old slot retires; new slots
	// switch from staged to resident when their table becomes visible.
	const uint32_t *pDirtyPages = m_Table.getDirtyPageIds();
	const uint32_t nDirty = m_Table.getDirtyCount();
	for ( uint32_t iDirty = 0; iDirty < nDirty; ++iDirty ) {
		const uint32_t iVirtual = pDirtyPages[iDirty];
		const uint32_t iOld = m_Table.getPublishedEntry( iVirtual );
		const uint32_t iNew = m_Table.getStagedEntry( iVirtual );
		if ( iOld == iNew ) {
			continue;
		}
		if ( iOld != UINT32_MAX ) {
			m_pSlots[iOld].eState = SIRGPUPhysicalPageState::GpuPageRetired;
			m_pSlots[iOld].nRetireFence = nOldSnapshotLastUseFence;
			m_pRetiredSlotIndices[m_nRetiredCount] = iOld;
			++m_nRetiredCount;
		}
		if ( iNew != UINT32_MAX ) {
			m_pSlots[iNew].eState = SIRGPUPhysicalPageState::GpuPageResident;
		}
	}
	const SIRContainerResult eResult = m_Table.commit();
	m_nStagedCount = 0;
	m_nPendingUploads = 0;
	m_bSubmissionPending = false;
	return eResult;
}

void SIRGPUPageCache::rollback( void ) noexcept
{
	if ( m_bSubmissionPending ) {
		return;
	}
	for ( uint32_t iStaged = 0; iStaged < m_nStagedCount; ++iStaged ) {
		const uint32_t iSlot = m_pStagedSlotIndices[iStaged];
		SIRGPUPhysicalPageSlot& rSlot = m_pSlots[iSlot];
		if ( rSlot.eState == SIRGPUPhysicalPageState::GpuPageStaged ) {
			rSlot.eState = SIRGPUPhysicalPageState::GpuPageFree;
			rSlot.iOwnerVirtual = UINT32_MAX;
			rSlot.bUploaded = false;
			m_pFreeIndices[m_nFreeCount] = iSlot;
			++m_nFreeCount;
		}
	}
	m_nStagedCount = 0;
	m_nPendingUploads = 0;
	m_Table.rollback();
}

void SIRGPUPageCache::setSubmissionPending( bool bPending ) noexcept
{
	m_bSubmissionPending = bPending;
}

bool SIRGPUPageCache::isSubmissionPending( void ) const noexcept
{
	return m_bSubmissionPending;
}

uint32_t SIRGPUPageCache::collectCompleted( uint64_t nCompletedGraphicsFence ) noexcept
{
	uint32_t nReclaimed = 0;
	uint32_t iRetired = 0;
	while ( iRetired < m_nRetiredCount ) {
		const uint32_t iSlot = m_pRetiredSlotIndices[iRetired];
		SIRGPUPhysicalPageSlot& rSlot = m_pSlots[iSlot];
		if ( rSlot.nRetireFence > nCompletedGraphicsFence ) {
			++iRetired;
			continue;
		}
		rSlot.eState = SIRGPUPhysicalPageState::GpuPageFree;
		rSlot.iOwnerVirtual = UINT32_MAX;
		rSlot.nRetireFence = 0;
		rSlot.bUploaded = false;
		m_pFreeIndices[m_nFreeCount] = iSlot;
		++m_nFreeCount;
		++nReclaimed;
		--m_nRetiredCount;
		m_pRetiredSlotIndices[iRetired] = m_pRetiredSlotIndices[m_nRetiredCount];
	}
	return nReclaimed;
}

void SIRGPUPageCache::clearAndRelease( void ) noexcept
{
	// Caller must drain GPU work and the publisher before invoking this.
	SIRPageTableStorage<SIRGPUPhysicalPageSlot>::release( m_pAllocator, m_nPhysicalSlots, m_pSlots );
	SIRPageTableStorage<uint32_t>::release( m_pAllocator, m_nPhysicalSlots, m_pFreeIndices );
	SIRPageTableStorage<uint32_t>::release( m_pAllocator, m_nPhysicalSlots, m_pStagedSlotIndices );
	SIRPageTableStorage<uint32_t>::release( m_pAllocator, m_nPhysicalSlots, m_pRetiredSlotIndices );
	m_Table.clearAndRelease();
	m_pSlots = nullptr;
	m_pFreeIndices = nullptr;
	m_pStagedSlotIndices = nullptr;
	m_pRetiredSlotIndices = nullptr;
	m_nStagedCount = 0;
	m_nPendingUploads = 0;
	m_nRetiredCount = 0;
	m_nPhysicalSlots = 0;
	m_nFreeCount = 0;
	m_nPageBytes = 0;
	m_bSubmissionPending = false;
}

SIRGPUPageTablePublisher::SIRGPUPageTablePublisher( ISIRGPUPageUploadBackend *pBackend ) noexcept
	: m_pBackend( pBackend )
{
}

SIRContainerResult SIRGPUPageTablePublisher::uploadStagedPage( SIRGPUPageCache& rCache, uint32_t iVirtualPage, const void *pBytes, uint32_t nBytes ) noexcept
{
	if ( m_pBackend == nullptr || pBytes == nullptr || nBytes != rCache.getPageBytes() ) {
		return SIRContainerResult::ContainerInvalidArgument;
	}
	if ( m_pPendingCache != nullptr || rCache.isSubmissionPending() || ( m_pStagingCache != nullptr && m_pStagingCache != &rCache ) ) {
		return SIRContainerResult::ContainerBusy;
	}
	const uint32_t iSlot = rCache.getTable().getStagedEntry( iVirtualPage );
	const SIRGPUPhysicalPageSlot *pSlot = rCache.getSlot( iSlot );
	if ( pSlot == nullptr || pSlot->eState != SIRGPUPhysicalPageState::GpuPageStaged ) {
		return SIRContainerResult::ContainerInvalidHandle;
	}
	if ( pSlot->iOwnerVirtual != iVirtualPage ) {
		return SIRContainerResult::ContainerInvalidHandle;
	}
	if ( !m_pBackend->uploadPhysicalPage( iSlot, pBytes, nBytes ) ) {
		return SIRContainerResult::ContainerOutOfMemory;
	}
	m_pStagingCache = &rCache;
	return rCache.markUploaded( iVirtualPage );
}

SIRContainerResult SIRGPUPageTablePublisher::beginPublish( SIRGPUPageCache& rCache ) noexcept
{
	if ( m_pBackend == nullptr ) {
		return SIRContainerResult::ContainerInvalidArgument;
	}
	if ( m_pPendingCache != nullptr || rCache.isSubmissionPending() || ( m_pStagingCache != nullptr && m_pStagingCache != &rCache ) ) {
		return SIRContainerResult::ContainerBusy;
	}
	if ( !rCache.canSubmit() ) {
		return SIRContainerResult::ContainerInvalidArgument;
	}
	const uint64_t nVersion = rCache.getPublishedVersion() + 1u;
	const SIRGPUPageDirectorySnapshotDesc desc = {
		rCache.getTable().getStagedData(), rCache.getVirtualPageCount(), nVersion, rCache.getTable().getDirtyPageIds(), rCache.getTable().getDirtyCount() };
	SIRGPUPageSubmissionResult submission = {};
	if ( !m_pBackend->submitDirectorySnapshot( desc, submission ) ) {
		return SIRContainerResult::ContainerOutOfMemory;
	}
	if ( submission.nTransferTicket == 0 || submission.nSnapshot == 0 || submission.nSnapshot == m_nActiveSnapshot ) {
		return SIRContainerResult::ContainerInvalidHandle;
	}
	m_pPendingCache = &rCache;
	m_pStagingCache = &rCache;
	m_nTicket = submission.nTransferTicket;
	m_nNextSnapshot = submission.nSnapshot;
	rCache.setSubmissionPending( true );
	return SIRContainerResult::Ok;
}

SIRContainerResult SIRGPUPageTablePublisher::pollPublish( SIRGPUPageCache& rCache, uint64_t nOldSnapshotLastUseFence ) noexcept
{
	if ( m_pPendingCache != &rCache || m_pBackend == nullptr ) {
		return SIRContainerResult::ContainerInvalidArgument;
	}
	if ( !m_pBackend->isTransferComplete( m_nTicket ) ) {
		return SIRContainerResult::ContainerBusy;
	}
	const SIRContainerResult eResult = rCache.commit( nOldSnapshotLastUseFence );
	if ( eResult != SIRContainerResult::Ok ) {
		return eResult;
	}
	if ( m_nActiveSnapshot != 0 ) {
		m_pBackend->retireSnapshot( m_nActiveSnapshot, nOldSnapshotLastUseFence );
	}
	m_nActiveSnapshot = m_nNextSnapshot;
	m_nNextSnapshot = 0;
	m_nTicket = 0;
	m_pPendingCache = nullptr;
	m_pStagingCache = nullptr;
	return SIRContainerResult::Ok;
}

SIRContainerResult SIRGPUPageTablePublisher::cancelStaging( SIRGPUPageCache& rCache ) noexcept
{
	if ( m_pPendingCache != nullptr || rCache.isSubmissionPending() || ( m_pStagingCache != nullptr && m_pStagingCache != &rCache ) ) {
		return SIRContainerResult::ContainerBusy;
	}
	if ( m_pBackend == nullptr ) {
		return SIRContainerResult::ContainerInvalidArgument;
	}
	m_pBackend->discardPendingUploads();
	rCache.rollback();
	m_pStagingCache = nullptr;
	return SIRContainerResult::Ok;
}

uint64_t SIRGPUPageTablePublisher::getActiveSnapshot( void ) const noexcept
{
	return m_nActiveSnapshot;
}

bool SIRGPUPageTablePublisher::hasPendingPublication( void ) const noexcept
{
	return m_pPendingCache != nullptr;
}

SIRContainerResult SIRGPUPageTablePublisher::retireActiveSnapshot( uint64_t nLastUseFence ) noexcept
{
	if ( m_pPendingCache != nullptr || m_pStagingCache != nullptr || m_pBackend == nullptr ) {
		return SIRContainerResult::ContainerBusy;
	}
	if ( m_nActiveSnapshot != 0 ) {
		m_pBackend->retireSnapshot( m_nActiveSnapshot, nLastUseFence );
		m_nActiveSnapshot = 0;
	}
	return SIRContainerResult::Ok;
}
