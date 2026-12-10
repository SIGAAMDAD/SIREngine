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

#ifndef __SIR_RECT2D_H__
#define __SIR_RECT2D_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/Geometry/SIRAABB2D.h>

struct SIRRect2D
{
	SIRVec2 position;
	SIRVec2 size;
};

static_assert(sizeof(SIRRect2D) == 16);

SIR_FORCEINLINE SIRAABB2D bounds(const SIRRect2D& rRect) noexcept
{
	return {rRect.position, rRect.position + rRect.size};
}

SIR_FORCEINLINE bool isValid(const SIRRect2D& rRect) noexcept
{
	return sirAll(sirIsFinite(rRect.size), 2) && sirAll(sirGreaterEqual(rRect.size, SIRVec2{}), 2) && isValid(bounds(rRect));
}

SIR_FORCEINLINE bool contains(const SIRRect2D& rRect, const SIRVec2& rPoint) noexcept
{
	return contains(bounds(rRect), rPoint);
}

SIR_FORCEINLINE bool intersects(const SIRRect2D& rA, const SIRRect2D& rB) noexcept
{
	return intersects(bounds(rA), bounds(rB));
}

SIR_FORCEINLINE double area(const SIRRect2D& rRect) noexcept
{
	return double(rRect.size.x) * rRect.size.y;
}

#endif // __SIR_RECT2D_H__
