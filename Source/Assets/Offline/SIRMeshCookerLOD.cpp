/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIRMeshCooker.h"
#include <Core/Containers/Views/SIRSpan.h>
#include <meshoptimizer.h>

// meshoptimizer is an offline dependency of SIRMeshCooker. No optimizer
// objects or third-party LOD hierarchy types enter the runtime ABI.
#include <cmath>
#include <cstring>
#include <cfloat>
#include <cstddef>
#include <utility>

struct SIRMeshOptRange
{
	uint32_t iFirstVertex;
	uint32_t nVertexCount;
	uint32_t iFirstIndex;
	uint32_t nIndexCount;
	uint32_t iMaterial;
	uint32_t iGroup;
	uint32_t iRefinedGroup;
	bool bLightmapped = false;
	bool bSkinned = false;
};

// Meshoptimizer's scratch storage is kept entirely outside the runtime mesh.
struct SIRMeshOptScratch
{
	explicit SIRMeshOptScratch( const SIRContainerAllocator *pAllocator ) noexcept
		: vecVertices( pAllocator ),
		  vecIndices( pAllocator ),
		  vecRanges( pAllocator ),
		  vecGroups( pAllocator ),
		  vecPrepared( pAllocator )
	{
	}

	SIRVector<SIRMeshSourceVertex> vecVertices;
	SIRVector<uint8_t> vecIndices;
	SIRVector<SIRMeshOptRange> vecRanges;
	SIRVector<SIRMeshletGroup> vecGroups;
	SIRVector<SIRPreparedMeshlet> vecPrepared;
	bool bLightmapped = false;
	bool bSkinned = false;
};

static bool copySourceSurface(
	SIRSpan<const SIRMeshSourceVertex> vertices,
	SIRSpan<const uint32_t> indices,
	SIRVector<SIRMeshSourceVertex>& rVertices,
	SIRVector<uint32_t>& rIndices,
	const SIRContainerAllocator *pAllocator
) noexcept
{
	SIRVector<uint32_t> remap( pAllocator );
	if ( remap.tryResize( vertices.size() ) != SIRContainerResult::Ok ) {
		return false;
	}

	const size_t nUnique =
		meshopt_generateVertexRemap( remap.data(), indices.data(), indices.size(), vertices.data(), vertices.size(), sizeof( SIRMeshSourceVertex ) );
	if ( rVertices.tryResize( static_cast<uint32_t>( nUnique ) ) != SIRContainerResult::Ok ||
		 rIndices.tryResize( static_cast<uint32_t>( indices.size() ) ) != SIRContainerResult::Ok ) {
		return false;
	}

	meshopt_remapVertexBuffer( rVertices.data(), vertices.data(), vertices.size(), sizeof( SIRMeshSourceVertex ), remap.data() );
	meshopt_remapIndexBuffer( rIndices.data(), indices.data(), indices.size(), remap.data() );

	SIRVector<uint32_t> ordered( pAllocator );
	if ( ordered.tryResize( rIndices.size() ) != SIRContainerResult::Ok ) {
		return false;
	}

	meshopt_optimizeVertexCache( ordered.data(), rIndices.data(), rIndices.size(), rVertices.size() );
	meshopt_optimizeOverdraw(
		rIndices.data(), ordered.data(), ordered.size(), rVertices[0].szPosition, rVertices.size(), sizeof( SIRMeshSourceVertex ), 1.05f
	);

	SIRVector<SIRMeshSourceVertex> fetched( pAllocator );
	if ( fetched.tryResize( rVertices.size() ) != SIRContainerResult::Ok ) {
		return false;
	}
	const size_t nFetched =
		meshopt_optimizeVertexFetch( fetched.data(), rIndices.data(), rIndices.size(), rVertices.data(), rVertices.size(), sizeof( SIRMeshSourceVertex ) );
	fetched.tryResize( static_cast<uint32_t>( nFetched ) );
	rVertices = static_cast<SIRVector<SIRMeshSourceVertex>&&>( fetched );
	return true;
}

