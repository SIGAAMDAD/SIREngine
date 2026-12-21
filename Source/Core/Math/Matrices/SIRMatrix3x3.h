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

#ifndef __SIR_MATRIX3X3_H__
#define __SIR_MATRIX3X3_H__

#include <Core/Math/Matrices/SIRMatrixBase.h>
#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "Core/Math/Vectors/SIRVec2.h"
#include "Core/Math/Vectors/SIRVec3.h"

struct SIRMatrix3x3 : public SIRMatrixBase<SIRMatrix3x3, 3>
{
	using SIRMatrixBase<SIRMatrix3x3, 3>::operator*;
	using SIRMatrixBase<SIRMatrix3x3, 3>::operator+;
	using SIRMatrixBase<SIRMatrix3x3, 3>::operator-;
	using SIRMatrixBase<SIRMatrix3x3, 3>::operator==;
	using SIRMatrixBase<SIRMatrix3x3, 3>::operator!=;
	using SIRMatrixBase<SIRMatrix3x3, 3>::operator+=;
	using SIRMatrixBase<SIRMatrix3x3, 3>::operator-=;
	using SIRMatrixBase<SIRMatrix3x3, 3>::operator*=;
	using SIRMatrixBase<SIRMatrix3x3, 3>::operator/=;
	// Row-major storage; row vectors multiply from the left (v * M).
	float m[3][3];

	constexpr SIRMatrix3x3() noexcept
		: m{ { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } }
	{
	}

	constexpr SIRMatrix3x3( float a, float b, float c, float d, float e, float f, float g, float h, float i ) noexcept
		: m{ { a, b, c }, { d, e, f }, { g, h, i } }
	{
	}

	constexpr explicit SIRMatrix3x3( float d ) noexcept
		: m{ { d, 0, 0 }, { 0, d, 0 }, { 0, 0, d } }
	{
	}

	static constexpr SIRMatrix3x3 identity() noexcept
	{
		return SIRMatrix3x3();
	}

	static constexpr SIRMatrix3x3 scaling( const SIRVec3& v ) noexcept
	{
		return SIRMatrix3x3( v.x, 0, 0, 0, v.y, 0, 0, 0, v.z );
	}

	static constexpr SIRMatrix3x3 translation( const SIRVec2& v ) noexcept
	{
		return SIRMatrix3x3( 1, 0, 0, 0, 1, 0, v.x, v.y, 1 );
	}

	static SIRMatrix3x3 rotation( float a ) noexcept
	{
		const float c = cosf( a ), s = sinf( a );
		return SIRMatrix3x3( c, s, 0, -s, c, 0, 0, 0, 1 );
	}

	static SIRMatrix3x3 rotationX( float a ) noexcept
	{
		const float c = cosf( a ), s = sinf( a );
		return SIRMatrix3x3( 1, 0, 0, 0, c, s, 0, -s, c );
	}

	static SIRMatrix3x3 rotationY( float a ) noexcept
	{
		const float c = cosf( a ), s = sinf( a );
		return SIRMatrix3x3( c, 0, -s, 0, 1, 0, s, 0, c );
	}

	static SIRMatrix3x3 rotationZ( float a ) noexcept
	{
		const float c = cosf( a ), s = sinf( a );
		return SIRMatrix3x3( c, s, 0, -s, c, 0, 0, 0, 1 );
	}

	constexpr SIRMatrix3x3 operator+( const SIRMatrix3x3& b ) const noexcept
	{
		SIRMatrix3x3 o( 0 );
		for ( uint32_t i = 0; i < 3; ++i )
			for ( uint32_t j = 0; j < 3; ++j )
				o.m[i][j] = m[i][j] + b.m[i][j];
		return o;
	}

	constexpr SIRMatrix3x3 operator-( const SIRMatrix3x3& b ) const noexcept
	{
		SIRMatrix3x3 o( 0 );
		for ( uint32_t i = 0; i < 3; ++i )
			for ( uint32_t j = 0; j < 3; ++j )
				o.m[i][j] = m[i][j] - b.m[i][j];
		return o;
	}

	constexpr SIRMatrix3x3 operator*( float s ) const noexcept
	{
		SIRMatrix3x3 o( 0 );
		for ( uint32_t i = 0; i < 3; ++i )
			for ( uint32_t j = 0; j < 3; ++j )
				o.m[i][j] = m[i][j] * s;
		return o;
	}

	constexpr SIRMatrix3x3 operator/( float s ) const noexcept
	{
		SIRMatrix3x3 o( 0 );
		for ( uint32_t i = 0; i < 3; ++i )
			for ( uint32_t j = 0; j < 3; ++j )
				o.m[i][j] = m[i][j] / s;
		return o;
	}

