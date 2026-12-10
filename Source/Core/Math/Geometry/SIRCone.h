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

#ifndef __SIR_CONE_H__
#define __SIR_CONE_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/Geometry/SIRIntersection.h>

// Finite solid cone: apex + unit axis * height is the base center.
struct SIRCone
{
	SIRVec3 apex;
	SIRVec3 axis{0, 0, 1};
	float height = 0;
	float radius = 0;
};

static_assert(sizeof(SIRCone) == 32);

SIR_FORCEINLINE bool isValid(const SIRCone& rCone) noexcept
{
	const bool bHeight = std::isfinite(rCone.height) && rCone.height >= 0;
	const bool bRadius = std::isfinite(rCone.radius) && rCone.radius >= 0;
	const bool bAxis = sirAll(sirIsFinite(rCone.axis), 3) && std::fabs(sirLengthSquared(rCone.axis) - 1) <= 1e-5f;
	const bool bDimensions = bHeight && bRadius;
	return sirAll(sirIsFinite(rCone.apex), 3) && bAxis && bDimensions;
}

struct SIRConeSection
{
	double szAxis[3];
	double szRadial[3];
	double fZ;
	double fR;
};

SIR_FORCEINLINE SIRConeSection coneSection(const SIRCone& rCone, const SIRVec3& rPoint) noexcept
{
	SIRConeSection section{};
	const double fLength = std::sqrt(double(rCone.axis.x) * rCone.axis.x + double(rCone.axis.y) * rCone.axis.y + double(rCone.axis.z) * rCone.axis.z);
	for (uint32_t i = 0; i < 3; ++i) {
		section.szAxis[i] = rCone.axis[i] / fLength;
		section.szRadial[i] = double(rPoint[i]) - rCone.apex[i];
		section.fZ += section.szAxis[i] * section.szRadial[i];
	}
	for (uint32_t i = 0; i < 3; ++i) {
		section.szRadial[i] -= section.szAxis[i] * section.fZ;
		section.fR += section.szRadial[i] * section.szRadial[i];
	}
	section.fR = std::sqrt(section.fR);
	return section;
}

SIR_FORCEINLINE bool containsSection(const SIRCone& rCone, const SIRConeSection& rSection) noexcept
{
	if (rSection.fZ < 0 || rSection.fZ > rCone.height) {
		return false;
	}
	if (rCone.height == 0) {
		return rSection.fR <= rCone.radius;
	}
	return rSection.fR * rCone.height <= rSection.fZ * rCone.radius;
}

SIR_FORCEINLINE SIRVecBase<double, 2> closestSection(const SIRCone& rCone, const SIRConeSection& rSection) noexcept
{
	const double fZ = rSection.fZ;
	const double fR = rSection.fR;
	if (containsSection(rCone, rSection)) {
		return SIRVecBase<double, 2>(fZ, fR);
	}
	const double fH = rCone.height;
	const double fB = rCone.radius;
	const double fLength = fH * fH + fB * fB;
	const double fT = fLength > 0 ? sirClamp((fZ * fH + fR * fB) / fLength, 0.0, 1.0) : 0;
	const double fSideZ = fT * fH;
	const double fSideR = fT * fB;
	const double fBaseR = sirMin(fR, fB);
	const double fSideDistance = (fZ - fSideZ) * (fZ - fSideZ) + (fR - fSideR) * (fR - fSideR);
	const double fBaseDistance = (fZ - fH) * (fZ - fH) + (fR - fBaseR) * (fR - fBaseR);
	if (fSideDistance < fBaseDistance) {
		return SIRVecBase<double, 2>(fSideZ, fSideR);
	}
	return SIRVecBase<double, 2>(fH, fBaseR);
}

SIR_FORCEINLINE SIRVec3 closestPoint(const SIRCone& rCone, const SIRVec3& rPoint) noexcept
{
	const SIRConeSection section = coneSection(rCone, rPoint);
	if (containsSection(rCone, section)) {
		return rPoint;
	}
	const SIRVecBase<double, 2> point = closestSection(rCone, section);
	const double fScale = section.fR > 0 ? point[1] / section.fR : 0;
	SIRVec3 result;
	for (uint32_t i = 0; i < 3; ++i) {
		result[i] = float(rCone.apex[i] + section.szAxis[i] * point[0] + section.szRadial[i] * fScale);
	}
	return result;
}

SIR_FORCEINLINE bool contains(const SIRCone& rCone, const SIRVec3& rPoint) noexcept
{
	return containsSection(rCone, coneSection(rCone, rPoint));
}

SIR_FORCEINLINE bool intersects(const SIRCone& rCone, const SIRSphere& rSphere) noexcept
{
	const SIRConeSection section = coneSection(rCone, rSphere.center);
	const SIRVecBase<double, 2> point = closestSection(rCone, section);
	const double fZ = point[0] - section.fZ;
	const double fR = point[1] - section.fR;
	return fZ * fZ + fR * fR <= double(rSphere.radius) * rSphere.radius;
}

SIR_FORCEINLINE bool intersects(const SIRSphere& rSphere, const SIRCone& rCone) noexcept
{
	return intersects(rCone, rSphere);
}

SIR_FORCEINLINE SIRAABB bounds(const SIRCone& rCone) noexcept
{
	const SIRConeSection section = coneSection(rCone, rCone.apex);
	SIRAABB result;
	for (uint32_t i = 0; i < 3; ++i) {
		const double fCenter = rCone.apex[i] + section.szAxis[i] * rCone.height;
		const double fExtent = rCone.radius * std::sqrt(sirMax(0.0, 1 - section.szAxis[i] * section.szAxis[i]));
		result.min[i] = float(sirMin(double(rCone.apex[i]), fCenter - fExtent));
		result.max[i] = float(sirMax(double(rCone.apex[i]), fCenter + fExtent));
	}
	return result;
}

struct SIRPreparedCone
{
	SIRCone cone;
	double szAxis[3];
};

SIR_FORCEINLINE SIRPreparedCone prepare(const SIRCone& rCone) noexcept
{
	SIRPreparedCone prepared{rCone, {}};
	const double fLength = std::sqrt(double(rCone.axis.x) * rCone.axis.x + double(rCone.axis.y) * rCone.axis.y + double(rCone.axis.z) * rCone.axis.z);
	for (uint32_t i = 0; i < 3; ++i) {
		prepared.szAxis[i] = rCone.axis[i] / fLength;
	}
	return prepared;
}

SIR_FORCEINLINE bool contains(const SIRPreparedCone& rCone, const SIRVec3& rPoint) noexcept
{
	double szDelta[3];
	double fZ = 0;
	for (uint32_t i = 0; i < 3; ++i) {
		szDelta[i] = double(rPoint[i]) - rCone.cone.apex[i];
		fZ += rCone.szAxis[i] * szDelta[i];
	}
	if (fZ < 0 || fZ > rCone.cone.height) {
		return false;
	}
	double fRadialSquared = 0;
	for (uint32_t i = 0; i < 3; ++i) {
		const double fRadial = szDelta[i] - rCone.szAxis[i] * fZ;
		fRadialSquared += fRadial * fRadial;
	}
	const double fR = std::sqrt(fRadialSquared);
	if (rCone.cone.height == 0) {
		return fR <= rCone.cone.radius;
	}
	return fR * rCone.cone.height <= fZ * rCone.cone.radius;
}

#endif // __SIR_CONE_H__