static bool appendMeshlets(
	SIRMeshOptScratch& rScratch,
	SIRSpan<const SIRMeshSourceVertex> vertices,
	SIRSpan<const uint32_t> indices,
	uint32_t iGroup,
	uint32_t iRefinedGroup,
	uint32_t nMaterial,
	const SIRMeshCookSettings& settings,
	const SIRContainerAllocator *pAllocator
) noexcept
{
	const size_t nBound = meshopt_buildMeshletsBound( indices.size(), settings.nMaxMeshletVertices, settings.nMaxMeshletTriangles );
	SIRVector<meshopt_Meshlet> meshlets( pAllocator );
	SIRVector<uint32_t> meshletVertices( pAllocator );
	SIRVector<uint8_t> meshletTriangles( pAllocator );
	if ( meshlets.tryResize( static_cast<uint32_t>( nBound ) ) != SIRContainerResult::Ok ||
		 meshletVertices.tryResize( static_cast<uint32_t>( indices.size() ) ) != SIRContainerResult::Ok ||
		 meshletTriangles.tryResize( static_cast<uint32_t>( indices.size() ) ) != SIRContainerResult::Ok ) {
		return false;
	}

	const size_t nMeshlets = meshopt_buildMeshlets(
		meshlets.data(),
		meshletVertices.data(),
		meshletTriangles.data(),
		indices.data(),
		indices.size(),
		vertices[0].szPosition,
		vertices.size(),
		sizeof( SIRMeshSourceVertex ),
		settings.nMaxMeshletVertices,
		settings.nMaxMeshletTriangles,
		0.0f
	);

	for ( size_t iMeshlet = 0; iMeshlet < nMeshlets; ++iMeshlet ) {
		const meshopt_Meshlet& rMeshlet = meshlets[iMeshlet];
		uint32_t *pVertexRemap = meshletVertices.data() + rMeshlet.vertex_offset;
		uint8_t *pTriangles = meshletTriangles.data() + rMeshlet.triangle_offset;
		meshopt_optimizeMeshlet( pVertexRemap, pTriangles, rMeshlet.triangle_count, rMeshlet.vertex_count );

		SIRMeshOptRange range{};
		range.iFirstVertex = rScratch.vecVertices.size();
		range.iFirstIndex = rScratch.vecIndices.size();
		range.nVertexCount = rMeshlet.vertex_count;
		range.nIndexCount = rMeshlet.triangle_count * 3;
		range.iMaterial = nMaterial;
		range.iGroup = iGroup;
		range.iRefinedGroup = iRefinedGroup;
		range.bLightmapped = rScratch.bLightmapped;
		range.bSkinned = rScratch.bSkinned;

		if ( rScratch.vecVertices.tryResize( range.iFirstVertex + range.nVertexCount ) != SIRContainerResult::Ok ||
			 rScratch.vecIndices.tryResize( range.iFirstIndex + range.nIndexCount ) != SIRContainerResult::Ok ) {
			return false;
		}
		for ( uint32_t iVertex = 0; iVertex < range.nVertexCount; ++iVertex ) {
			rScratch.vecVertices[range.iFirstVertex + iVertex] = vertices[pVertexRemap[iVertex]];
		}
		std::memcpy( rScratch.vecIndices.data() + range.iFirstIndex, pTriangles, range.nIndexCount );
		if ( rScratch.vecRanges.tryPushBack( range ) != SIRContainerResult::Ok ) {
			return false;
		}
	}
	return true;
}

static void measureLODGroup( SIRSpan<const SIRMeshSourceVertex> vertices, SIRSpan<const uint32_t> indices, SIRMeshletGroup& rGroup ) noexcept
{
	float szMin[3] = { FLT_MAX, FLT_MAX, FLT_MAX };
	float szMax[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
	for ( size_t iIVertexIndex = 0; iIVertexIndex < indices.size(); iIVertexIndex++ ) {
		const uint32_t iVertex = indices[iIVertexIndex];
		for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
			const float fPosition = vertices[iVertex].szPosition[iAxis];
			szMin[iAxis] = fPosition < szMin[iAxis] ? fPosition : szMin[iAxis];
			szMax[iAxis] = fPosition > szMax[iAxis] ? fPosition : szMax[iAxis];
		}
	}
	float fRadius2 = 0.0f;
	for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
		rGroup.center[iAxis] = ( szMin[iAxis] + szMax[iAxis] ) * 0.5f;
		const float fExtent = ( szMax[iAxis] - szMin[iAxis] ) * 0.5f;
		fRadius2 += fExtent * fExtent;
	}
	rGroup.fRadius = std::sqrt( fRadius2 );
}

