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

#ifndef __SIR_CONVEXHULL_H__
#define __SIR_CONVEXHULL_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/Geometry/SIRIntersection.h>

struct SIRHullFace
{
	uint32_t a, b, c;
};

struct SIRHullEdge
{
	uint32_t a, b;
};

struct SIRConvexHull
{
	const SIRVec3* pPoints = nullptr;
	const SIRHullFace* pFaces = nullptr;
	uint32_t nPoints = 0;
	uint32_t nFaces = 0;
	double fTolerance = 0;
};

struct SIRHullBuildStorage
{
	SIRHullFace* pFaces = nullptr;
	SIRHullEdge* pEdges = nullptr;
	uint32_t nFaceCapacity = 0;
	uint32_t nEdgeCapacity = 0;
};

static_assert(sizeof(SIRHullFace) == 12);
static_assert(sizeof(SIRHullEdge) == 8);

struct SIRHullEquation
{
	double szNormal[3];
	double fLength;
};

SIR_FORCEINLINE SIRHullEquation hullEquation(const SIRVec3& rA, const SIRVec3& rB, const SIRVec3& rC) noexcept
{
	const double fUX = double(rB.x) - rA.x;
	const double fUY = double(rB.y) - rA.y;
	const double fUZ = double(rB.z) - rA.z;
	const double fVX = double(rC.x) - rA.x;
	const double fVY = double(rC.y) - rA.y;
	const double fVZ = double(rC.z) - rA.z;
	const double fNX = fUY * fVZ - fUZ * fVY;
	const double fNY = fUZ * fVX - fUX * fVZ;
	const double fNZ = fUX * fVY - fUY * fVX;
	const double fLength = std::sqrt(fNX * fNX + fNY * fNY + fNZ * fNZ);
	return {{fNX, fNY, fNZ}, fLength};
}

SIR_FORCEINLINE double hullPlaneDistance(const SIRHullEquation& rEquation, const SIRVec3& rA, const SIRVec3& rP) noexcept
{
	if (!(rEquation.fLength > 0)) {
		return std::numeric_limits<double>::quiet_NaN();
	}
	return (rEquation.szNormal[0] * (double(rP.x) - rA.x) + rEquation.szNormal[1] * (double(rP.y) - rA.y) +
		rEquation.szNormal[2] * (double(rP.z) - rA.z)) / rEquation.fLength;
}

SIR_FORCEINLINE double hullPlaneDistance(const SIRVec3& rA, const SIRVec3& rB, const SIRVec3& rC, const SIRVec3& rP) noexcept
{
	return hullPlaneDistance(hullEquation(rA, rB, rC), rA, rP);
}

SIR_FORCEINLINE double hullFaceDistance(const SIRVec3* pPoints, const SIRHullFace& rFace, const SIRVec3& rPoint) noexcept
{
	return hullPlaneDistance(pPoints[rFace.a], pPoints[rFace.b], pPoints[rFace.c], rPoint);
}

// Return a well-spaced initial tetrahedron, rejecting point/line/plane-only input.
SIR_FORCEINLINE bool findHullSeed(const SIRVec3* pPoints, uint32_t nCount, uint32_t (&szSeed)[4], double fTolerance) noexcept
{
	szSeed[0] = 0;
	double fBest = 0;
	for (uint32_t i = 1; i < nCount; ++i) {
		const double fDistance = sirDistanceSquaredDouble(pPoints[0], pPoints[i]);
		if (fDistance > fBest) {
			fBest = fDistance;
			szSeed[1] = i;
		}
	}
	if (!(std::sqrt(fBest) > fTolerance)) {
		return false;
	}
	fBest = 0;
	const SIRVec3& rA = pPoints[0];
	const SIRVec3& rB = pPoints[szSeed[1]];
	const double szU[3] = {double(rB.x) - rA.x, double(rB.y) - rA.y, double(rB.z) - rA.z};
	const double fLen = szU[0] * szU[0] + szU[1] * szU[1] + szU[2] * szU[2];
	for (uint32_t i = 1; i < nCount; ++i) {
		const double szV[3] = {double(pPoints[i].x) - rA.x, double(pPoints[i].y) - rA.y, double(pPoints[i].z) - rA.z};
		const double fX = szU[1] * szV[2] - szU[2] * szV[1];
		const double fY = szU[2] * szV[0] - szU[0] * szV[2];
		const double fZ = szU[0] * szV[1] - szU[1] * szV[0];
		const double fDistance = (fX * fX + fY * fY + fZ * fZ) / fLen;
		if (fDistance > fBest) {
			fBest = fDistance;
			szSeed[2] = i;
		}
	}
	if (!(std::sqrt(fBest) > fTolerance)) {
		return false;
	}
	fBest = 0;
	for (uint32_t i = 1; i < nCount; ++i) {
		const double fDistance = std::fabs(hullPlaneDistance(rA, rB, pPoints[szSeed[2]], pPoints[i]));
		if (fDistance > fBest) {
			fBest = fDistance;
			szSeed[3] = i;
		}
	}
	return fBest > fTolerance;
}

