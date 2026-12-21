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

#ifndef __SIR_MATRIX4X4_H__
#define __SIR_MATRIX4X4_H__

#include <Core/Math/Matrices/SIRMatrixBase.h>
#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "Core/Math/Vectors/SIRVec3.h"
#include "Core/Math/Vectors/SIRVec4.h"

struct SIRMatrix4x4 : public SIRMatrixBase<SIRMatrix4x4, 4>
{
	using SIRMatrixBase<SIRMatrix4x4, 4>::operator*;
	using SIRMatrixBase<SIRMatrix4x4, 4>::operator+;
	using SIRMatrixBase<SIRMatrix4x4, 4>::operator-;
	using SIRMatrixBase<SIRMatrix4x4, 4>::operator==;
	using SIRMatrixBase<SIRMatrix4x4, 4>::operator!=;
	using SIRMatrixBase<SIRMatrix4x4, 4>::operator+=;
	using SIRMatrixBase<SIRMatrix4x4, 4>::operator-=;
	using SIRMatrixBase<SIRMatrix4x4, 4>::operator*=;
	using SIRMatrixBase<SIRMatrix4x4, 4>::operator/=;
	// Row-major storage; row vectors multiply from the left (v * M).
	float m[4][4];

	constexpr SIRMatrix4x4() noexcept
		: m{ { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 0, 1 } }
	{
	}

	constexpr SIRMatrix4x4(
		float a,
		float b,
		float c,
		float d,
		float e,
		float f,
		float g,
		float h,
		float i,
		float j,
		float k,
		float l,
		float n,
		float o,
		float p,
		float q
	) noexcept
		: m{ { a, b, c, d }, { e, f, g, h }, { i, j, k, l }, { n, o, p, q } }
	{
	}

	constexpr explicit SIRMatrix4x4( float d ) noexcept
		: m{ { d, 0, 0, 0 }, { 0, d, 0, 0 }, { 0, 0, d, 0 }, { 0, 0, 0, d } }
	{
	}

	static constexpr SIRMatrix4x4 identity() noexcept
	{
		return SIRMatrix4x4();
	}

	static constexpr SIRMatrix4x4 translation( const SIRVec3& v ) noexcept
	{
		return SIRMatrix4x4( 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, v.x, v.y, v.z, 1 );
	}

	static constexpr SIRMatrix4x4 scaling( const SIRVec3& v ) noexcept
	{
		return SIRMatrix4x4( v.x, 0, 0, 0, 0, v.y, 0, 0, 0, 0, v.z, 0, 0, 0, 0, 1 );
	}

	static SIRMatrix4x4 rotationX( float a ) noexcept
	{
		const float c = cosf( a ), s = sinf( a );
		return SIRMatrix4x4( 1, 0, 0, 0, 0, c, s, 0, 0, -s, c, 0, 0, 0, 0, 1 );
	}

	static SIRMatrix4x4 rotationY( float a ) noexcept
	{
		const float c = cosf( a ), s = sinf( a );
		return SIRMatrix4x4( c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, 0, 0, 0, 1 );
	}

	static SIRMatrix4x4 rotationZ( float a ) noexcept
	{
		const float c = cosf( a ), s = sinf( a );
		return SIRMatrix4x4( c, s, 0, 0, -s, c, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 );
	}

	constexpr SIRMatrix4x4 operator+( const SIRMatrix4x4& b ) const noexcept
	{
		SIRMatrix4x4 o( 0 );
		for ( uint32_t i = 0; i < 4; ++i )
			for ( uint32_t j = 0; j < 4; ++j )
				o.m[i][j] = m[i][j] + b.m[i][j];
		return o;
	}

	constexpr SIRMatrix4x4 operator-( const SIRMatrix4x4& b ) const noexcept
	{
		SIRMatrix4x4 o( 0 );
		for ( uint32_t i = 0; i < 4; ++i )
			for ( uint32_t j = 0; j < 4; ++j )
				o.m[i][j] = m[i][j] - b.m[i][j];
		return o;
	}

	constexpr SIRMatrix4x4 operator*( float s ) const noexcept
	{
		SIRMatrix4x4 o( 0 );
		for ( uint32_t i = 0; i < 4; ++i )
			for ( uint32_t j = 0; j < 4; ++j )
				o.m[i][j] = m[i][j] * s;
		return o;
	}

	constexpr SIRMatrix4x4 operator/( float s ) const noexcept
	{
		SIRMatrix4x4 o( 0 );
		for ( uint32_t i = 0; i < 4; ++i )
			for ( uint32_t j = 0; j < 4; ++j )
				o.m[i][j] = m[i][j] / s;
		return o;
	}

	constexpr SIRMatrix4x4& operator+=( const SIRMatrix4x4& b ) noexcept
	{
		for ( uint32_t i = 0; i < 4; ++i )
			for ( uint32_t j = 0; j < 4; ++j )
				m[i][j] += b.m[i][j];
		return *this;
	}

	constexpr SIRMatrix4x4& operator-=( const SIRMatrix4x4& b ) noexcept
	{
		for ( uint32_t i = 0; i < 4; ++i )
			for ( uint32_t j = 0; j < 4; ++j )
				m[i][j] -= b.m[i][j];
		return *this;
	}

	constexpr SIRMatrix4x4& operator*=( float s ) noexcept
	{
		for ( uint32_t i = 0; i < 4; ++i )
			for ( uint32_t j = 0; j < 4; ++j )
				m[i][j] *= s;
		return *this;
	}