static bool appendLOD(
	SIRMeshOptScratch& rScratch,
	const SIRMeshCookSettings& settings,
	SIRSpan<const SIRMeshSourceVertex> vertices,
	SIRSpan<const uint32_t> indices,
	uint32_t nMaterial,
	const SIRContainerAllocator *pAllocator
) noexcept
{
	SIRVector<uint32_t> current( pAllocator );
	if ( current.tryResize( static_cast<uint32_t>( indices.size() ) ) != SIRContainerResult::Ok ) {
		return false;
	}
	std::memcpy( current.data(), indices.data(), indices.size() * sizeof( uint32_t ) );

	const float szWeights[9] = { 0.5f, 0.5f, 0.5f, 0.3f, 0.3f, 0.3f, 0.0f, 1.0f, 1.0f };
	uint32_t iPreviousGroup = SIR_MESH_INVALID_GROUP;
	float fAccumulatedError = 0.0f;

	for ( uint32_t iLOD = 0; iLOD < settings.nLODCount; ++iLOD ) {
		if ( iLOD > 0 ) {
			SIRVector<uint32_t> reduced( pAllocator );
			if ( reduced.tryResize( current.size() ) != SIRContainerResult::Ok ) {
				return false;
			}
			const size_t nTarget = ( ( size_t( current.size() ) / 3 ) * settings.fLODRatio ) * 3;
			if ( nTarget < 3 ) {
				break;
			}
			float fError = 0.0f;
			const size_t nResult = meshopt_simplifyWithAttributes(
				reduced.data(),
				current.data(),
				current.size(),
				vertices[0].szPosition,
				vertices.size(),
				sizeof( SIRMeshSourceVertex ),
				vertices[0].szNormal,
				sizeof( SIRMeshSourceVertex ),
				szWeights,
				9,
				nullptr,
				nTarget,
				FLT_MAX,
				meshopt_SimplifyErrorAbsolute | meshopt_SimplifyLockBorder,
				&fError
			);
			if ( nResult < 3 || nResult >= current.size() ) {
				break;
			}
			reduced.tryResize( static_cast<uint32_t>( nResult ) );
			current = static_cast<SIRVector<uint32_t>&&>( reduced );
			fAccumulatedError += fError;
			meshopt_optimizeVertexCache( current.data(), current.data(), current.size(), vertices.size() );
		}

		const uint32_t iGroup = rScratch.vecGroups.size();
		SIRMeshletGroup group{};
		measureLODGroup( vertices, SIRSpan<const uint32_t>( current.data(), current.size() ), group );
		group.fError = fAccumulatedError;
		group.nDepth = iLOD;
		group.iFirstMeshlet = rScratch.vecRanges.size();
		group.iRefinedGroup = iPreviousGroup;
		group.iMaterial = nMaterial;

		if ( !appendMeshlets(
				 rScratch, vertices, SIRSpan<const uint32_t>( current.data(), current.size() ), iGroup, iPreviousGroup, nMaterial, settings, pAllocator
			 ) ) {
			return false;
		}
		group.nMeshletCount = rScratch.vecRanges.size() - group.iFirstMeshlet;
		if ( rScratch.vecGroups.tryPushBack( group ) != SIRContainerResult::Ok ) {
			return false;
		}
		if ( iPreviousGroup != SIR_MESH_INVALID_GROUP ) {
			rScratch.vecGroups[iPreviousGroup].iParentGroup = iGroup;
		}
		iPreviousGroup = iGroup;
	}
	return true;
}

static bool buildPreparedSpans( SIRMeshOptScratch& rScratch ) noexcept
{
	for ( size_t iRangeIndex = 0; iRangeIndex < rScratch.vecRanges.size(); iRangeIndex++ ) {
		const SIRMeshOptRange& range = rScratch.vecRanges[iRangeIndex];
		SIRPreparedMeshlet prepared{};
		prepared.spVertices = SIRSpan<const SIRMeshSourceVertex>( rScratch.vecVertices.data() + range.iFirstVertex, range.nVertexCount );
		prepared.spTriangles = SIRSpan<const uint8_t>( rScratch.vecIndices.data() + range.iFirstIndex, range.nIndexCount );
		prepared.iMaterial = range.iMaterial;
		prepared.iGroup = range.iGroup;
		prepared.iRefinedGroup = range.iRefinedGroup;
		prepared.bLightmapped = range.bLightmapped;
		prepared.bSkinned = range.bSkinned;
		if ( rScratch.vecPrepared.tryPushBack( prepared ) != SIRContainerResult::Ok ) {
			return false;
		}
	}
	return true;
}