SIR_FORCEINLINE bool addHullEdge(SIRHullEdge* pEdges, uint32_t& nEdges, uint32_t nCapacity, SIRHullEdge edge) noexcept
{
	for (uint32_t i = 0; i < nEdges; ++i) {
		if (pEdges[i].a == edge.b && pEdges[i].b == edge.a) {
			pEdges[i] = pEdges[--nEdges];
			return true;
		}
		if (pEdges[i].a == edge.a && pEdges[i].b == edge.b) {
			return false;
		}
	}
	if (nEdges == nCapacity) {
		return false;
	}
	pEdges[nEdges++] = edge;
	return true;
}

// A valid visible patch of a convex polyhedron has one simple closed horizon.
SIR_FORCEINLINE bool isHullHorizon(const SIRHullEdge* pEdges, uint32_t nEdges) noexcept
{
	if (nEdges < 3) {
		return false;
	}
	uint32_t iCurrent = 0;
	for (uint32_t i = 0; i < nEdges; ++i) {
		uint32_t iNext = UINT32_MAX;
		for (uint32_t j = 0; j < nEdges; ++j) {
			if (pEdges[j].a == pEdges[iCurrent].b) {
				if (iNext != UINT32_MAX) {
					return false;
				}
				iNext = j;
			}
		}
		if (iNext == UINT32_MAX || (iNext == 0 && i + 1 != nEdges)) {
			return false;
		}
		iCurrent = iNext;
	}
	return iCurrent == 0;
}

SIR_FORCEINLINE bool expandHull(const SIRVec3* pPoints, uint32_t iPoint, const SIRHullBuildStorage& rStorage, uint32_t& nFaces, double fTolerance) noexcept
{
	uint32_t nEdges = 0;
	uint32_t nKeep = 0;
	for (uint32_t i = 0; i < nFaces; ++i) {
		const SIRHullFace face = rStorage.pFaces[i];
		if (!(hullFaceDistance(pPoints, face, pPoints[iPoint]) > fTolerance)) {
			rStorage.pFaces[nKeep++] = face;
			continue;
		}
		const bool bAB = addHullEdge(rStorage.pEdges, nEdges, rStorage.nEdgeCapacity, {face.a, face.b});
		const bool bBC = addHullEdge(rStorage.pEdges, nEdges, rStorage.nEdgeCapacity, {face.b, face.c});
		const bool bCA = addHullEdge(rStorage.pEdges, nEdges, rStorage.nEdgeCapacity, {face.c, face.a});
		if (!bAB || !bBC || !bCA) {
			return false;
		}
	}
	if (nKeep != nFaces && !isHullHorizon(rStorage.pEdges, nEdges)) {
		return false;
	}
	if (nEdges > rStorage.nFaceCapacity - nKeep) {
		return false;
	}
	for (uint32_t i = 0; i < nEdges; ++i) {
		const SIRHullEdge edge = rStorage.pEdges[i];
		rStorage.pFaces[nKeep++] = {edge.a, edge.b, iPoint};
	}
	nFaces = nKeep;
	return true;
}

SIR_FORCEINLINE bool tryBuildHull(const SIRVec3* pPoints, uint32_t nCount, const SIRHullBuildStorage& rStorage, SIRConvexHull& rOut, double fTolerance = 0) noexcept
{
	rOut = {};
	if (!pPoints || !rStorage.pFaces || !rStorage.pEdges) {
		return false;
	}
	if (nCount < 4 || rStorage.nFaceCapacity < 4 || rStorage.nEdgeCapacity < 3) {
		return false;
	}
	if (!std::isfinite(fTolerance) || fTolerance < 0) {
		return false;
	}
	for (uint32_t i = 0; i < nCount; ++i) {
		if (!sirAll(sirIsFinite(pPoints[i]), 3)) {
			return false;
		}
	}
	uint32_t szSeed[4]{};
	if (!findHullSeed(pPoints, nCount, szSeed, fTolerance)) {
		return false;
	}
	for (uint32_t i = 0; i < 4; ++i) {
		SIRHullFace face{szSeed[(i + 1) % 4], szSeed[(i + 2) % 4], szSeed[(i + 3) % 4]};
		if (hullFaceDistance(pPoints, face, pPoints[szSeed[i]]) > 0) {
			const uint32_t iTemp = face.b;
			face.b = face.c;
			face.c = iTemp;
		}
		rStorage.pFaces[i] = face;
	}
	uint32_t nFaces = 4;
	for (uint32_t i = 0; i < nCount; ++i) {
		if (i == szSeed[0] || i == szSeed[1]) {
			continue;
		}
		if (i == szSeed[2] || i == szSeed[3]) {
			continue;
		}
		if (!expandHull(pPoints, i, rStorage, nFaces, fTolerance)) {
			return false;
		}
	}
	// Validate containment and reject degeneracies rather than publish a broken hull.
	for (uint32_t i = 0; i < nFaces; ++i) {
		const SIRHullFace& rFace = rStorage.pFaces[i];
		const SIRHullEquation equation = hullEquation(pPoints[rFace.a], pPoints[rFace.b], pPoints[rFace.c]);
		for (uint32_t j = 0; j < nCount; ++j) {
			if (j == rFace.a || j == rFace.b || j == rFace.c) {
				continue;
			}
			const double fDistance = hullPlaneDistance(equation, pPoints[rFace.a], pPoints[j]);
			if (!std::isfinite(fDistance) || fDistance > fTolerance) {
				return false;
			}
		}
	}
	rOut = {pPoints, rStorage.pFaces, nCount, nFaces, fTolerance};
	return true;
}

