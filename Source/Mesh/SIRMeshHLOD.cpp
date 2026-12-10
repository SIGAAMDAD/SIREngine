/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#include <Assets/Offline/SIRMeshCooker.h>
#include <Core/Math/SIRVec3.h>
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <utility>

struct SIRHLODWorkItem
{
	SIRVec3 center;
	float fRadius;
	uint32_t iInstanceIndex;
};

struct SIRHLODWorkRange
{
	uint32_t iFirst;
	uint32_t nCount;
	uint32_t nDepth;
};

struct SIRHLODWorkCompare
{
	uint32_t iAxis;

	bool operator()( const SIRHLODWorkItem& a, const SIRHLODWorkItem& b ) const noexcept
	{
		return a.center[iAxis] < b.center[iAxis];
	}
};

struct SIRHLODWorkContext
{
	SIRHLODWorkContext( SIRMeshCooker& rCooker, const SIRHLODRecipe& rRecipe, SIRHLODResult& rOutput, const SIRContainerAllocator *pAllocator ) noexcept
		: rCooker( rCooker ),
		  rRecipe( rRecipe ),
		  rOutput( rOutput ),
		  pAllocator( pAllocator ),
		  vecItems( pAllocator )
	{
	}

	SIRMeshCooker& rCooker;
	const SIRHLODRecipe& rRecipe;
	SIRHLODResult& rOutput;
	const SIRContainerAllocator *pAllocator;
	SIRVector<SIRHLODWorkItem> vecItems;
	SIRHLODStoreProxyFn pStore = nullptr;
	void *pContext = nullptr;
};

static void computeWorldBounds( const SIRMeshHLODInstance& rInstance, SIRHLODWorkItem& rResult ) noexcept
{
	float szMin[3] = { FLT_MAX, FLT_MAX, FLT_MAX };
	float szMax[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
	const float *pM = rInstance.szTransform;
	for ( const SIRMeshIndexedSurface& surface : rInstance.spSurfaces ) {
		for ( const SIRMeshSourceVertex& vertex : surface.spVertices ) {
			for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
				const float fValue =
					vertex.szPosition[0] * pM[iAxis] + vertex.szPosition[1] * pM[4 + iAxis] + vertex.szPosition[2] * pM[8 + iAxis] + pM[12 + iAxis];
				szMin[iAxis] = fValue < szMin[iAxis] ? fValue : szMin[iAxis];
				szMax[iAxis] = fValue > szMax[iAxis] ? fValue : szMax[iAxis];
			}
		}
	}

	float fRadius2 = 0.0f;
	for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
		rResult.center[iAxis] = ( szMin[iAxis] + szMax[iAxis] ) * 0.5f;
		const float fExtent = ( szMax[iAxis] - szMin[iAxis] ) * 0.5f;
		fRadius2 += fExtent * fExtent;
	}

	rResult.fRadius = std::sqrt( fRadius2 );
}

static void computeHLODNodeBounds( SIRHLODWorkContext& rContext, const SIRHLODWorkRange& range, SIRHLODNode& rNode ) noexcept
{
	float szMin[3] = { FLT_MAX, FLT_MAX, FLT_MAX };
	float szMax[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
	for ( uint32_t iItem = range.iFirst; iItem < range.iFirst + range.nCount; ++iItem ) {
		const SIRHLODWorkItem& rItem = rContext.vecItems[iItem];
		for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
			const float fMin = rItem.center[iAxis] - rItem.fRadius;
			const float fMax = rItem.center[iAxis] + rItem.fRadius;
			szMin[iAxis] = fMin < szMin[iAxis] ? fMin : szMin[iAxis];
			szMax[iAxis] = fMax > szMax[iAxis] ? fMax : szMax[iAxis];
		}
	}

	float fRadius2 = 0.0f;
	for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
		rNode.center[iAxis] = ( szMin[iAxis] + szMax[iAxis] ) * 0.5f;
		const float fExtent = ( szMax[iAxis] - szMin[iAxis] ) * 0.5f;
		fRadius2 += fExtent * fExtent;
	}

	rNode.fRadius = std::sqrt( fRadius2 );
	rNode.iFirstInstance = range.iFirst;
	rNode.nInstanceCount = range.nCount;
	rNode.nDepth = range.nDepth;
}

