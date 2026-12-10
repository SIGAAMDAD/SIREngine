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

#ifndef __SIR_SPATIALGRID_H__
#define __SIR_SPATIALGRID_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/Geometry/SIRIntersection.h>

struct SIRSpatialGridDesc
{
	SIRAABB box;
	uint32_t szDimensions[3] = {1, 1, 1};
};

struct SIRSpatialGridStorage
{
	uint32_t* pOffsets = nullptr;
	uint32_t* pIndices = nullptr;
	uint32_t* pCursors = nullptr; // Legacy field; stable scatter now uses the offsets as cursors.
	uint32_t nOffsetCapacity = 0;
	uint32_t nIndexCapacity = 0;
	uint32_t nCursorCapacity = 0; // Unused by the scratch-free builder.
};

struct SIRSpatialGrid
{
	SIRSpatialGridDesc desc;
	const SIRVec3* pPoints = nullptr;
	const uint32_t* pOffsets = nullptr;
	const uint32_t* pIndices = nullptr;
	uint32_t nPoints = 0;
	uint32_t nCells = 0;
};

SIR_FORCEINLINE uint32_t gridCellCount(const SIRSpatialGridDesc& rDesc) noexcept
{
	if (!sirIsValid(rDesc.box)) {
		return 0;
	}
	uint32_t nCells = 1;
	for (uint32_t i = 0; i < 3; ++i) {
		const uint32_t nDimension = rDesc.szDimensions[i];
		if (!nDimension || nDimension > (UINT32_MAX - 1) / nCells || !(rDesc.box.max[i] > rDesc.box.min[i])) {
			return 0;
		}
		nCells *= nDimension;
	}
	return nCells;
}

// Inclusive upper domain edge is assigned to the last cell, never outside it.
SIR_FORCEINLINE uint32_t gridCoordinate(const SIRSpatialGridDesc& rDesc, uint32_t iAxis, float fValue) noexcept
{
	const double fMin = rDesc.box.min[iAxis];
	const double fMax = rDesc.box.max[iAxis];
	const uint32_t nDimension = rDesc.szDimensions[iAxis];
	if (fValue <= fMin) {
		return 0;
	}
	if (fValue >= fMax) {
		return nDimension - 1;
	}
	const double fCoordinate = (double(fValue) - fMin) / (fMax - fMin) * nDimension;
	return sirMin(uint32_t(fCoordinate), nDimension - 1);
}

SIR_FORCEINLINE uint32_t gridCellIndex(const SIRSpatialGridDesc& rDesc, uint32_t iX, uint32_t iY, uint32_t iZ) noexcept
{
	return iX + rDesc.szDimensions[0] * (iY + rDesc.szDimensions[1] * iZ);
}

SIR_FORCEINLINE uint32_t gridCellIndex(const SIRSpatialGridDesc& rDesc, const SIRVec3& rPoint) noexcept
{
	return gridCellIndex(rDesc, gridCoordinate(rDesc, 0, rPoint.x), gridCoordinate(rDesc, 1, rPoint.y), gridCoordinate(rDesc, 2, rPoint.z));
}

struct SIRCompactGridStorage
{
	uint16_t* pOffsets = nullptr;
	uint16_t* pIndices = nullptr;
	uint32_t nOffsetCapacity = 0;
	uint32_t nIndexCapacity = 0;
};

struct SIRCompactSpatialGrid
{
	SIRSpatialGridDesc desc;
	const SIRVec3* pPoints = nullptr;
	const uint16_t* pOffsets = nullptr;
	const uint16_t* pIndices = nullptr;
	uint32_t nPoints = 0;
	uint32_t nCells = 0;
};

template<typename Index, typename Storage, typename Grid>
SIR_FORCEINLINE bool buildSpatialGrid(const SIRSpatialGridDesc& rDesc, const SIRVec3* pPoints, uint32_t nCount,
	const Storage& rStorage, Grid& rOut) noexcept
{
	rOut = {};
	const uint32_t nCells = gridCellCount(rDesc);
	if (!nCells || nCount == UINT32_MAX || nCount > std::numeric_limits<Index>::max()) {
		return false;
	}
	if (nCount && (!pPoints || !rStorage.pIndices)) {
		return false;
	}
	if (!rStorage.pOffsets || rStorage.nOffsetCapacity <= nCells) {
		return false;
	}
	if (rStorage.nIndexCapacity < nCount) {
		return false;
	}
	for (uint32_t i = 0; i < nCount; ++i) {
		if (!sirAll(sirIsFinite(pPoints[i]), 3) || !sirContains(rDesc.box, pPoints[i])) {
			return false;
		}
	}
	for (uint32_t i = 0; i <= nCells; ++i) {
		rStorage.pOffsets[i] = 0;
	}
	for (uint32_t i = 0; i < nCount; ++i) {
		++rStorage.pOffsets[gridCellIndex(rDesc, pPoints[i]) + 1];
	}
	for (uint32_t i = 0; i < nCells; ++i) {
		rStorage.pOffsets[i + 1] += rStorage.pOffsets[i];
	}
	// Stable scatter: temporarily use starts as cursors, then shift the ends back into CSR offsets.
	for (uint32_t i = 0; i < nCount; ++i) {
		const uint32_t iCell = gridCellIndex(rDesc, pPoints[i]);
		rStorage.pIndices[rStorage.pOffsets[iCell]++] = Index(i);
	}
	for (uint32_t i = nCells; i > 0; --i) {
		rStorage.pOffsets[i] = rStorage.pOffsets[i - 1];
	}
	rStorage.pOffsets[0] = 0;
	rOut = {rDesc, pPoints, rStorage.pOffsets, rStorage.pIndices, nCount, nCells};
	return true;
}

