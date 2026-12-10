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

#ifndef __SIR_CAPSULE_H__
#define __SIR_CAPSULE_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/Geometry/SIRIntersection.h>

struct SIRCapsule
{
	SIRVec3 a;
	SIRVec3 b;
	float radius = 0;
};

static_assert(sizeof(SIRCapsule) == 28);

SIR_FORCEINLINE bool isValid(const SIRCapsule& rCapsule) noexcept
{
	const bool bRadius = std::isfinite(rCapsule.radius) && rCapsule.radius >= 0;
	return sirAll(sirIsFinite(rCapsule.a), 3) && sirAll(sirIsFinite(rCapsule.b), 3) && bRadius;
}

SIR_FORCEINLINE double segmentParameter(const SIRSegment& rSegment, const SIRVec3& rPoint) noexcept
{
	double fLength = 0;
	double fProjection = 0;
	for (uint32_t i = 0; i < 3; ++i) {
		const double fDelta = double(rSegment.b[i]) - rSegment.a[i];
		fLength += fDelta * fDelta;
		fProjection += (double(rPoint[i]) - rSegment.a[i]) * fDelta;
	}
	return fLength == 0 ? 0 : sirClamp(fProjection / fLength, 0.0, 1.0);
}

SIR_FORCEINLINE double distanceSquared(const SIRSegment& rSegment, const SIRVec3& rPoint) noexcept
{
	const double fT = segmentParameter(rSegment, rPoint);
	double fSum = 0;
	for (uint32_t i = 0; i < 3; ++i) {
		const double fDelta = double(rSegment.a[i]) + (double(rSegment.b[i]) - rSegment.a[i]) * fT - rPoint[i];
		fSum += fDelta * fDelta;
	}
	return fSum;
}

// Closest point on two finite segments. Computation uses FP64 to avoid
// overflow in differences and preserve very small nonzero segment lengths.
SIR_FORCEINLINE double distanceSquared(const SIRSegment& rA, const SIRSegment& rB) noexcept
{
	double fAA = 0;
	double fBB = 0;
	double fAB = 0;
	double fAR = 0;
	double fBR = 0;
	double szA[3];
	double szB[3];
	double szR[3];
	for (uint32_t i = 0; i < 3; ++i) {
		szA[i] = double(rA.b[i]) - rA.a[i];
		szB[i] = double(rB.b[i]) - rB.a[i];
		szR[i] = double(rA.a[i]) - rB.a[i];
		fAA += szA[i] * szA[i];
		fBB += szB[i] * szB[i];
		fAB += szA[i] * szB[i];
		fAR += szA[i] * szR[i];
		fBR += szB[i] * szR[i];
	}
	double fS = 0;
	double fT = 0;
	const double fDet = fAA * fBB - fAB * fAB;
	if (fDet > 0) {
		fS = sirClamp((fAB * fBR - fAR * fBB) / fDet, 0.0, 1.0);
	}
	if (fBB > 0) {
		fT = (fAB * fS + fBR) / fBB;
	}
	if (fT < 0 || fT > 1 || fBB == 0) {
		fT = sirClamp(fT, 0.0, 1.0);
		if (fAA > 0) {
			fS = sirClamp((fAB * fT - fAR) / fAA, 0.0, 1.0);
		}
	}
	double fSum = 0;
	for (uint32_t i = 0; i < 3; ++i) {
		const double fDelta = szR[i] + szA[i] * fS - szB[i] * fT;
		fSum += fDelta * fDelta;
	}
	return fSum;
}

// The squared distance to a box is piecewise quadratic along a segment.
// Split at the six slab crossings and minimize each quadratic exactly.
SIR_FORCEINLINE double distanceSquared(const SIRSegment& rSegment, const SIRAABB& rBox) noexcept
{
	double szCuts[8] = {0, 1};
	uint32_t nCuts = 2;
	double szDirection[3];
	for (uint32_t i = 0; i < 3; ++i) {
		szDirection[i] = double(rSegment.b[i]) - rSegment.a[i];
		if (szDirection[i] == 0) {
			continue;
		}
		const double szCrossings[2] = {(double(rBox.min[i]) - rSegment.a[i]) / szDirection[i], (double(rBox.max[i]) - rSegment.a[i]) / szDirection[i]};
		for (uint32_t j = 0; j < 2; ++j) {
			const double fT = szCrossings[j];
			if (fT > 0 && fT < 1) {
				uint32_t k = nCuts++;
				while (k > 0 && szCuts[k - 1] > fT) {
					szCuts[k] = szCuts[k - 1];
					--k;
				}
				szCuts[k] = fT;
			}
		}
	}
	double fBest = std::numeric_limits<double>::infinity();
	for (uint32_t j = 1; j < nCuts; ++j) {
		const double fMid = (szCuts[j - 1] + szCuts[j]) * 0.5;
		double fAA = 0;
		double fAB = 0;
		for (uint32_t i = 0; i < 3; ++i) {
			const double fValue = rSegment.a[i] + szDirection[i] * fMid;
			if (fValue >= rBox.min[i] && fValue <= rBox.max[i]) {
				continue;
			}
			const double fEdge = fValue < rBox.min[i] ? rBox.min[i] : rBox.max[i];
			fAA += szDirection[i] * szDirection[i];
			fAB += szDirection[i] * (double(rSegment.a[i]) - fEdge);
		}
		const double fT = fAA > 0 ? sirClamp(-fAB / fAA, szCuts[j - 1], szCuts[j]) : fMid;
		double fSum = 0;
		for (uint32_t i = 0; i < 3; ++i) {
			const double fValue = rSegment.a[i] + szDirection[i] * fT;
			const double fDelta = fValue - sirClamp(fValue, double(rBox.min[i]), double(rBox.max[i]));
			fSum += fDelta * fDelta;
		}
		fBest = sirMin(fBest, fSum);
	}
	return fBest;
}