static bool buildHLODNode( SIRHLODWorkContext& rContext, const SIRHLODWorkRange& range, uint32_t& riNode ) noexcept
{
	SIRHLODNode node{};
	computeHLODNodeBounds( rContext, range, node );
	riNode = rContext.rOutput.vecNodes.size();
	if ( rContext.rOutput.vecNodes.tryPushBack( node ) != SIRContainerResult::Ok ) {
		return false;
	}

	uint32_t iLeft = std::numeric_limits<uint32_t>::max();
	uint32_t iRight = std::numeric_limits<uint32_t>::max();
	if ( range.nCount > rContext.rRecipe.nMaxLeafInstances ) {
		float szMin[3] = { FLT_MAX, FLT_MAX, FLT_MAX };
		float szMax[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
		for ( uint32_t iItem = range.iFirst; iItem < range.iFirst + range.nCount; ++iItem ) {
			const SIRHLODWorkItem& rItem = rContext.vecItems[iItem];
			for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
				szMin[iAxis] = std::min( szMin[iAxis], rItem.center[iAxis] );
				szMax[iAxis] = std::max( szMax[iAxis], rItem.center[iAxis] );
			}
		}
		uint32_t iAxis = 0;
		for ( uint32_t iCandidate = 1; iCandidate < 3; ++iCandidate ) {
			if ( szMax[iCandidate] - szMin[iCandidate] > szMax[iAxis] - szMin[iAxis] ) {
				iAxis = iCandidate;
			}
		}
		SIRHLODWorkCompare compare{ iAxis };
		std::sort( rContext.vecItems.begin() + range.iFirst, rContext.vecItems.begin() + range.iFirst + range.nCount, compare );

		const uint32_t nLeftCount = range.nCount / 2;
		SIRHLODWorkRange left{ range.iFirst, nLeftCount, range.nDepth + 1 };
		SIRHLODWorkRange right{ range.iFirst + nLeftCount, range.nCount - nLeftCount, range.nDepth + 1 };

		if ( !buildHLODNode( rContext, left, iLeft ) || !buildHLODNode( rContext, right, iRight ) ) {
			return false;
		}
	}
	if ( range.nCount == 1 ) {
		return true;
	}

	SIRVector<SIRMeshHLODInstance> selected( rContext.pAllocator );
	if ( selected.tryResize( range.nCount ) != SIRContainerResult::Ok ) {
		return false;
	}
	for ( uint32_t iItem = 0; iItem < range.nCount; ++iItem ) {
		const uint32_t iOriginal = rContext.vecItems[range.iFirst + iItem].iInstanceIndex;
		selected[iItem] = rContext.rRecipe.spInstances[iOriginal];
	}

	SIRCookedMesh proxy( rContext.pAllocator );
	if ( !rContext.rCooker.cookHLOD( SIRSpan<const SIRMeshHLODInstance>( selected.data(), selected.size() ), rContext.rRecipe.cookSettings, proxy ) ) {
		return false;
	}
	if ( !rContext.pStore( rContext.pContext, riNode, proxy ) ) {
		return false;
	}

	rContext.rOutput.vecNodes[riNode].iLeftChild = iLeft;
	rContext.rOutput.vecNodes[riNode].iRightChild = iRight;
	rContext.rOutput.vecNodes[riNode].bHasProxy = true;
	return true;
}

bool SIRMeshCooker::cookHLODHierarchy( const SIRHLODRecipe& recipe, SIRHLODResult& output, SIRHLODStoreProxyFn pStore, void *pContext ) noexcept
{
	if ( recipe.spInstances.empty() || recipe.nMaxLeafInstances == 0 || pStore == nullptr ) {
		return false;
	}

	SIRHLODResult staged( m_pAllocator );
	SIRHLODWorkContext context( *this, recipe, staged, m_pAllocator );
	context.pStore = pStore;
	context.pContext = pContext;
	if ( context.vecItems.tryResize( recipe.spInstances.size() ) != SIRContainerResult::Ok ) {
		return false;
	}
	for ( uint32_t iInstance = 0; iInstance < recipe.spInstances.size(); ++iInstance ) {
		SIRHLODWorkItem& rItem = context.vecItems[iInstance];
		computeWorldBounds( recipe.spInstances[iInstance], rItem );
		rItem.iInstanceIndex = iInstance;
	}

	SIRHLODWorkRange range{ 0, static_cast<uint32_t>( recipe.spInstances.size() ), 0 };
	uint32_t iRoot = UINT32_MAX;
	if ( !buildHLODNode( context, range, iRoot ) ) {
		return false;
	}
	if ( staged.vecInstanceOrder.tryResize( context.vecItems.size() ) != SIRContainerResult::Ok ) {
		return false;
	}
	for ( uint32_t iItem = 0; iItem < context.vecItems.size(); ++iItem ) {
		staged.vecInstanceOrder[iItem] = context.vecItems[iItem].iInstanceIndex;
	}

	output.vecNodes = std::move( staged.vecNodes );
	output.vecInstanceOrder = std::move( staged.vecInstanceOrder );
	return true;
}
