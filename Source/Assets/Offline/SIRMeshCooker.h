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

#ifndef __SIR_MESH_COOKER_H__
#define __SIR_MESH_COOKER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Mesh/SIRMeshTypes.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Containers/Sequences/SIRStaticVector.h>
#include <Core/Containers/Sequences/SIRVectorAppendWriter.h>
#include <Core/Strings/SIRString.h>

#include "SIROfflineCooker.h"

struct SIRMeshSourceVertex
{
	float szPosition[3];
	float szNormal[3];
	float szTangent[4];
	float szUV[2];
	// Optional secondary chart UVs and skin weights. Inputs remain raw
	// importer data; the cooker emits compact SIRArray-backed descriptors.
	SIRArray<float, 2> szLightmapUV{};
	SIRArray<uint16_t, 4> szJointIndices{};
	SIRArray<float, 4> szJointWeights{};
};

// Meshlet-local vertices and triangles, supplied directly or constructed
// inside SIRMeshCooker using meshoptimizer.
struct SIRPreparedMeshlet
{
	SIRSpan<const SIRMeshSourceVertex> spVertices;
	SIRSpan<const uint8_t> spTriangles;
	uint32_t iMaterial = 0;
	uint32_t iGroup = 0;
	uint32_t iRefinedGroup = SIR_MESH_INVALID_GROUP;
	bool bLightmapped = false;
	bool bSkinned = false;
};

// Raw indexed geometry. Vertices and indices are borrowed only for the duration of cooking.
struct SIRMeshIndexedSurface
{
	SIRSpan<const SIRMeshSourceVertex> spVertices;
	SIRSpan<const uint32_t> spIndices;
	uint32_t iMaterial = 0;
	bool bLightmapped = false;
	bool bSkinned = false;
};

struct SIRMeshCookSettings
{
	SIRVec3 gridOrigin{};
	float gridStep = 0.125f;
	uint32_t nLODCount = 5;
	float fLODRatio = 0.5f;
	uint32_t nMaxMeshletVertices = 64;
	uint32_t nMaxMeshletTriangles = 124;
};

// HLOD inputs are static scene meshes with row-major, row-vector transforms.
struct SIRMeshHLODInstance
{
	SIRSpan<const SIRMeshIndexedSurface> spSurfaces;
	float szTransform[16] = {};
};

struct SIRHLODNode
{
	SIRVec3 center;
	float fRadius;
	uint32_t iLeftChild = UINT32_MAX;
	uint32_t iRightChild = UINT32_MAX;
	uint32_t iFirstInstance = 0;
	uint32_t nInstanceCount = 0;
	uint32_t nDepth = 0;
	bool bHasProxy = false;
};

struct SIRHLODRecipe
{
	SIRSpan<const SIRMeshHLODInstance> spInstances;
	SIRMeshCookSettings cookSettings;
	uint32_t nMaxLeafInstances = 4;
};

struct SIRHLODResult
{
	explicit SIRHLODResult( const SIRContainerAllocator *pAllocator ) noexcept
		: vecNodes( pAllocator ),
		  vecInstanceOrder( pAllocator )
	{
	}

	SIRVector<SIRHLODNode> vecNodes;
	SIRVector<uint32_t> vecInstanceOrder;
};

class SIRCookedMesh;
using SIRHLODStoreProxyFn = bool ( * )( void *pContext, uint32_t iNode, const SIRCookedMesh& rProxy ) noexcept;

// Owns the cooked buffers until SIRPack serialization or runtime registration.
class SIRCookedMesh final
{
public:
	explicit SIRCookedMesh( const SIRContainerAllocator *pAllocator ) noexcept;
	SIRCookedMesh( const SIRCookedMesh& ) = delete;
	SIRCookedMesh& operator=( const SIRCookedMesh& ) = delete;
	SIRCookedMesh( SIRCookedMesh&& ) noexcept = default;
	SIRCookedMesh& operator=( SIRCookedMesh&& ) noexcept = default;

	SIRMeshManifest getManifest( void ) const noexcept;
	SIRSpan<const uint8_t> getPagePayload( uint32_t iPage ) const noexcept;