	constexpr SIRMatrix3x3& operator+=( const SIRMatrix3x3& b ) noexcept
	{
		for ( uint32_t i = 0; i < 3; ++i )
			for ( uint32_t j = 0; j < 3; ++j )
				m[i][j] += b.m[i][j];
		return *this;
	}

	constexpr SIRMatrix3x3& operator-=( const SIRMatrix3x3& b ) noexcept
	{
		for ( uint32_t i = 0; i < 3; ++i )
			for ( uint32_t j = 0; j < 3; ++j )
				m[i][j] -= b.m[i][j];
		return *this;
	}

	constexpr SIRMatrix3x3& operator*=( float s ) noexcept
	{
		for ( uint32_t i = 0; i < 3; ++i )
			for ( uint32_t j = 0; j < 3; ++j )
				m[i][j] *= s;
		return *this;
	}

	constexpr SIRMatrix3x3& operator/=( float s ) noexcept
	{
		for ( uint32_t i = 0; i < 3; ++i )
			for ( uint32_t j = 0; j < 3; ++j )
				m[i][j] /= s;
		return *this;
	}

	constexpr bool operator==( const SIRMatrix3x3& b ) const noexcept
	{
		for ( uint32_t i = 0; i < 3; ++i )
			for ( uint32_t j = 0; j < 3; ++j )
				if ( m[i][j] != b.m[i][j] )
					return false;
		return true;
	}

	constexpr bool operator!=( const SIRMatrix3x3& b ) const noexcept
	{
		return !( *this == b );
	}

	constexpr SIRMatrix3x3 operator*( const SIRMatrix3x3& b ) const noexcept
	{
		SIRMatrix3x3 o( 0 );
		for ( uint32_t r = 0; r < 3; ++r )
			for ( uint32_t c = 0; c < 3; ++c )
				for ( uint32_t k = 0; k < 3; ++k )
					o.m[r][c] += m[r][k] * b.m[k][c];
		return o;
	}

	constexpr SIRVec3 multiplyColumn( const SIRVec3& v ) const noexcept
	{
		return SIRVec3(
			m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z, m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z, m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z
		);
	}

	constexpr SIRVec2 transformPoint( const SIRVec2& v ) const noexcept
	{
		return SIRVec2(m[0][0]*v.x+m[1][0]*v.y+m[2][0],m[0][1]*v.x+m[1][1]*v.y+m[2][1]);
	}

	constexpr float determinant() const noexcept
	{
		return m[0][0] * ( m[1][1] * m[2][2] - m[1][2] * m[2][1] ) - m[0][1] * ( m[1][0] * m[2][2] - m[1][2] * m[2][0] ) +
			   m[0][2] * ( m[1][0] * m[2][1] - m[1][1] * m[2][0] );
	}

	constexpr SIRMatrix3x3 transposed() const noexcept
	{
		return SIRMatrix3x3( m[0][0], m[1][0], m[2][0], m[0][1], m[1][1], m[2][1], m[0][2], m[1][2], m[2][2] );
	}

	bool tryInverse( SIRMatrix3x3& o, float epsilon = 1.0e-6f ) const noexcept
	{
		const float d = determinant();
		if ( fabsf( d ) <= epsilon )
			return false;
		const float q = 1.0f / d;
		o = SIRMatrix3x3(
			( m[1][1] * m[2][2] - m[1][2] * m[2][1] ) * q,
			( m[0][2] * m[2][1] - m[0][1] * m[2][2] ) * q,
			( m[0][1] * m[1][2] - m[0][2] * m[1][1] ) * q,
			( m[1][2] * m[2][0] - m[1][0] * m[2][2] ) * q,
			( m[0][0] * m[2][2] - m[0][2] * m[2][0] ) * q,
			( m[0][2] * m[1][0] - m[0][0] * m[1][2] ) * q,
			( m[1][0] * m[2][1] - m[1][1] * m[2][0] ) * q,
			( m[0][1] * m[2][0] - m[0][0] * m[2][1] ) * q,
			( m[0][0] * m[1][1] - m[0][1] * m[1][0] ) * q
		);
		return true;
	}
};

constexpr SIRVec3 operator*(const SIRVec3& rV,const SIRMatrix3x3& rM) noexcept
{
	SIRVec3 out;
	for (uint32_t j=0;j<3;++j) {
		for (uint32_t i=0;i<3;++i) { out[j]+=rV[i]*rM.m[i][j]; }
	}
	return out;
}

constexpr SIRMatrix3x3 operator*( float s, const SIRMatrix3x3& m ) noexcept
{
	return m * s;
}

#endif // __SIR_MATRIX3X3_H__