SIR_FORCEINLINE bool contains(const SIRCapsule& rCapsule, const SIRVec3& rPoint) noexcept
{
	return distanceSquared(SIRSegment{rCapsule.a, rCapsule.b}, rPoint) <= double(rCapsule.radius) * rCapsule.radius;
}

SIR_FORCEINLINE bool intersects(const SIRCapsule& rA, const SIRCapsule& rB) noexcept
{
	const double fRadius = double(rA.radius) + rB.radius;
	return distanceSquared(SIRSegment{rA.a, rA.b}, SIRSegment{rB.a, rB.b}) <= fRadius * fRadius;
}

SIR_FORCEINLINE bool intersects(const SIRCapsule& rCapsule, const SIRSphere& rSphere) noexcept
{
	const double fRadius = double(rCapsule.radius) + rSphere.radius;
	return distanceSquared(SIRSegment{rCapsule.a, rCapsule.b}, rSphere.center) <= fRadius * fRadius;
}

SIR_FORCEINLINE bool intersects(const SIRCapsule& rCapsule, const SIRAABB& rBox) noexcept
{
	for (uint32_t i = 0; i < 3; ++i) {
		const double fMin = sirMin(double(rCapsule.a[i]), double(rCapsule.b[i])) - rCapsule.radius;
		const double fMax = sirMax(double(rCapsule.a[i]), double(rCapsule.b[i])) + rCapsule.radius;
		if (fMax < rBox.min[i] || fMin > rBox.max[i]) {
			return false;
		}
	}
	return distanceSquared(SIRSegment{rCapsule.a, rCapsule.b}, rBox) <= double(rCapsule.radius) * rCapsule.radius;
}

SIR_FORCEINLINE bool intersects(const SIRSphere& rSphere, const SIRCapsule& rCapsule) noexcept
{
	return intersects(rCapsule, rSphere);
}

SIR_FORCEINLINE bool intersects(const SIRAABB& rBox, const SIRCapsule& rCapsule) noexcept
{
	return intersects(rCapsule, rBox);
}

SIR_FORCEINLINE SIRVec3 closestPoint(const SIRCapsule& rCapsule, const SIRVec3& rPoint) noexcept
{
	const double fT = segmentParameter({rCapsule.a, rCapsule.b}, rPoint);
	double szCenter[3];
	double fDistance = 0;
	for (uint32_t i = 0; i < 3; ++i) {
		szCenter[i] = rCapsule.a[i] + (double(rCapsule.b[i]) - rCapsule.a[i]) * fT;
		const double fDelta = double(rPoint[i]) - szCenter[i];
		fDistance += fDelta * fDelta;
	}
	if (fDistance <= double(rCapsule.radius) * rCapsule.radius) {
		return rPoint;
	}
	const double fScale = rCapsule.radius / std::sqrt(fDistance);
	SIRVec3 result;
	for (uint32_t i = 0; i < 3; ++i) {
		result[i] = float(szCenter[i] + (double(rPoint[i]) - szCenter[i]) * fScale);
	}
	return result;
}

SIR_FORCEINLINE SIRAABB bounds(const SIRCapsule& rCapsule) noexcept
{
	return {sirMin(rCapsule.a, rCapsule.b) - rCapsule.radius, sirMax(rCapsule.a, rCapsule.b) + rCapsule.radius};
}

struct SIRPreparedCapsule
{
	SIRCapsule capsule;
	double szDirection[3];
	double fLengthSquared;
	double fRadiusSquared;
};

SIR_FORCEINLINE SIRPreparedCapsule prepare(const SIRCapsule& rCapsule) noexcept
{
	SIRPreparedCapsule prepared{};
	prepared.capsule = rCapsule;
	for (uint32_t i = 0; i < 3; ++i) {
		prepared.szDirection[i] = double(rCapsule.b[i]) - rCapsule.a[i];
		prepared.fLengthSquared += prepared.szDirection[i] * prepared.szDirection[i];
	}
	prepared.fRadiusSquared = double(rCapsule.radius) * rCapsule.radius;
	return prepared;
}

SIR_FORCEINLINE bool contains(const SIRPreparedCapsule& rCapsule, const SIRVec3& rPoint) noexcept
{
	double fProjection = 0;
	for (uint32_t i = 0; i < 3; ++i) {
		fProjection += (double(rPoint[i]) - rCapsule.capsule.a[i]) * rCapsule.szDirection[i];
	}
	const double fT = rCapsule.fLengthSquared == 0 ? 0 : sirClamp(fProjection / rCapsule.fLengthSquared, 0.0, 1.0);
	double fSquared = 0;
	for (uint32_t i = 0; i < 3; ++i) {
		const double fDelta = double(rCapsule.capsule.a[i]) + rCapsule.szDirection[i] * fT - rPoint[i];
		fSquared += fDelta * fDelta;
	}
	return fSquared <= rCapsule.fRadiusSquared;
}

#endif // __SIR_CAPSULE_H__
