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

#ifndef __SIR_MESH_H__
#define __SIR_MESH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRMeshTypes.h"
#include <Core/Containers/Sequences/SIRVector.h>

class SIRMeshCache;

/**
 * @brief One immutable logical mesh resource shared by scene instances.
 *
 * This is an INDEX CACHE, not an owner of meshlet descriptors or GPU memory.
 * Index i refers to a stable global meshlet ID assigned by SIRMeshCache.
 * SIRMeshletGroup::m_firstMeshlet/m_meshletCount index this local array;
 * the groups describe LOD replacement ranges for this ONE asset.
 *
 * The scene's SIRMeshInstance3D owns its own Transform3D and references this
 * resource. The transform is never baked into a globally cached meshlet.
 */
class SIRMesh final
{
public:
	explicit SIRMesh( const SIRContainerAllocator *pAllocator ) noexcept;
	SIRMesh( const SIRMesh& ) = delete;
	SIRMesh& operator=( const SIRMesh& ) = delete;

	SIRSpan<const SIRMeshletID> getMeshletIDs( void ) const noexcept;
	SIRSpan<const SIRMeshletGroup> getGroups( void ) const noexcept;
	SIRMeshletID getMeshletID( uint32_t iLocalMeshlet ) const noexcept;
	uint32_t getAssetIndex( void ) const noexcept;
	bool isRegistered( void ) const noexcept;

	// Explicit resource lifecycle boundary. The registering cache prepares
	// the ID/group vectors and transfers them without copying their elements.
	// Precondition: this mesh is unregistered, and the caller serialized
	// global cache registration. Only the cache owns the referenced IDs.
	void attachRegistration( const SIRMeshCache& rOwner, uint32_t iAsset, SIRVector<SIRMeshletID>& rIDs, SIRVector<SIRMeshletGroup>& rGroups ) noexcept;

	// The cache must retire every residency mapping before detaching.
	// isOwnedByCache() is a registration-boundary check, not a draw-path check.
	bool isOwnedByCache( const SIRMeshCache& rOwner ) const noexcept;
	void detachRegistration( void ) noexcept;

private:
	SIRVector<SIRMeshletID> m_meshletIDs;
	SIRVector<SIRMeshletGroup> m_groups;
	uint32_t m_iAssetIndex = std::numeric_limits<uint32_t>::max();
	const SIRMeshCache *m_pOwnerCache = nullptr;
};

#endif // __SIR_MESH_H__
