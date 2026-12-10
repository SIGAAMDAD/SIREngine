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

#ifndef __SIR_AABB2D_H__
#define __SIR_AABB2D_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/Vectors/SIRVectorMath.h>
#include <Core/Math/Matrices/SIRMatrix3x3.h>

struct SIRAABB2D
{
	SIRVec2 min;
	SIRVec2 max;
};

static_assert(sizeof(SIRAABB2D) == 16);

SIR_FORCEINLINE bool isValid(const SIRAABB2D& rBox) noexcept
{
	return sirAll(sirIsFinite(rBox.min), 2) && sirAll(sirIsFinite(rBox.max), 2) && sirAll(sirLessEqual(rBox.min, rBox.max), 2);
}

SIR_FORCEINLINE bool contains(const SIRAABB2D& rBox, const SIRVec2& rPoint) noexcept
{
	return (rBox.min.x <= rPoint.x) & (rBox.min.y <= rPoint.y) & (rPoint.x <= rBox.max.x) & (rPoint.y <= rBox.max.y);
}

SIR_FORCEINLINE bool contains(const SIRAABB2D& rOuter, const SIRAABB2D& rInner) noexcept
{
	return contains(rOuter, rInner.min) && contains(rOuter, rInner.max);
}

SIR_FORCEINLINE bool intersects(const SIRAABB2D& rA, const SIRAABB2D& rB) noexcept
{
	return (rA.min.x <= rB.max.x) & (rA.min.y <= rB.max.y) & (rA.max.x >= rB.min.x) & (rA.max.y >= rB.min.y);
}

SIR_FORCEINLINE SIRVec2 closestPoint(const SIRAABB2D& rBox, const SIRVec2& rPoint) noexcept
{
	return sirClamp(rPoint, rBox.min, rBox.max);
}

SIR_FORCEINLINE SIRAABB2D mergeBounds(const SIRAABB2D& rA, const SIRAABB2D& rB) noexcept
{
	return {sirMin(rA.min, rB.min), sirMax(rA.max, rB.max)};
}

SIR_FORCEINLINE double area(const SIRAABB2D& rBox) noexcept
{
	return (double(rBox.max.x) - rBox.min.x) * (double(rBox.max.y) - rBox.min.y);
}

SIR_FORCEINLINE SIRAABB2D transformBounds(const SIRMatrix3x3& rMatrix, const SIRAABB2D& rBox) noexcept
{
	SIRAABB2D result;
	for (uint32_t i = 0; i < 2; ++i) {
		const bool bNegativeX = rMatrix.m[0][i] < 0;
		const bool bNegativeY = rMatrix.m[1][i] < 0;
		const float fMinX = bNegativeX ? rBox.max.x : rBox.min.x;
		const float fMinY = bNegativeY ? rBox.max.y : rBox.min.y;
		const float fMaxX = bNegativeX ? rBox.min.x : rBox.max.x;
		const float fMaxY = bNegativeY ? rBox.min.y : rBox.max.y;
		result.min[i] = rMatrix.m[0][i] * fMinX + rMatrix.m[1][i] * fMinY + rMatrix.m[2][i];
		result.max[i] = rMatrix.m[0][i] * fMaxX + rMatrix.m[1][i] * fMaxY + rMatrix.m[2][i];
	}
	return result;
}

#endif // __SIR_AABB2D_H__
