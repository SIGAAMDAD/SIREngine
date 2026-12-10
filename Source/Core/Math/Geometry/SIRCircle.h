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

#ifndef __SIR_CIRCLE_H__
#define __SIR_CIRCLE_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/Geometry/SIRAABB2D.h>

struct SIRCircle
{
	SIRVec2 center;
	float radius = 0;
};

static_assert(sizeof(SIRCircle) == 12);

SIR_FORCEINLINE double distanceSquaredDouble(const SIRVec2& rA, const SIRVec2& rB) noexcept
{
	const double fX = double(rA.x) - rB.x;
	const double fY = double(rA.y) - rB.y;
	return fX * fX + fY * fY;
}

SIR_FORCEINLINE bool isValid(const SIRCircle& rCircle) noexcept
{
	return sirAll(sirIsFinite(rCircle.center), 2) && std::isfinite(rCircle.radius) && rCircle.radius >= 0;
}

SIR_FORCEINLINE bool contains(const SIRCircle& rCircle, const SIRVec2& rPoint) noexcept
{
	return distanceSquaredDouble(rCircle.center, rPoint) <= double(rCircle.radius) * rCircle.radius;
}

SIR_FORCEINLINE bool intersects(const SIRCircle& rA, const SIRCircle& rB) noexcept
{
	const double fRadius = double(rA.radius) + rB.radius;
	return distanceSquaredDouble(rA.center, rB.center) <= fRadius * fRadius;
}

SIR_FORCEINLINE bool intersects(const SIRCircle& rCircle, const SIRAABB2D& rBox) noexcept
{
	const double fX = sirMax(0.0, sirMax(double(rBox.min.x) - rCircle.center.x, double(rCircle.center.x) - rBox.max.x));
	const double fY = sirMax(0.0, sirMax(double(rBox.min.y) - rCircle.center.y, double(rCircle.center.y) - rBox.max.y));
	return fX * fX + fY * fY <= double(rCircle.radius) * rCircle.radius;
}

SIR_FORCEINLINE bool intersects(const SIRAABB2D& rBox, const SIRCircle& rCircle) noexcept
{
	return intersects(rCircle, rBox);
}

SIR_FORCEINLINE SIRVec2 closestPoint(const SIRCircle& rCircle, const SIRVec2& rPoint) noexcept
{
	const double fSquared = distanceSquaredDouble(rCircle.center, rPoint);
	if (fSquared <= double(rCircle.radius) * rCircle.radius) {
		return rPoint;
	}
	const double fScale = rCircle.radius / std::sqrt(fSquared);
	return SIRVec2(float(rCircle.center.x + (double(rPoint.x) - rCircle.center.x) * fScale),
		float(rCircle.center.y + (double(rPoint.y) - rCircle.center.y) * fScale));
}

SIR_FORCEINLINE SIRAABB2D bounds(const SIRCircle& rCircle) noexcept
{
	return {rCircle.center - rCircle.radius, rCircle.center + rCircle.radius};
}

#endif // __SIR_CIRCLE_H__