bool SIRMeshCooker::cookIndexed( SIRSpan<const SIRMeshIndexedSurface> surfaces, const SIRMeshCookSettings& settings, SIRCookedMesh& output ) noexcept
{
	// Caller guarantees valid triangle indices, finite attributes and supported meshlet limits.
	if ( surfaces.empty() || settings.nMaxMeshletVertices > 64 || settings.nMaxMeshletTriangles > 124 ) {
		return false;
	}

	SIRMeshOptScratch scratch( m_pAllocator );
	for ( size_t iSourceIndex = 0; iSourceIndex < surfaces.size(); iSourceIndex++ ) {
		const SIRMeshIndexedSurface& source = surfaces[iSourceIndex];
		scratch.bLightmapped = source.bLightmapped;
		scratch.bSkinned = source.bSkinned;
		SIRVector<SIRMeshSourceVertex> vertices( m_pAllocator );
		SIRVector<uint32_t> indices( m_pAllocator );
		if ( !copySourceSurface( source.spVertices, source.spIndices, vertices, indices, m_pAllocator ) ) {
			return false;
		}
		if ( !appendLOD(
				 scratch,
				 settings,
				 SIRSpan<const SIRMeshSourceVertex>( vertices.data(), vertices.size() ),
				 SIRSpan<const uint32_t>( indices.data(), indices.size() ),
				 source.iMaterial,
				 m_pAllocator
			 ) ) {
			return false;
		}
	}
	if ( !buildPreparedSpans( scratch ) ) {
		return false;
	}
	return packGenerated(
		SIRSpan<const SIRPreparedMeshlet>( scratch.vecPrepared.data(), scratch.vecPrepared.size() ),
		SIRSpan<const SIRMeshletGroup>( scratch.vecGroups.data(), scratch.vecGroups.size() ),
		settings,
		output
	);
}

// Transform static source geometry into a shared HLOD-local space. The caller
// selects the source instances making up a conventional spatial HLOD cluster.
static void transformHLODVertex( SIRMeshSourceVertex& rVertex, const float *pM ) noexcept
{
	const float fX = rVertex.szPosition[0];
	const float fY = rVertex.szPosition[1];
	const float fZ = rVertex.szPosition[2];
	rVertex.szPosition[0] = fX * pM[0] + fY * pM[4] + fZ * pM[8] + pM[12];
	rVertex.szPosition[1] = fX * pM[1] + fY * pM[5] + fZ * pM[9] + pM[13];
	rVertex.szPosition[2] = fX * pM[2] + fY * pM[6] + fZ * pM[10] + pM[14];

	// Inverse-transpose transforms normals correctly under nonuniform scaling.
	const float fA = pM[0], fB = pM[1], fC = pM[2];
	const float fD = pM[4], fE = pM[5], fF = pM[6];
	const float fG = pM[8], fH = pM[9], fI = pM[10];
	const float fDet = fA * ( fE * fI - fF * fH ) - fB * ( fD * fI - fF * fG ) + fC * ( fD * fH - fE * fG );
	const float fInvDet = 1.0f / fDet;
	const float szInverse[9] = { ( fE * fI - fF * fH ) * fInvDet,
		( fC * fH - fB * fI ) * fInvDet,
		( fB * fF - fC * fE ) * fInvDet,
		( fF * fG - fD * fI ) * fInvDet,
		( fA * fI - fC * fG ) * fInvDet,
		( fC * fD - fA * fF ) * fInvDet,
		( fD * fH - fE * fG ) * fInvDet,
		( fB * fG - fA * fH ) * fInvDet,
		( fA * fE - fB * fD ) * fInvDet };
	const float szNormal[3] = { rVertex.szNormal[0], rVertex.szNormal[1], rVertex.szNormal[2] };
	const float szTangent[3] = { rVertex.szTangent[0], rVertex.szTangent[1], rVertex.szTangent[2] };
	for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
		rVertex.szNormal[iAxis] = szNormal[0] * szInverse[iAxis * 3] + szNormal[1] * szInverse[iAxis * 3 + 1] + szNormal[2] * szInverse[iAxis * 3 + 2];
		rVertex.szTangent[iAxis] = szTangent[0] * pM[iAxis] + szTangent[1] * pM[4 + iAxis] + szTangent[2] * pM[8 + iAxis];
	}
	const float fNormalLength =
		std::sqrt( rVertex.szNormal[0] * rVertex.szNormal[0] + rVertex.szNormal[1] * rVertex.szNormal[1] + rVertex.szNormal[2] * rVertex.szNormal[2] );
	const float fTangentLength =
		std::sqrt( rVertex.szTangent[0] * rVertex.szTangent[0] + rVertex.szTangent[1] * rVertex.szTangent[1] + rVertex.szTangent[2] * rVertex.szTangent[2] );
	for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
		rVertex.szNormal[iAxis] /= fNormalLength;
		rVertex.szTangent[iAxis] /= fTangentLength;
	}
	if ( fDet < 0.0f ) {
		rVertex.szTangent[3] = -rVertex.szTangent[3];
	}
}

struct SIRHLODSurfaceRange
{
	uint32_t iMaterial;
	uint32_t iFirstVertex;
	uint32_t nVertexCount;
	uint32_t iFirstIndex;
	uint32_t nIndexCount;
};