SIR_FORCEINLINE bool tryBuildSpatialGrid(const SIRSpatialGridDesc& rDesc, const SIRVec3* pPoints, uint32_t nCount,
	const SIRSpatialGridStorage& rStorage, SIRSpatialGrid& rOut) noexcept
{
	return buildSpatialGrid<uint32_t>(rDesc, pPoints, nCount, rStorage, rOut);
}

SIR_FORCEINLINE bool tryBuildSpatialGrid(const SIRSpatialGridDesc& rDesc, const SIRVec3* pPoints, uint32_t nCount,
	const SIRCompactGridStorage& rStorage, SIRCompactSpatialGrid& rOut) noexcept
{
	return buildSpatialGrid<uint16_t>(rDesc, pPoints, nCount, rStorage, rOut);
}

struct SIRGridQuery
{
	SIRAABB box;
	const SIRSphere* pSphere = nullptr;
	uint32_t* pOutput = nullptr;
	uint32_t nCapacity = 0;
};

// Reorder into caller-owned nonoverlapping point storage. The resulting view uses
// cell-order IDs (no remapping array); the source offset array must remain alive.
template<typename Grid>
inline bool reorderSpatialGrid(const Grid& rSource, SIRVec3* pPoints, uint32_t nCapacity, Grid& rOut) noexcept
{
	if (&rSource == &rOut) {
		return false;
	}
	rOut = {};
	if (!rSource.nCells || !rSource.pOffsets || rSource.nPoints > nCapacity) {
		return false;
	}
	if (rSource.nPoints && (!rSource.pPoints || !pPoints)) {
		return false;
	}
	if (rSource.nPoints && rSource.pPoints == pPoints) {
		return false;
	}
	for (uint32_t i = 0; i < rSource.nPoints; ++i) {
		const uint32_t iPoint = rSource.pIndices ? rSource.pIndices[i] : i;
		if (iPoint >= rSource.nPoints) {
			return false;
		}
		pPoints[i] = rSource.pPoints[iPoint];
	}
	rOut = rSource;
	rOut.pPoints = pPoints;
	rOut.pIndices = nullptr;
	return true;
}

SIR_FORCEINLINE bool tryReorderSpatialGrid(const SIRSpatialGrid& rSource, SIRVec3* pPoints, uint32_t nCapacity, SIRSpatialGrid& rOut) noexcept
{
	return reorderSpatialGrid(rSource, pPoints, nCapacity, rOut);
}

SIR_FORCEINLINE bool tryReorderSpatialGrid(const SIRCompactSpatialGrid& rSource, SIRVec3* pPoints, uint32_t nCapacity, SIRCompactSpatialGrid& rOut) noexcept
{
	return reorderSpatialGrid(rSource, pPoints, nCapacity, rOut);
}