SIR_FORCEINLINE bool contains(const SIRConvexHull& rHull, const SIRVec3& rPoint) noexcept
{
	if (!rHull.nFaces || !sirAll(sirIsFinite(rPoint), 3)) {
		return false;
	}
	for (uint32_t i = 0; i < rHull.nFaces; ++i) {
		if (hullFaceDistance(rHull.pPoints, rHull.pFaces[i], rPoint) > rHull.fTolerance) {
			return false;
		}
	}
	return true;
}

SIR_FORCEINLINE SIRVec3 support(const SIRConvexHull& rHull, const SIRVec3& rDirection) noexcept
{
	uint32_t iBest = UINT32_MAX;
	double fBest = -std::numeric_limits<double>::infinity();
	for (uint32_t i = 0; i < rHull.nPoints; ++i) {
		const SIRVec3& rP = rHull.pPoints[i];
		const double fDot = double(rP.x) * rDirection.x + double(rP.y) * rDirection.y + double(rP.z) * rDirection.z;
		const bool bBetter = fDot > fBest;
		iBest = bBetter ? i : iBest;
		fBest = bBetter ? fDot : fBest;
	}
	return iBest == UINT32_MAX ? SIRVec3{} : rHull.pPoints[iBest];
}

SIR_FORCEINLINE SIRAABB bounds(const SIRConvexHull& rHull) noexcept
{
	if (!rHull.nPoints) {
		return {};
	}
	SIRAABB result{rHull.pPoints[0], rHull.pPoints[0]};
	for (uint32_t i = 1; i < rHull.nPoints; ++i) {
		result.min = sirMin(result.min, rHull.pPoints[i]);
		result.max = sirMax(result.max, rHull.pPoints[i]);
	}
	return result;
}

SIR_FORCEINLINE SIRVec3 closestPoint(const SIRConvexHull& rHull, const SIRVec3& rPoint) noexcept
{
	if (!rHull.nFaces || contains(rHull, rPoint)) {
		return rPoint;
	}
	SIRVec3 result{};
	double fBest = std::numeric_limits<double>::infinity();
	for (uint32_t i = 0; i < rHull.nFaces; ++i) {
		const SIRHullFace& rFace = rHull.pFaces[i];
		const SIRVec3 point = sirClosestPoint(SIRTriangle{rHull.pPoints[rFace.a], rHull.pPoints[rFace.b], rHull.pPoints[rFace.c]}, rPoint);
		const double fDistance = sirDistanceSquaredDouble(point, rPoint);
		if (fDistance < fBest) {
			fBest = fDistance;
			result = point;
		}
	}
	return result;
}

// Optional query cache; the source hull and caller buffers must outlive the view.
struct SIRHullPlane
{
	double szNormal[3];
	double fDistance;
};

struct SIRPreparedHullStorage
{
	SIRHullPlane* pPlanes;
	SIRVec3* pVertices;
	uint8_t* pMarks;
	uint32_t nPlaneCapacity;
	uint32_t nVertexCapacity;
	uint32_t nMarkCapacity;
};

struct SIRPreparedHull
{
	SIRConvexHull hull;
	const SIRHullPlane* pPlanes = nullptr;
	const SIRVec3* pVertices = nullptr;
	uint32_t nPlanes = 0;
	uint32_t nVertices = 0;
	double fCoordinateScale = 0;
};

SIR_FORCEINLINE bool equalHullPlane(const SIRHullPlane& rA, const SIRHullPlane& rB) noexcept
{
	return (rA.szNormal[0] == rB.szNormal[0]) & (rA.szNormal[1] == rB.szNormal[1]) &
		(rA.szNormal[2] == rB.szNormal[2]) & (rA.fDistance == rB.fDistance);
}