	constexpr SIRMatrix4x4& operator/=( float s ) noexcept
	{
		for ( uint32_t i = 0; i < 4; ++i )
			for ( uint32_t j = 0; j < 4; ++j )
				m[i][j] /= s;
		return *this;
	}

	constexpr bool operator==( const SIRMatrix4x4& b ) const noexcept
	{
		for ( uint32_t i = 0; i < 4; ++i )
			for ( uint32_t j = 0; j < 4; ++j )
				if ( m[i][j] != b.m[i][j] )
					return false;
		return true;
	}

	constexpr bool operator!=( const SIRMatrix4x4& b ) const noexcept
	{
		return !( *this == b );
	}

	constexpr SIRMatrix4x4 operator*( const SIRMatrix4x4& b ) const noexcept
	{
		SIRMatrix4x4 o( 0 );
		for ( uint32_t r = 0; r < 4; ++r )
			for ( uint32_t c = 0; c < 4; ++c )
				for ( uint32_t k = 0; k < 4; ++k )
					o.m[r][c] += m[r][k] * b.m[k][c];
		return o;
	}

	constexpr SIRVec3 transformPoint( const SIRVec3& v ) const noexcept
	{
		return transformVector(v)+SIRVec3(m[3][0],m[3][1],m[3][2]);
	}

	constexpr SIRVec4 multiplyColumn( const SIRVec4& vector ) const noexcept
	{
		return SIRVec4(
			m[0][0] * vector.x + m[0][1] * vector.y + m[0][2] * vector.z + m[0][3] * vector.w,
			m[1][0] * vector.x + m[1][1] * vector.y + m[1][2] * vector.z + m[1][3] * vector.w,
			m[2][0] * vector.x + m[2][1] * vector.y + m[2][2] * vector.z + m[2][3] * vector.w,
			m[3][0] * vector.x + m[3][1] * vector.y + m[3][2] * vector.z + m[3][3] * vector.w
		);
	}

	constexpr SIRVec3 transformVector( const SIRVec3& v ) const noexcept
	{
		return SIRVec3(m[0][0]*v.x+m[1][0]*v.y+m[2][0]*v.z,
			m[0][1]*v.x+m[1][1]*v.y+m[2][1]*v.z,m[0][2]*v.x+m[1][2]*v.y+m[2][2]*v.z);
	}

	float determinant() const noexcept
	{
		float a[4][4];
		for ( uint32_t r = 0; r < 4; ++r )
			for ( uint32_t c = 0; c < 4; ++c )
				a[r][c] = m[r][c];
		float d = 1.0f;
		for ( uint32_t c = 0; c < 4; ++c ) {
			uint32_t p = c;
			for ( uint32_t r = c + 1; r < 4; ++r )
				if ( fabsf( a[r][c] ) > fabsf( a[p][c] ) )
					p = r;
			if ( a[p][c] == 0.0f )
				return 0.0f;
			if ( p != c ) {
				for ( uint32_t k = 0; k < 4; ++k ) {
					const float t = a[p][k];
					a[p][k] = a[c][k];
					a[c][k] = t;
				}
				d = -d;
			}
			const float pivot = a[c][c];
			d *= pivot;
			for ( uint32_t r = c + 1; r < 4; ++r ) {
				const float q = a[r][c] / pivot;
				for ( uint32_t k = c + 1; k < 4; ++k )
					a[r][k] -= q * a[c][k];
			}
		}
		return d;
	}

	bool tryInverse( SIRMatrix4x4& out, float epsilon = 1.0e-6f ) const noexcept
	{
		float a[4][8];
		for ( uint32_t r = 0; r < 4; ++r )
			for ( uint32_t c = 0; c < 8; ++c )
				a[r][c] = c < 4 ? m[r][c] : ( c - 4 == r ? 1.0f : 0.0f );
		for ( uint32_t c = 0; c < 4; ++c ) {
			uint32_t p = c;
			for ( uint32_t r = c + 1; r < 4; ++r )
				if ( fabsf( a[r][c] ) > fabsf( a[p][c] ) )
					p = r;
			if ( fabsf( a[p][c] ) <= epsilon )
				return false;
			if ( p != c )
				for ( uint32_t k = 0; k < 8; ++k ) {
					const float t = a[p][k];
					a[p][k] = a[c][k];
					a[c][k] = t;
				}
			const float q = a[c][c];
			for ( uint32_t k = 0; k < 8; ++k )
				a[c][k] /= q;
			for ( uint32_t r = 0; r < 4; ++r )
				if ( r != c ) {
					const float f = a[r][c];
					for ( uint32_t k = 0; k < 8; ++k )
						a[r][k] -= f * a[c][k];
				}
		}
		SIRMatrix4x4 result( 0 );
		for ( uint32_t r = 0; r < 4; ++r )
			for ( uint32_t c = 0; c < 4; ++c )
				result.m[r][c] = a[r][c + 4];
		out = result;
		return true;
	}
};

constexpr SIRVec4 operator*(const SIRVec4& rV,const SIRMatrix4x4& rM) noexcept
{
	SIRVec4 out;
	for (uint32_t j=0;j<4;++j) {
		for (uint32_t i=0;i<4;++i) { out[j]+=rV[i]*rM.m[i][j]; }
	}
	return out;
}

constexpr SIRMatrix4x4 operator*( float s, const SIRMatrix4x4& m ) noexcept
{
	return m * s;
}

#endif // __SIR_MATRIX4X4_H__
