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

#ifndef __SIR_MESH_CACHE_H__
#define __SIR_MESH_CACHE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRMesh.h"
#include <Core/Containers/PageTables/SIRPageTable.h>
#include <Core/Containers/Sequences/SIRVector.h>

class SIRCookedMesh;

/**
 * @brief Global meshlet warehouse for SIR Engine's virtualized geometry system.
 *
 * THE LEGO ANALOGY
 *
 * Think of a 3D model as a LEGO castle. Instead of storing an assembled castle
 * for every object in the world, SIR Engine breaks geometry into small LEGO
 * pieces (meshlets), stores them in one global warehouse (SIRMeshCache), and
 * gives each model an instruction booklet (SIRMesh) listing its pieces.
 *
 * SIRMeshCooker is the LEGO factory:
 *   1. Accepts indexed geometry and uses meshoptimizer to deduplicate,
 *      optimize, simplify, and construct meshlets.
 *   2. Quantizes positions, normals, tangents, and UVs, then densely packs
 *      five streams: positions, normals, tangents, UVs, and triangle indices.
 *      Each meshlet describes its own vertex counts, local triangle indices,
 *      encoding formats, bounds, material, and attribute offsets.
 *   3. Builds LOD representations. Discrete LODs simplify entire meshes;
 *      cluster LODs pair compatible meshlet groups into binary refinement
 *      trees, generating simplified parent meshlets while retaining children.
 *   4. Builds conventional HLOD proxies by combining and simplifying static
 *      mesh instances. These proxies are ordinary cooked meshes and enter
 *      the same global warehouse.
 *
 * SIRMesh is the LEGO instruction booklet:
 *   - Contains an ordered index cache of globally registered meshlet IDs.
 *   - Contains asset-local LOD groups referencing ranges of that index cache.
 *   - Owns neither the meshlet descriptors nor their physical geometry.
 *   - Can be shared by any number of SIRMeshInstance3D scene nodes.
 *
 * SIRMeshCache is the warehouse and inventory manager:
 *   - Owns the global meshlet descriptor registry and residency information.
 *   - Converts cooked, asset-local meshlet indices into unique global IDs.
 *   - Keeps each ID stable across streaming, eviction, and relocation.
 *   - Uses an index/generation pair to prevent stale references after unload.
 *   - Reassembles a requested meshlet's five cooked attribute streams into
 *     one contiguous upload record, suballocated in shared GPU geometry memory.
 *   - Maintains global ID -> physical slot -> buffer offset mappings through
 *     SIRGPUPageTable. Physical locations may change without changing IDs.
 *   - Stages and publishes residency changes after external RHI transfers
 *     and synchronization. The RHI owns the actual GPU allocations.
 *
 * SIRMeshInstance3D is someone placing the LEGO castle:
 *   - References a shared SIRMesh and supplies its own world transform.
 *   - Rendering selects appropriate LOD groups, resolves their global IDs,
 *     fetches resident meshlets, and decodes their local vertex attributes.
 *   - The shader applies the instance transform to those local vertices,
 *     producing one coherent world-space mesh from independent meshlets.
 *   - Multiple instances reuse identical cached geometry with different
 *     transforms; geometry is not duplicated per scene instance.
 *
 * LOD is the LEGO replacement system:
 *   - Nearby objects use detailed child pieces.
 *   - Distant objects can use simplified parent pieces.
 *   - HLOD replaces collections of static objects with larger proxy models.
 *   - All representations share one global meshlet cache and residency system.
 *
 * CORE INVARIANTS
 *   - SIRMesh owns references; SIRMeshCache owns registered meshlets.
 *   - Cooked indices, global meshlet IDs, and physical slots are distinct.
 *   - Every registered meshlet has a unique live ID; instances share IDs.
 *   - Eviction removes residency, not logical meshlet identity.
 *   - Geometry is densely packed; 64 KiB I/O pages impose no record padding.
 *   - LOD relationships are asset-local and survive physical relocation.
 *   - GPU publication and retirement are externally synchronized.
 *
 * In short:
 *   COOKER makes LEGO pieces -> CACHE stores them -> MESH lists their IDs ->
 *   LOD chooses the pieces -> INSTANCE places them -> SHADER renders them.
 *
 * One global warehouse, many instruction booklets, unlimited conceptual
 * placements, and only the geometry required by the current scene resident.
 */
class SIRMeshCache final
{
public:
	explicit SIRMeshCache( const SIRContainerAllocator *pAllocator ) noexcept;
	SIRMeshCache( const SIRMeshCache& ) = delete;
	SIRMeshCache& operator=( const SIRMeshCache& ) = delete;

	bool initialize( uint32_t nGlobalMeshlets, uint32_t nPhysicalSlots, uint32_t nRequestCapacity, uint64_t nBudgetBytes ) noexcept;

	// Assigns unique live IDs. The cache owns a descriptor copy for every
	// meshlet; the mesh owns only the ordered ID array and LOD groups.
	bool registerMesh( const SIRCookedMesh& rCooked, SIRMesh& rMesh ) noexcept;
	// The caller first evicts and retires all resident meshlets. Unregister
	// advances generations so old IDs cannot alias subsequent registrations.
	bool unregisterMesh( SIRMesh& rMesh ) noexcept;