inline bool tryPrepareHull(const SIRConvexHull& rHull, const SIRPreparedHullStorage& rStorage, SIRPreparedHull& rOut) noexcept
{
	rOut = {};
	if (!rHull.nFaces || !rHull.pFaces || !rStorage.pPlanes) {
		return false;
	}
	if (!rStorage.pMarks || !rStorage.pVertices || !rHull.pPoints) {
		return false;
	}
	if (rStorage.nMarkCapacity < rHull.nPoints) {
		return false;
	}
	std::memset(rStorage.pMarks, 0, rHull.nPoints);
	uint32_t nPlanes = 0;
	for (uint32_t i = 0; i < rHull.nFaces; ++i) {
		const SIRHullFace& rFace = rHull.pFaces[i];
		if (rFace.a >= rHull.nPoints || rFace.b >= rHull.nPoints || rFace.c >= rHull.nPoints) {
			return false;
		}
		const SIRVec3& rA = rHull.pPoints[rFace.a];
		const SIRHullEquation equation = hullEquation(rA, rHull.pPoints[rFace.b], rHull.pPoints[rFace.c]);
		if (!(equation.fLength > 0) || !std::isfinite(equation.fLength)) {
			return false;
		}
		SIRHullPlane plane{};
		for (uint32_t j = 0; j < 3; ++j) {
			plane.szNormal[j] = equation.szNormal[j] / equation.fLength;
			plane.fDistance += plane.szNormal[j] * rA[j];
		}
		bool bDuplicate = false;
		for (uint32_t j = 0; j < nPlanes; ++j) {
			if (equalHullPlane(rStorage.pPlanes[j], plane)) {
				bDuplicate = true;
				break;
			}
		}
		if (!bDuplicate) {
			if (nPlanes == rStorage.nPlaneCapacity) {
				return false;
			}
			rStorage.pPlanes[nPlanes++] = plane;
		}
		rStorage.pMarks[rFace.a] = 1;
		rStorage.pMarks[rFace.b] = 1;
		rStorage.pMarks[rFace.c] = 1;
	}
	uint32_t nVertices = 0;
	double fCoordinateScale = 0;
	for (uint32_t i = 0; i < rHull.nPoints; ++i) {
		for (uint32_t j = 0; j < 3; ++j) {
			fCoordinateScale = sirMax(fCoordinateScale, std::fabs(double(rHull.pPoints[i][j])));
		}
		// Tolerance-based hulls can omit extreme input points; retain all original support candidates in that case.
		if (!rStorage.pMarks[i] && rHull.fTolerance == 0) {
			continue;
		}
		if (nVertices == rStorage.nVertexCapacity) {
			return false;
		}
		rStorage.pVertices[nVertices++] = rHull.pPoints[i];
	}
	rOut = {rHull, rStorage.pPlanes, rStorage.pVertices, nPlanes, nVertices, fCoordinateScale};
	return true;
}

SIR_FORCEINLINE bool contains(const SIRPreparedHull& rHull, const SIRVec3& rPoint) noexcept
{
	if (!rHull.nPlanes || !sirAll(sirIsFinite(rPoint), 3)) {
		return false;
	}
	// Absolute coordinate scale bounds the cancellation introduced by the precomputed plane offset.
	// Use the original relative-coordinate predicates on the uncertain boundary.
	const double fScale = std::fabs(double(rPoint.x)) + std::fabs(double(rPoint.y)) + std::fabs(double(rPoint.z)) + 6 * rHull.fCoordinateScale + rHull.hull.fTolerance;
	const double fError = fScale * (64 * std::numeric_limits<double>::epsilon());
	bool bUncertain = false;
	for (uint32_t i = 0; i < rHull.nPlanes; ++i) {
		const SIRHullPlane& rPlane = rHull.pPlanes[i];
		const double fX = rPlane.szNormal[0] * rPoint.x;
		const double fY = rPlane.szNormal[1] * rPoint.y;
		const double fZ = rPlane.szNormal[2] * rPoint.z;
		const double fValue = fX + fY + fZ - rPlane.fDistance - rHull.hull.fTolerance;
		if (fValue > fError) {
			return false;
		}
		bUncertain |= fValue >= -fError;
	}
	return !bUncertain || contains(rHull.hull, rPoint);
}

// Any maximizing hull vertex is a valid support point. Ties need not match the original input order.
SIR_FORCEINLINE SIRVec3 support(const SIRPreparedHull& rHull, const SIRVec3& rDirection) noexcept
{
	SIRConvexHull view{};
	view.pPoints = rHull.pVertices;
	view.nPoints = rHull.nVertices;
	return support(view, rDirection);
}

#endif // __SIR_CONVEXHULL_H__
