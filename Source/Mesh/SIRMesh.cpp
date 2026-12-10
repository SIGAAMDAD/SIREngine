/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIRMesh.h"

SIRMesh::SIRMesh( const SIRContainerAllocator *pAllocator ) noexcept
	: m_meshletIDs( pAllocator ),
	  m_groups( pAllocator )
{
}

SIRSpan<const SIRMeshletID> SIRMesh::getMeshletIDs( void ) const noexcept
{
	return SIRSpan<const SIRMeshletID>( m_meshletIDs.data(), m_meshletIDs.size() );
}

SIRSpan<const SIRMeshletGroup> SIRMesh::getGroups( void ) const noexcept
{
	return SIRSpan<const SIRMeshletGroup>( m_groups.data(), m_groups.size() );
}

SIRMeshletID SIRMesh::getMeshletID( uint32_t iLocalMeshlet ) const noexcept
{
	// The local meshlet ordinal is validated by the cooker/LOD selector.
	return m_meshletIDs[iLocalMeshlet];
}

uint32_t SIRMesh::getAssetIndex( void ) const noexcept
{
	return m_iAssetIndex;
}

bool SIRMesh::isRegistered( void ) const noexcept
{
	return m_iAssetIndex != std::numeric_limits<uint32_t>::max();
}

void SIRMesh::attachRegistration( const SIRMeshCache& rOwner, uint32_t iAsset, SIRVector<SIRMeshletID>& rIDs, SIRVector<SIRMeshletGroup>& rGroups ) noexcept
{
	// Registration has already been validated and prepared by the cache.
	// Swap transfers the ID and group arrays without allocations or copies.
	m_meshletIDs.swap( rIDs );
	m_groups.swap( rGroups );
	m_iAssetIndex = iAsset;
	m_pOwnerCache = &rOwner;
}

bool SIRMesh::isOwnedByCache( const SIRMeshCache& rOwner ) const noexcept
{
	return m_pOwnerCache == &rOwner;
}

void SIRMesh::detachRegistration( void ) noexcept
{
	m_meshletIDs.clear();
	m_groups.clear();
	m_iAssetIndex = UINT32_MAX;
	m_pOwnerCache = nullptr;
}