	const SIRCachedMeshlet *getMeshlet( SIRMeshletID id ) const noexcept;
	const SIRMeshHeader *getAssetHeader( SIRMeshletID id ) const noexcept;
	SIRSpan<const SIRCachedMeshlet> getGlobalMeshlets( void ) const noexcept;
	bool getGPUDescriptor( SIRMeshletID id, SIRMeshletGPUDescriptor& rOutput ) const noexcept;
	bool getGPUAssetHeader( SIRMeshletID id, SIRMeshGPUAssetHeader& rOutput ) const noexcept;
	SIRMeshletGPUSlot getGPUSlot( uint32_t iSlot ) const noexcept;

	// Reassemble an individual meshlet from the densely packed cooked asset.
	// rOutput owns transient upload bytes, ordered P/N/T/UV/indices; the global
	// descriptor contains offsets relative to this one contiguous record.
	bool buildMeshletUpload( SIRMeshletID id, const SIRCookedMesh& rSource, SIRVector<uint8_t>& rOutput ) const noexcept;

	// The selected semantic/quality payload is separate from meshlet geometry.
	// External streaming/RHI owns physical placement and synchronization.
	bool buildAttributeUpload( SIRMeshletID id, const SIRCookedMesh& rSource, SIRMeshAttributeSelection selection, SIRVector<uint8_t>& rOutput ) const noexcept;
	const SIRMeshletAttributes *getAttributeTable( SIRMeshletID id ) const noexcept;
	SIRSpan<const uint16_t> getJointPalette( SIRMeshletID id ) const noexcept;

	// Attribute page keys: (global meshlet index * 18) + semantic * 3 + quality.
	// No geometry-ID changes occur when an attribute tier is evicted or promoted.
	bool stageAttribute( SIRMeshletID id, SIRMeshAttributeSelection selection, uint32_t iSlot, uint64_t nOffset ) noexcept;
	bool stageAttributeSuballocated( SIRMeshletID id, SIRMeshAttributeSelection selection, uint32_t iSlot, uint64_t& rnOffset ) noexcept;
	bool stageAttributeEviction( SIRMeshletID id, SIRMeshAttributeSelection selection ) noexcept;
	bool tryResolveAttribute( SIRMeshletID id, SIRMeshAttributeSelection selection, SIRMeshAttributeBinding& rBinding ) const noexcept;
	const SIRGPUPageTable& getAttributePageTable( void ) const noexcept;
	SIRSpan<const SIRMeshAttributeSlot> getAttributeSlots( void ) const noexcept;
	SIRMeshAttributeGPUSlot getAttributeGPUSlot( uint32_t iSlot ) const noexcept;

	// Explicit placement or 16-byte-aligned suballocation, no 64-KiB
	// boundary restriction. The RHI owns the backing buffer and copy command.
	bool stageMeshlet( SIRMeshletID id, uint32_t iSlot, uint64_t nOffset ) noexcept;
	bool stageMeshletSuballocated( SIRMeshletID id, uint32_t iSlot, uint64_t& rnOffset ) noexcept;
	bool stageEviction( SIRMeshletID id ) noexcept;
	bool acknowledgePublication( void ) noexcept;
	void rollback( void ) noexcept;

	bool tryResolveMeshlet( SIRMeshletID id, SIRMeshletBinding& rBinding ) const noexcept;
	bool tryResolveMeshlet( const SIRMesh& rMesh, uint32_t iLocalMeshlet, SIRMeshletBinding& rBinding ) const noexcept;

	SIRContainerResult enqueueRequests( const SIRMeshletRequest *pRequests, uint32_t nCount ) noexcept;
	SIRContainerResult dequeueRequests( SIRMeshletRequest *pRequests, uint32_t nCount ) noexcept;
	SIRContainerResult enqueueAttributeRequests( const SIRMeshAttributeRequest *pRequests, uint32_t nCount ) noexcept;
	SIRContainerResult dequeueAttributeRequests( SIRMeshAttributeRequest *pRequests, uint32_t nCount ) noexcept;

	const SIRGPUPageTable& getPageTable( void ) const noexcept;
	SIRSpan<const SIRMeshCacheSlot> getPhysicalSlots( void ) const noexcept;
	uint64_t getPublishedVersion( void ) const noexcept;

private:
	const SIRContainerAllocator *m_pAllocator;
	SIRGPUPageTable m_pageTable; // one virtual entry per global meshlet index
	SIRGPUPageTable m_attributePageTable; // one entry per global meshlet/semantic/quality
	SIRVector<SIRCachedMeshlet> m_meshlets;
	SIRVector<SIRMeshletAttributes> m_attributeSets; // cold; separate from hot descriptors
	SIRVector<uint16_t> m_jointPalette; // global, shared palette storage
	SIRVector<SIRMeshJointPaletteBlock> m_freeJointPaletteBlocks;
	SIRVector<SIRMeshJointPaletteBlock> m_assetJointPaletteBlocks;
	SIRVector<SIRMeshHeader> m_assetHeaders;
	SIRVector<uint32_t> m_freeMeshletIndices;
	SIRVector<uint32_t> m_freeAssetIndices;
	SIRVector<SIRMeshCacheSlot> m_physicalSlots;
	SIRVector<SIRMeshAttributeSlot> m_attributeSlots;
	SIRBatchMpmcQueue<SIRMeshletRequest> m_requests;
	SIRBatchMpmcQueue<SIRMeshAttributeRequest> m_attributeRequests;
	uint32_t m_nNextMeshlet = 0;
	uint64_t m_nBudgetBytes = 0;
	bool m_bInitialized = false;
};

#endif // __SIR_MESH_CACHE_H__
