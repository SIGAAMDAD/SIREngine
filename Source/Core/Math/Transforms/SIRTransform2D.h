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

#ifndef __SIR_TRANSFORM_2D_H__
#define __SIR_TRANSFORM_2D_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "Core/Math/Vectors/SIRVec2.h"
#include "Core/Math/Matrices/SIRMatrix3x3.h"

struct SIRTransform2D
{
	// Rotation is in radians.
	SIRVec2 position;
	float rotation;
	SIRVec2 scale;

	constexpr SIRTransform2D() noexcept
		: position(),
		  rotation( 0.0f ),
		  scale( 1.0f, 1.0f )
	{
	}

	constexpr SIRTransform2D( const SIRVec2& p, float r, const SIRVec2& s ) noexcept
		: position( p ),
		  rotation( r ),
		  scale( s )
	{
	}

	SIRMatrix3x3 toMatrix() const noexcept
	{
		const float c = cosf( rotation ), s = sinf( rotation );
		const SIRMatrix3x3 scaleMatrix( scale.x, 0, 0, 0, scale.y, 0, 0, 0, 1 );
		const SIRMatrix3x3 rotationMatrix( c, s, 0, -s, c, 0, 0, 0, 1 );
		const SIRMatrix3x3 translationMatrix( 1, 0, 0, 0, 1, 0, position.x, position.y, 1 );
		return scaleMatrix * rotationMatrix * translationMatrix;
	}

	SIRVec2 transformPoint( const SIRVec2& point ) const noexcept
	{
		const SIRMatrix3x3 m = toMatrix();
		return m.transformPoint(point);
	}

	SIRVec2 transformVector( const SIRVec2& vector ) const noexcept
	{
		const SIRMatrix3x3 m = toMatrix();
		return SIRVec2( m[0][0] * vector.x + m[1][0] * vector.y, m[0][1] * vector.x + m[1][1] * vector.y );
	}
};

#endif // __SIR_TRANSFORM_2D_H__
