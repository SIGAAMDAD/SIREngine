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

#ifndef __SIR_GRAPHICS_GPU_PAGE_CACHE_H__
#define __SIR_GRAPHICS_GPU_PAGE_CACHE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/SIRGPUPageTable.h>

/** GPU physical-page ownership states; independent of virtual resource identities. */
enum class SIRGPUPhysicalPageState : uint8_t
{
	GpuPageFree,
	GpuPageStaged,
	GpuPageResident,
	GpuPageRetired
};

struct SIRGPUPhysicalPageSlot
{
	uint64_t nRetireFence;
	uint32_t iOwnerVirtual;
	SIRGPUPhysicalPageState eState;
	bool bUploaded;
};
class SIRGPUPageTablePublisher;

/**
 * @brief CPU control plane for a fixed-size GPU physical page pool.
 *
 * The cache does NOT allocate the GPU buffer or upload bytes: its backend does.
 * It controls only physical slot ownership, the free-index stack, and the page
 * directory. Each page must be staged into a distinct Free physical slot and
 * uploaded before its directory entry may be submitted for publication.
 *
 * Eviction/replacement removes an old mapping at publication but retains the
 * old physical slot in RETIRED until collectCompleted(lastGraphicsUseFence)
 * observes a completed fence at least as new as the supplied retirement fence.
 * The caller must provide the *last possible GPU read* of the old directory,
 * including any queue waits. This avoids recycling bytes still used by GPU work.
 *
 * All methods require external single-writer serialization. A publication
 * can be outstanding while older immutable GPU snapshots are still in use.
 * No allocation occurs after tryInit. SIRActive staged/retired slot queues avoid
 * scanning the physical pool, and dirty-directory IDs avoid scanning the full
 * virtual address space when switching GPU-visible mappings.
 */
class SIRGPUPageCache final
{
public:
	explicit SIRGPUPageCache( const SIRContainerAllocator *pAllocator ) noexcept;
	SIRGPUPageCache( const SIRGPUPageCache& ) = delete;
	SIRGPUPageCache( SIRGPUPageCache&& ) = delete;
	~SIRGPUPageCache() noexcept;
	SIRGPUPageCache& operator=( const SIRGPUPageCache& ) = delete;
	SIRGPUPageCache& operator=( SIRGPUPageCache&& ) = delete;

	[[nodiscard]] SIRContainerResult tryInit( uint32_t nVirtualPages, uint32_t nPhysicalSlots, uint32_t nPageBytes ) noexcept;
	/** Reserve an unused physical slot and stage a new mapping; upload must follow. */
	[[nodiscard]] SIRContainerResult tryStagePage( uint32_t iVirtualPage, uint32_t& riPhysicalSlot ) noexcept;
	/** Stage removal of a currently published virtual mapping. */
	[[nodiscard]] SIRContainerResult tryStageEviction( uint32_t iVirtualPage ) noexcept;
	[[nodiscard]] SIR_FORCEINLINE bool find( uint32_t iVirtualPage, uint32_t& riPhysicalSlot ) const noexcept;
	[[nodiscard]] uint32_t getFreeSlotCount( void ) const noexcept;
	[[nodiscard]] uint32_t getPageBytes( void ) const noexcept;
	[[nodiscard]] uint32_t getVirtualPageCount( void ) const noexcept;
	[[nodiscard]] uint32_t getPhysicalSlotCount( void ) const noexcept;
	[[nodiscard]] uint64_t getPublishedVersion( void ) const noexcept;
	[[nodiscard]] const SIRGPUPageTable& getTable( void ) const noexcept;
	[[nodiscard]] const SIRGPUPhysicalPageSlot *getSlot( uint32_t iPhysicalSlot ) const noexcept;
	/** Reclaim RETIRED slots once all possible old readers have completed. */
	[[nodiscard]] uint32_t collectCompleted( uint64_t nCompletedGraphicsFence ) noexcept;
	/** Caller must drain all GPU users and the publisher before shutdown. */
	void clearAndRelease( void ) noexcept;

private:
	friend class SIRGPUPageTablePublisher;
	[[nodiscard]] SIRContainerResult markUploaded( uint32_t iVirtualPage ) noexcept;
	[[nodiscard]] bool canSubmit( void ) const noexcept;
	[[nodiscard]] SIRContainerResult commit( uint64_t nOldSnapshotLastUseFence ) noexcept;
	void rollback( void ) noexcept;
	void setSubmissionPending( bool bPending ) noexcept;
	[[nodiscard]] bool isSubmissionPending( void ) const noexcept;

	const SIRContainerAllocator *m_pAllocator;
	SIRGPUPageTable m_Table;
	SIRGPUPhysicalPageSlot *m_pSlots = nullptr;
	uint32_t *m_pFreeIndices = nullptr;
	// Fixed-capacity cold-path work queues. The read-mostly slot array is not scanned.
	uint32_t *m_pStagedSlotIndices = nullptr;
	uint32_t *m_pRetiredSlotIndices = nullptr;
	uint32_t m_nStagedCount = 0;
	uint32_t m_nPendingUploads = 0;
	uint32_t m_nRetiredCount = 0;
	uint32_t m_nPhysicalSlots = 0;
	uint32_t m_nFreeCount = 0;
	uint32_t m_nPageBytes = 0;
	bool m_bSubmissionPending = false;
};

// SIRFrame-hot CPU lookup: avoid crossing the translation-unit boundary.
SIR_FORCEINLINE bool SIRGPUPageCache::find( uint32_t iVirtualPage, uint32_t& riPhysicalSlot ) const noexcept
{
	return m_Table.find( iVirtualPage, riPhysicalSlot );
}