bool SIRMeshCooker::cookHLOD( SIRSpan<const SIRMeshHLODInstance> instances, const SIRMeshCookSettings& settings, SIRCookedMesh& output ) noexcept
{
	// A traditional HLOD cluster is a merged, simplified proxy of several static instances.
	SIRVector<SIRMeshSourceVertex> vertices( m_pAllocator );
	SIRVector<uint32_t> indices( m_pAllocator );
	SIRVector<SIRHLODSurfaceRange> ranges( m_pAllocator );
	SIRVector<uint32_t> materials( m_pAllocator );
	SIRVector<SIRMeshIndexedSurface> surfaces( m_pAllocator );

	for ( size_t iInstanceIndex = 0; iInstanceIndex < instances.size(); iInstanceIndex++ ) {
		const SIRMeshHLODInstance& instance = instances[iInstanceIndex];
		for ( size_t iSurfaceIndex = 0; iSurfaceIndex < instance.spSurfaces.size(); iSurfaceIndex++ ) {
			const SIRMeshIndexedSurface& surface = instance.spSurfaces[iSurfaceIndex];
			bool bFound = false;
			for ( uint32_t iMaterial = 0; iMaterial < materials.size(); ++iMaterial ) {
				bFound |= materials[iMaterial] == surface.iMaterial;
			}
			if ( !bFound && materials.tryPushBack( surface.iMaterial ) != SIRContainerResult::Ok ) {
				return false;
			}
		}
	}

	for ( uint32_t iMaterial = 0; iMaterial < materials.size(); ++iMaterial ) {
		SIRHLODSurfaceRange range{};
		range.iMaterial = materials[iMaterial];
		range.iFirstVertex = vertices.size();
		range.iFirstIndex = indices.size();

		for ( size_t iInstanceIndex = 0; iInstanceIndex < instances.size(); iInstanceIndex++ ) {
			const SIRMeshHLODInstance& instance = instances[iInstanceIndex];
			for ( size_t iSurfaceIndex = 0; iSurfaceIndex < instance.spSurfaces.size(); iSurfaceIndex++ ) {
				const SIRMeshIndexedSurface& surface = instance.spSurfaces[iSurfaceIndex];
				if ( surface.iMaterial != range.iMaterial ) {
					continue;
				}
				const uint32_t iFirstVertex = vertices.size() - range.iFirstVertex;
				for ( size_t iSourceIndex = 0; iSourceIndex < surface.spVertices.size(); iSourceIndex++ ) {
					const SIRMeshSourceVertex& source = surface.spVertices[iSourceIndex];
					SIRMeshSourceVertex transformed = source;
					transformHLODVertex( transformed, instance.szTransform );
					if ( vertices.tryPushBack( transformed ) != SIRContainerResult::Ok ) {
						return false;
					}
				}
				const bool bMirrored =
					instance.szTransform[0] * ( instance.szTransform[5] * instance.szTransform[10] - instance.szTransform[6] * instance.szTransform[9] ) -
						instance.szTransform[1] * ( instance.szTransform[4] * instance.szTransform[10] - instance.szTransform[6] * instance.szTransform[8] ) +
						instance.szTransform[2] * ( instance.szTransform[4] * instance.szTransform[9] - instance.szTransform[5] * instance.szTransform[8] ) <
					0.0f;
				for ( uint32_t iIndex = 0; iIndex < surface.spIndices.size(); iIndex += 3 ) {
					const uint32_t iA = iFirstVertex + surface.spIndices[iIndex];
					const uint32_t iB = iFirstVertex + surface.spIndices[iIndex + ( bMirrored ? 2 : 1 )];
					const uint32_t iC = iFirstVertex + surface.spIndices[iIndex + ( bMirrored ? 1 : 2 )];
					if ( indices.tryPushBack( iA ) != SIRContainerResult::Ok || indices.tryPushBack( iB ) != SIRContainerResult::Ok ||
						 indices.tryPushBack( iC ) != SIRContainerResult::Ok ) {
						return false;
					}
				}
			}
		}
		range.nVertexCount = vertices.size() - range.iFirstVertex;
		range.nIndexCount = indices.size() - range.iFirstIndex;
		if ( ranges.tryPushBack( range ) != SIRContainerResult::Ok ) {
			return false;
		}
	}

	for ( size_t iRangeIndex = 0; iRangeIndex < ranges.size(); iRangeIndex++ ) {
		const SIRHLODSurfaceRange& range = ranges[iRangeIndex];
		SIRMeshIndexedSurface surface{};
		surface.spVertices = SIRSpan<const SIRMeshSourceVertex>( vertices.data() + range.iFirstVertex, range.nVertexCount );
		surface.spIndices = SIRSpan<const uint32_t>( indices.data() + range.iFirstIndex, range.nIndexCount );
		surface.iMaterial = range.iMaterial;
		if ( surfaces.tryPushBack( surface ) != SIRContainerResult::Ok ) {
			return false;
		}
	}
	return cookIndexed( SIRSpan<const SIRMeshIndexedSurface>( surfaces.data(), surfaces.size() ), settings, output );
}