	SIRMeshHeader m_header{};
	SIRVector<SIRMeshlet> m_meshlets;
	SIRVector<SIRMeshletGroup> m_groups;
	SIRVector<SIRMeshPageSource> m_pages;
	SIRVector<uint8_t> m_payload;
	// Independent 4/3/1 byte material variants and optional secondary data.
	SIRVector<SIRMeshletAttributes> m_attributeSets;
	SIRVector<uint8_t> m_attributePayload;
	SIRVector<uint16_t> m_jointPalette;
};

using SIRMeshImportFn = bool ( * )( void *pContext, const SIRString& path, SIRSpan<const SIRPreparedMeshlet>& rMeshlets ) noexcept;
using SIRMeshIndexedImportFn = bool ( * )( void *pContext, const SIRString& path, SIRSpan<const SIRMeshIndexedSurface>& rSurfaces ) noexcept;
using SIRMeshStoreFn = bool ( * )( void *pContext, const SIRString& path, const SIRCookedMesh& rMesh ) noexcept;

class SIRMeshCooker final : public SIROfflineCooker
{
public:
	explicit SIRMeshCooker( const SIRContainerAllocator *pAllocator ) noexcept;
	~SIRMeshCooker( void ) noexcept override;

	void configure( SIRMeshImportFn pImport, SIRMeshStoreFn pStore, void *pContext ) noexcept;
	void configureIndexed( SIRMeshIndexedImportFn pImport, SIRMeshStoreFn pStore, void *pContext, const SIRMeshCookSettings& settings ) noexcept;
	void cook( const SIRString& path ) noexcept override;
	bool setQuantization( const float ( &gridOrigin )[3], float fGridStep ) noexcept;

	// Pack preconstructed meshlets without changing their local topology.
	bool cookPrepared( SIRSpan<const SIRPreparedMeshlet> meshlets, const SIRVec3& gridOrigin, float fGridStep, SIRCookedMesh& output ) noexcept;

	// meshoptimizer v1.3: indexed geometry -> cache-optimized LODs -> meshlets -> dense bytes.
	bool cookIndexed( SIRSpan<const SIRMeshIndexedSurface> surfaces, const SIRMeshCookSettings& settings, SIRCookedMesh& output ) noexcept;

	// Built-in binary cluster LOD: meshlet leaves, pairwise simplified parents.
	// Each group is independently selectable, with two explicit refinement children.
	bool cookClusterLOD( SIRSpan<const SIRMeshIndexedSurface> surfaces, const SIRMeshCookSettings& settings, SIRCookedMesh& output ) noexcept;

	// Conventional static HLOD proxy: merge transformed scene meshes by material,
	// simplify each resulting surface, and generate the usual mesh LODs.
	bool cookHLOD( SIRSpan<const SIRMeshHLODInstance> instances, const SIRMeshCookSettings& settings, SIRCookedMesh& output ) noexcept;

	// Spatial binary hierarchy. Emits one cooked merged proxy for each internal node.
	bool cookHLODHierarchy( const SIRHLODRecipe& recipe, SIRHLODResult& output, SIRHLODStoreProxyFn pStore, void *pContext ) noexcept;

	bool succeeded( void ) const noexcept;

	// Shared dense packer for prebuilt, discrete LOD and cluster LOD geometry.
	bool packGenerated(
		SIRSpan<const SIRPreparedMeshlet> meshlets,
		SIRSpan<const SIRMeshletGroup> groups,
		const SIRMeshCookSettings& settings,
		SIRCookedMesh& output
	) noexcept;

	// Called by all cooking modes after geometry packing and before publication.
	bool packAttributeVariants( SIRSpan<const SIRPreparedMeshlet> meshlets, SIRCookedMesh& output ) noexcept;

private:
	const SIRContainerAllocator *m_pAllocator;
	SIRMeshImportFn m_pImport = nullptr;
	SIRMeshIndexedImportFn m_pIndexedImport = nullptr;
	SIRMeshCookSettings m_settings;
	SIRMeshStoreFn m_pStore = nullptr;
	void *m_pContext = nullptr;
	bool m_bLastSuccess = false;
	SIRVec3 m_gridOrigin{};
	float m_fGridStep = 0.0f;
};

#endif // __SIR_MESH_COOKER_H__