/**
 * @brief Rendering backend boundary for asynchronous GPU page-table publication.
 *
 * uploadPhysicalPage copies bytes to backend-owned *staging* before returning.
 * submitDirectorySnapshot MUST atomically consume all prior staged uploads,
 * create a distinct immutable GPU directory, and return its transfer ticket
 * and snapshot handle. If it fails, no public GPU snapshot becomes visible.
 * The transfer ticket completes only after the physical uploads and directory
 * upload are both GPU-visible. Separate GPU draws choose the published snapshot
 * and keep it alive through their completion fence.
 * retireSnapshot defers destruction of a former directory until the supplied
 * graphics fence completes. discardPendingUploads cancels staged CPU copies.
 *
 * Implementations are driver-specific; this header performs no Vulkan/D3D/GL
 * calls or invents graphics-device objects. Tokens are backend-owned uint64_t.
 */
/**
 * @brief POD description of a complete immutable GPU directory candidate.
 * pDirectory contains all nEntries mappings. pDirtyPageIds contains only the
 * distinct entries modified since the last acknowledged publication. Both
 * pointers remain valid during submitDirectorySnapshot only; the backend must
 * synchronously copy or consume them before returning.
 * A backend may apply dirty entries to a private copy of the preceding GPU
 * snapshot. It must never modify an old snapshot still used by GPU work.
 */
struct SIRGPUPageDirectorySnapshotDesc
{
	const uint32_t *pDirectory;
	uint32_t nEntries;
	uint64_t nVersion;
	// Optional changed-page list. A backend may use it to create a private
	// differential snapshot, but must preserve the old immutable snapshot.
	const uint32_t *pDirtyPageIds;
	uint32_t nDirtyPages;
};

/** Backend-issued asynchronous transfer and snapshot identities. */
struct SIRGPUPageSubmissionResult
{
	uint64_t nTransferTicket;
	uint64_t nSnapshot;
};

class ISIRGPUPageUploadBackend
{
public:
	virtual ~ISIRGPUPageUploadBackend() noexcept = default;
	[[nodiscard]] virtual bool uploadPhysicalPage( uint32_t iPhysicalSlot, const void *pBytes, uint32_t nBytes ) noexcept = 0;
	[[nodiscard]] virtual bool submitDirectorySnapshot( const SIRGPUPageDirectorySnapshotDesc& rDesc, SIRGPUPageSubmissionResult& rResult ) noexcept = 0;
	[[nodiscard]] virtual bool isTransferComplete( uint64_t nTransferTicket ) const noexcept = 0;
	virtual void retireSnapshot( uint64_t nSnapshot, uint64_t nGraphicsFence ) noexcept = 0;
	virtual void discardPendingUploads( void ) noexcept = 0;
};

/**
 * @brief Two-phase, transfer-fence-gated publication coordinator.
 *
 * uploadStagedPage transfers bytes to backend-owned staging and marks the
 * physical slot ready. beginPublish submits the complete staged directory plus
 * the sparse change list; the backend creates a private directory snapshot
 * and locks all cache mutations; pollPublish only commits the CPU directory
 * once the backend reports that its transfer fence is complete. The caller
 * supplies the last-use graphics fence at that switch, after completing all
 * old-snapshot draw submissions. Old physical slots and old GPU directory
 * snapshots retire against that same last-use fence.
 * No physical slot is implicitly uploaded or overwritten on publication.
 * One publisher is paired with one staging cache at a time, and must have
 * exclusive use of its backend staging queue. The backend and cache must outlive the publisher. For normal shutdown the
 * caller drains work, releases the final GPU snapshot through the backend,
 * and then destroys these objects in dependency order.
 */
class SIRGPUPageTablePublisher final
{
public:
	explicit SIRGPUPageTablePublisher( ISIRGPUPageUploadBackend *pBackend ) noexcept;
	SIRGPUPageTablePublisher( const SIRGPUPageTablePublisher& ) = delete;
	SIRGPUPageTablePublisher( SIRGPUPageTablePublisher&& ) = delete;
	~SIRGPUPageTablePublisher() noexcept = default;
	SIRGPUPageTablePublisher& operator=( const SIRGPUPageTablePublisher& ) = delete;
	SIRGPUPageTablePublisher& operator=( SIRGPUPageTablePublisher&& ) = delete;

	[[nodiscard]] SIRContainerResult uploadStagedPage( SIRGPUPageCache& rCache, uint32_t iVirtualPage, const void *pBytes, uint32_t nBytes ) noexcept;
	[[nodiscard]] SIRContainerResult beginPublish( SIRGPUPageCache& rCache ) noexcept;
	/** BUSY until the transfer ticket is complete; OK after the atomic switch. */
	[[nodiscard]] SIRContainerResult pollPublish( SIRGPUPageCache& rCache, uint64_t nOldSnapshotLastUseFence ) noexcept;
	/** Discard unsubmitted work; does not cancel an already submitted transfer. */
	[[nodiscard]] SIRContainerResult cancelStaging( SIRGPUPageCache& rCache ) noexcept;
	[[nodiscard]] uint64_t getActiveSnapshot( void ) const noexcept;
	[[nodiscard]] bool hasPendingPublication( void ) const noexcept;
	/** Retire the final snapshot on shutdown, after all users have been fenced. */
	[[nodiscard]] SIRContainerResult retireActiveSnapshot( uint64_t nLastUseFence ) noexcept;

private:
	ISIRGPUPageUploadBackend *m_pBackend;
	SIRGPUPageCache *m_pPendingCache = nullptr;
	SIRGPUPageCache *m_pStagingCache = nullptr;
	uint64_t m_nTicket = 0;
	uint64_t m_nNextSnapshot = 0;
	uint64_t m_nActiveSnapshot = 0;
};

#endif // __SIR_GRAPHICS_GPU_PAGE_CACHE_H__