// Basic cluster LOD is deliberately owned by SIRMeshCooker, rather than by a
// separate clusterlod library. Meshoptimizer supplies *geometry algorithms*;
// SIRMeshCooker supplies the hierarchy and the cooked format.
//
// A leaf group contains one meshoptimizer-generated meshlet. A parent group
// contains independently simplified geometry built from two child groups.
// Children remain in the output so the renderer can refine each subtree.
struct SIRClusterCookState
{
	SIRClusterCookState( SIRMeshOptScratch& rScratch, const SIRMeshCookSettings& settings, const SIRContainerAllocator *pAllocator ) noexcept
		: rScratch( rScratch ),
		  cookSettings( settings ),
		  pAllocator( pAllocator ),
		  vecFrontier( pAllocator )
	{
	}

	SIRMeshOptScratch& rScratch;
	const SIRMeshCookSettings& cookSettings;
	const SIRContainerAllocator *pAllocator;
	SIRVector<uint32_t> vecFrontier;
};

static void measureClusterLeaf( const SIRMeshOptScratch& rScratch, const SIRMeshOptRange& range, SIRMeshletGroup& rGroup ) noexcept
{
	float szMin[3] = { FLT_MAX, FLT_MAX, FLT_MAX };
	float szMax[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
	for ( uint32_t iVertex = 0; iVertex < range.nVertexCount; ++iVertex ) {
		const SIRMeshSourceVertex& rVertex = rScratch.vecVertices[range.iFirstVertex + iVertex];
		for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
			const float fPosition = rVertex.szPosition[iAxis];
			szMin[iAxis] = fPosition < szMin[iAxis] ? fPosition : szMin[iAxis];
			szMax[iAxis] = fPosition > szMax[iAxis] ? fPosition : szMax[iAxis];
		}
	}

	float fRadiusSquared = 0.0f;
	for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
		rGroup.center[iAxis] = ( szMin[iAxis] + szMax[iAxis] ) * 0.5f;
		const float fExtent = ( szMax[iAxis] - szMin[iAxis] ) * 0.5f;
		fRadiusSquared += fExtent * fExtent;
	}
	rGroup.fRadius = std::sqrt( fRadiusSquared );
}

static bool appendClusterLeaves(
	SIRClusterCookState& rState,
	SIRSpan<const SIRMeshSourceVertex> vertices,
	SIRSpan<const uint32_t> indices,
	uint32_t iMaterial
) noexcept
{
	SIRMeshOptScratch& rScratch = rState.rScratch;
	const uint32_t iFirstMeshlet = rScratch.vecRanges.size();
	if ( !appendMeshlets( rScratch, vertices, indices, SIR_MESH_INVALID_GROUP, SIR_MESH_INVALID_GROUP, iMaterial, rState.cookSettings, rState.pAllocator ) ) {
		return false;
	}

	// Split the generated meshlets into independently refinable leaf groups.
	for ( uint32_t iMeshlet = iFirstMeshlet; iMeshlet < rScratch.vecRanges.size(); ++iMeshlet ) {
		const uint32_t iGroup = rScratch.vecGroups.size();
		SIRMeshOptRange& rRange = rScratch.vecRanges[iMeshlet];
		rRange.iGroup = iGroup;

		SIRMeshletGroup group{};
		group.iFirstMeshlet = iMeshlet;
		group.nMeshletCount = 1;
		group.nDepth = 0;
		group.fError = 0.0f;
		group.iMaterial = iMaterial;
		group.iRefinedGroup = SIR_MESH_INVALID_GROUP;
		measureClusterLeaf( rScratch, rRange, group );

		if ( rScratch.vecGroups.tryPushBack( group ) != SIRContainerResult::Ok || rState.vecFrontier.tryPushBack( iGroup ) != SIRContainerResult::Ok ) {
			return false;
		}
	}
	return true;
}