template<typename Grid, bool Ordered>
SIR_FORCEINLINE uint32_t querySpatialGridImpl(const Grid& rGrid, const SIRGridQuery& rQuery) noexcept
{
	if (!rGrid.nCells || !sirIsValid(rQuery.box) || (!rQuery.pOutput && rQuery.nCapacity)) {
		return 0;
	}
	if (!sirIntersects(rGrid.desc.box, rQuery.box)) {
		return 0;
	}
	if (!rQuery.pSphere && sirContains(rQuery.box, rGrid.desc.box)) {
		const uint32_t nCopy = sirMin(rGrid.nPoints, rQuery.nCapacity);
		for (uint32_t i = 0; i < nCopy; ++i) {
			rQuery.pOutput[i] = Ordered ? i : rGrid.pIndices[i];
		}
		return rGrid.nPoints;
	}
	uint32_t szMin[3];
	uint32_t szMax[3];
	for (uint32_t i = 0; i < 3; ++i) {
		szMin[i] = gridCoordinate(rGrid.desc, i, rQuery.box.min[i]);
		szMax[i] = gridCoordinate(rGrid.desc, i, rQuery.box.max[i]);
	}
	uint32_t nMatches = 0;
	for (uint32_t iZ = szMin[2]; iZ <= szMax[2]; ++iZ) {
		for (uint32_t iY = szMin[1]; iY <= szMax[1]; ++iY) {
			const uint32_t iFirst = gridCellIndex(rGrid.desc, szMin[0], iY, iZ);
			const uint32_t iLast = gridCellIndex(rGrid.desc, szMax[0], iY, iZ);
			for (uint32_t i = rGrid.pOffsets[iFirst]; i < rGrid.pOffsets[iLast + 1]; ++i) {
				const uint32_t iPoint = Ordered ? i : rGrid.pIndices[i];
				const SIRVec3& rPoint = rGrid.pPoints[iPoint];
				if (!sirContains(rQuery.box, rPoint) || (rQuery.pSphere && !sirContains(*rQuery.pSphere, rPoint))) {
					continue;
				}
				if (nMatches < rQuery.nCapacity) {
					rQuery.pOutput[nMatches] = iPoint;
				}
				++nMatches;
			}
		}
	}
	return nMatches;
}

template<typename Grid>
SIR_FORCEINLINE uint32_t querySpatialGridDispatch(const Grid& rGrid, const SIRGridQuery& rQuery) noexcept
{
	if (rGrid.pIndices) {
		return querySpatialGridImpl<Grid, false>(rGrid, rQuery);
	}
	return querySpatialGridImpl<Grid, true>(rGrid, rQuery);
}

SIR_FORCEINLINE uint32_t querySpatialGrid(const SIRSpatialGrid& rGrid, const SIRGridQuery& rQuery) noexcept
{
	return querySpatialGridDispatch(rGrid, rQuery);
}

SIR_FORCEINLINE uint32_t querySpatialGrid(const SIRCompactSpatialGrid& rGrid, const SIRGridQuery& rQuery) noexcept
{
	return querySpatialGridDispatch(rGrid, rQuery);
}

SIR_FORCEINLINE uint32_t querySpatialGrid(const SIRSpatialGrid& rGrid, const SIRAABB& rBox, uint32_t* pOutput, uint32_t nCapacity) noexcept
{
	return querySpatialGridDispatch(rGrid, SIRGridQuery{rBox, nullptr, pOutput, nCapacity});
}

SIR_FORCEINLINE uint32_t querySpatialGrid(const SIRCompactSpatialGrid& rGrid, const SIRAABB& rBox, uint32_t* pOutput, uint32_t nCapacity) noexcept
{
	return querySpatialGridDispatch(rGrid, SIRGridQuery{rBox, nullptr, pOutput, nCapacity});
}

template<typename Grid>
SIR_FORCEINLINE uint32_t querySpatialGridSphere(const Grid& rGrid, const SIRSphere& rSphere, uint32_t* pOutput, uint32_t nCapacity) noexcept
{
	if (!sirIsValid(rSphere) || !rGrid.nCells) {
		return 0;
	}
	// Round the sphere bounds outwards, clipped to the finite grid domain.
	SIRAABB box;
	for (uint32_t i = 0; i < 3; ++i) {
		const double fMin = double(rSphere.center[i]) - rSphere.radius;
		const double fMax = double(rSphere.center[i]) + rSphere.radius;
		if (fMax < rGrid.desc.box.min[i] || fMin > rGrid.desc.box.max[i]) {
			return 0;
		}
		box.min[i] = sirMax(rGrid.desc.box.min[i], std::nextafter(float(sirMax(fMin, double(rGrid.desc.box.min[i]))), -std::numeric_limits<float>::infinity()));
		box.max[i] = sirMin(rGrid.desc.box.max[i], std::nextafter(float(sirMin(fMax, double(rGrid.desc.box.max[i]))), std::numeric_limits<float>::infinity()));
	}
	return querySpatialGrid(rGrid, SIRGridQuery{box, &rSphere, pOutput, nCapacity});
}

SIR_FORCEINLINE uint32_t querySpatialGrid(const SIRSpatialGrid& rGrid, const SIRSphere& rSphere, uint32_t* pOutput, uint32_t nCapacity) noexcept
{
	return querySpatialGridSphere(rGrid, rSphere, pOutput, nCapacity);
}

SIR_FORCEINLINE uint32_t querySpatialGrid(const SIRCompactSpatialGrid& rGrid, const SIRSphere& rSphere, uint32_t* pOutput, uint32_t nCapacity) noexcept
{
	return querySpatialGridSphere(rGrid, rSphere, pOutput, nCapacity);
}

#endif // __SIR_SPATIALGRID_H__
