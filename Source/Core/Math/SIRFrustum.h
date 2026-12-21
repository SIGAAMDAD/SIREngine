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

#ifndef __SIR_FRUSTUM_H__
#define __SIR_FRUSTUM_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Math/SIRBVHBounds.h>
#include <Core/Math/Matrices/SIRProjection.h>

struct SIRFrustum
{
	float szPlanes[6][4]{};
	uint32_t nPlaneMask = 0;
	uint32_t cullBVH8( const SIRBVH8Bounds& b, const float p[6][4] ) noexcept;
};

static_assert( sizeof( SIRFrustum ) == 100, "frustum layout" );

SIR_FORCEINLINE bool sirExtractFrustum( const SIRMatrix4x4& m, SIRClipDepth depth, SIRFrustum& out ) noexcept
{
	SIRFrustum f;
	for ( uint32_t i = 0; i < 6; ++i ) {
		const uint32_t axis = i / 2;
		const float sign = ( i & 1 ) ? -1.0f : 1.0f;
		double p[4];
		for ( uint32_t j = 0; j < 4; ++j ) {
			p[j] = ( i == 4 && depth == SIRClipDepth::ZeroToOne ) ? double( m.m[j][2] ) : double( m.m[j][3] ) + sign * m.m[j][axis];
		}
		const double len = std::sqrt( p[0] * p[0] + p[1] * p[1] + p[2] * p[2] );
		if ( len == 0 ) {
			if ( i < 4 || p[3] < 0 || !std::isfinite( p[3] ) ) {
				return false;
			}
			continue;
		}
		if ( !std::isfinite( len ) ) {
			return false;
		}
		for ( uint32_t j = 0; j < 4; ++j ) {
			f.szPlanes[i][j] = float( p[j] / len );
			if ( !std::isfinite( f.szPlanes[i][j] ) ) {
				return false;
			}
		}
		f.nPlaneMask |= 1u << i;
	}
	if ( ( f.nPlaneMask & 15u ) != 15u || !( f.nPlaneMask & 48u ) ) {
		return false;
	}
	out = f;
	return true;
}

SIR_FORCEINLINE uint32_t SIRFrustum::cullBVH8( const SIRBVH8Bounds& b, const float p[6][4] ) noexcept
{
	uint32_t mask = 0;
	for ( uint32_t i = 0; i < 8; ++i ) {
		bool visible = true;
		for ( uint32_t j = 0; j < 6; ++j ) {
			const double s = double( p[j][0] ) * b.szCenterX[i] + double( p[j][1] ) * b.szCenterY[i] + double( p[j][2] ) * b.szCenterZ[i] + p[j][3];
			const double r = std::fabs( double( p[j][0] ) ) * b.szExtentX[i] + std::fabs( double( p[j][1] ) ) * b.szExtentY[i] +
				std::fabs( double( p[j][2] ) ) * b.szExtentZ[i];
			if ( s + r < 0 ) {
				visible = false;
				break;
			}
		}
		if ( visible ) {
			mask |= 1u << i;
		}
	}
	return mask;
}

#endif