static bool appendClusterGroupGeometry(
	const SIRMeshOptScratch& rScratch,
	uint32_t iGroup,
	SIRVector<SIRMeshSourceVertex>& rVertices,
	SIRVector<uint32_t>& rIndices
) noexcept
{
	const SIRMeshletGroup& rGroup = rScratch.vecGroups[iGroup];
	for ( uint32_t i = 0; i < rGroup.nMeshletCount; ++i ) {
		const SIRMeshOptRange& range = rScratch.vecRanges[rGroup.iFirstMeshlet + i];
		const uint32_t iBaseVertex = rVertices.size();
		if ( rVertices.tryAppendRange( rScratch.vecVertices.data() + range.iFirstVertex, range.nVertexCount ) != SIRContainerResult::Ok ) {
			return false;
		}
		for ( uint32_t iIndex = 0; iIndex < range.nIndexCount; ++iIndex ) {
			const uint32_t iVertex = iBaseVertex + rScratch.vecIndices[range.iFirstIndex + iIndex];
			if ( rIndices.tryPushBack( iVertex ) != SIRContainerResult::Ok ) {
				return false;
			}
		}
	}
	return true;
}

// A successful return may leave rParent INVALID when simplification cannot
// reduce this pair. Unmergeable children remain independently renderable roots.
static bool appendClusterParent( SIRClusterCookState& rState, uint32_t iLeftGroup, uint32_t iRightGroup, uint32_t& rParent ) noexcept
{
	rParent = SIR_MESH_INVALID_GROUP;
	SIRMeshOptScratch& rScratch = rState.rScratch;
	SIRVector<SIRMeshSourceVertex> mergedVertices( rState.pAllocator );
	SIRVector<uint32_t> mergedIndices( rState.pAllocator );
	if ( !appendClusterGroupGeometry( rScratch, iLeftGroup, mergedVertices, mergedIndices ) ||
		 !appendClusterGroupGeometry( rScratch, iRightGroup, mergedVertices, mergedIndices ) ) {
		return false;
	}

	// Joining meshlet-local vertices duplicates shared vertices; deduplicate
	// before simplification so the pair's interior edges can collapse.
	SIRVector<SIRMeshSourceVertex> vertices( rState.pAllocator );
	SIRVector<uint32_t> indices( rState.pAllocator );
	if ( !copySourceSurface(
			 SIRSpan<const SIRMeshSourceVertex>( mergedVertices.data(), mergedVertices.size() ),
			 SIRSpan<const uint32_t>( mergedIndices.data(), mergedIndices.size() ),
			 vertices,
			 indices,
			 rState.pAllocator
		 ) ) {
		return false;
	}

	const size_t nTriangles = indices.size() / 3;
	const size_t nTargetTriangles = static_cast<size_t>( nTriangles * rState.cookSettings.fLODRatio );
	if ( nTargetTriangles == 0 || nTargetTriangles >= nTriangles ) {
		return true;
	}

	SIRVector<uint32_t> simplified( rState.pAllocator );
	if ( simplified.tryResize( indices.size() ) != SIRContainerResult::Ok ) {
		return false;
	}
	constexpr float ATTRIBUTE_WEIGHTS[9] = { 0.5f, 0.5f, 0.5f, 0.3f, 0.3f, 0.3f, 0.0f, 1.0f, 1.0f };
	float fSimplificationError = 0.0f;
	const size_t nSimplified = meshopt_simplifyWithAttributes(
		simplified.data(),
		indices.data(),
		indices.size(),
		vertices[0].szPosition,
		vertices.size(),
		sizeof( SIRMeshSourceVertex ),
		vertices[0].szNormal,
		sizeof( SIRMeshSourceVertex ),
		ATTRIBUTE_WEIGHTS,
		9,
		nullptr,
		nTargetTriangles * 3,
		FLT_MAX,
		meshopt_SimplifyErrorAbsolute | meshopt_SimplifyLockBorder,
		&fSimplificationError
	);
	if ( nSimplified < 3 || nSimplified >= indices.size() ) {
		return true;
	}
	( void )simplified.tryResize( static_cast<uint32_t>( nSimplified ) );
	meshopt_optimizeVertexCache( simplified.data(), simplified.data(), simplified.size(), vertices.size() );

	const SIRMeshletGroup& rLeft = rScratch.vecGroups[iLeftGroup];
	const SIRMeshletGroup& rRight = rScratch.vecGroups[iRightGroup];
	const uint32_t iParent = rScratch.vecGroups.size();
	SIRMeshletGroup parent{};
	// Group bounds cover the unsimplified children, not just the proxy.
	measureLODGroup(
		SIRSpan<const SIRMeshSourceVertex>( vertices.data(), vertices.size() ), SIRSpan<const uint32_t>( indices.data(), indices.size() ), parent
	);
	parent.nDepth = ( rLeft.nDepth > rRight.nDepth ? rLeft.nDepth : rRight.nDepth ) + 1;
	parent.fError = ( rLeft.fError > rRight.fError ? rLeft.fError : rRight.fError ) + fSimplificationError;
	parent.iMaterial = rLeft.iMaterial;
	parent.iRefinedGroup = iLeftGroup;
	parent.iSecondRefinedGroup = iRightGroup;
	parent.iFirstMeshlet = rScratch.vecRanges.size();

	if ( !appendMeshlets(
			 rScratch,
			 SIRSpan<const SIRMeshSourceVertex>( vertices.data(), vertices.size() ),
			 SIRSpan<const uint32_t>( simplified.data(), simplified.size() ),
			 iParent,
			 iLeftGroup,
			 parent.iMaterial,
			 rState.cookSettings,
			 rState.pAllocator
		 ) ) {
		return false;
	}
	parent.nMeshletCount = rScratch.vecRanges.size() - parent.iFirstMeshlet;
	if ( rScratch.vecGroups.tryPushBack( parent ) != SIRContainerResult::Ok ) {
		return false;
	}

	rScratch.vecGroups[iLeftGroup].iParentGroup = iParent;
	rScratch.vecGroups[iRightGroup].iParentGroup = iParent;
	rParent = iParent;
	return true;
}

static bool appendClusterHierarchy( SIRClusterCookState& rState ) noexcept
{
	for ( uint32_t iLevel = 1; iLevel < rState.cookSettings.nLODCount; ++iLevel ) {
		SIRVector<uint32_t> next( rState.pAllocator );
		for ( uint32_t iGroup = 0; iGroup < rState.vecFrontier.size(); iGroup += 2 ) {
			const uint32_t iLeft = rState.vecFrontier[iGroup];
			if ( iGroup + 1 == rState.vecFrontier.size() ) {
				if ( next.tryPushBack( iLeft ) != SIRContainerResult::Ok ) {
					return false;
				}
				continue;
			}

			const uint32_t iRight = rState.vecFrontier[iGroup + 1];
			uint32_t iParent = SIR_MESH_INVALID_GROUP;
			if ( !appendClusterParent( rState, iLeft, iRight, iParent ) ) {
				return false;
			}
			if ( iParent == SIR_MESH_INVALID_GROUP ) {
				if ( next.tryPushBack( iLeft ) != SIRContainerResult::Ok || next.tryPushBack( iRight ) != SIRContainerResult::Ok ) {
					return false;
				}
			} else if ( next.tryPushBack( iParent ) != SIRContainerResult::Ok ) {
				return false;
			}
		}

		if ( next.size() == rState.vecFrontier.size() ) {
			break;
		}
		rState.vecFrontier = static_cast<SIRVector<uint32_t>&&>( next );
	}
	return true;
}

bool SIRMeshCooker::cookClusterLOD( SIRSpan<const SIRMeshIndexedSurface> surfaces, const SIRMeshCookSettings& settings, SIRCookedMesh& output ) noexcept
{
	// The same 8-bit local triangle indices and 64-entry quantization scratch
	// buffers are used for both ordinary and clustered meshlet cooking.
	if ( surfaces.empty() || settings.nMaxMeshletVertices > 64 || settings.nMaxMeshletTriangles > 124 ) {
		return false;
	}

	SIRMeshOptScratch scratch( m_pAllocator );
	for ( size_t iSourceIndex = 0; iSourceIndex < surfaces.size(); iSourceIndex++ ) {
		const SIRMeshIndexedSurface& source = surfaces[iSourceIndex];
		scratch.bLightmapped = source.bLightmapped;
		scratch.bSkinned = source.bSkinned;
		SIRVector<SIRMeshSourceVertex> vertices( m_pAllocator );
		SIRVector<uint32_t> indices( m_pAllocator );
		if ( !copySourceSurface( source.spVertices, source.spIndices, vertices, indices, m_pAllocator ) ) {
			return false;
		}

		// Group and simplify only within a material surface: parent proxies
		// never merge triangles from unrelated materials.
		SIRClusterCookState state( scratch, settings, m_pAllocator );
		if ( !appendClusterLeaves(
				 state,
				 SIRSpan<const SIRMeshSourceVertex>( vertices.data(), vertices.size() ),
				 SIRSpan<const uint32_t>( indices.data(), indices.size() ),
				 source.iMaterial
			 ) ||
			 !appendClusterHierarchy( state ) ) {
			return false;
		}
	}

	if ( !buildPreparedSpans( scratch ) ) {
		return false;
	}
	return packGenerated(
		SIRSpan<const SIRPreparedMeshlet>( scratch.vecPrepared.data(), scratch.vecPrepared.size() ),
		SIRSpan<const SIRMeshletGroup>( scratch.vecGroups.data(), scratch.vecGroups.size() ),
		settings,
		output
	);
}
