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

#ifndef __SIR_MATRIX2X2_H__
#define __SIR_MATRIX2X2_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Math/Matrices/SIRMatrixBase.h>
#include "Core/Math/Vectors/SIRVec2.h"

struct SIRMatrix2x2 : public SIRMatrixBase<SIRMatrix2x2, 2>
{
	using SIRMatrixBase<SIRMatrix2x2, 2>::operator*;
	using SIRMatrixBase<SIRMatrix2x2, 2>::operator+;
	using SIRMatrixBase<SIRMatrix2x2, 2>::operator-;
	using SIRMatrixBase<SIRMatrix2x2, 2>::operator==;
	using SIRMatrixBase<SIRMatrix2x2, 2>::operator!=;
	using SIRMatrixBase<SIRMatrix2x2, 2>::operator+=;
	using SIRMatrixBase<SIRMatrix2x2, 2>::operator-=;
	using SIRMatrixBase<SIRMatrix2x2, 2>::operator*=;
	using SIRMatrixBase<SIRMatrix2x2, 2>::operator/=;
	// Row-major storage; row vectors multiply from the left (v * M).
	float m[2][2];

	constexpr SIRMatrix2x2() noexcept
		: m{ { 1.0f, 0.0f }, { 0.0f, 1.0f } }
	{
	}

	constexpr SIRMatrix2x2( float m00, float m01, float m10, float m11 ) noexcept
		: m{ { m00, m01 }, { m10, m11 } }
	{
	}

	constexpr explicit SIRMatrix2x2( float diagonal ) noexcept
		: m{ { diagonal, 0.0f }, { 0.0f, diagonal } }
	{
	}

	static constexpr SIRMatrix2x2 identity() noexcept
	{
		return SIRMatrix2x2();
	}

	static constexpr SIRMatrix2x2 scaling( const SIRVec2& scale ) noexcept
	{
		return SIRMatrix2x2( scale.x, 0.0f, 0.0f, scale.y );
	}

	static SIRMatrix2x2 rotation( float radians ) noexcept
	{
		const float c = cosf( radians ), s = sinf( radians );
		return SIRMatrix2x2( c, s, -s, c );
	}

	constexpr SIRMatrix2x2 operator+( const SIRMatrix2x2& b ) const noexcept
	{
		return SIRMatrix2x2( m[0][0] + b.m[0][0], m[0][1] + b.m[0][1], m[1][0] + b.m[1][0], m[1][1] + b.m[1][1] );
	}

	constexpr SIRMatrix2x2 operator-( const SIRMatrix2x2& b ) const noexcept
	{
		return SIRMatrix2x2( m[0][0] - b.m[0][0], m[0][1] - b.m[0][1], m[1][0] - b.m[1][0], m[1][1] - b.m[1][1] );
	}

	constexpr SIRMatrix2x2 operator*( float s ) const noexcept
	{
		return SIRMatrix2x2( m[0][0] * s, m[0][1] * s, m[1][0] * s, m[1][1] * s );
	}

	constexpr SIRMatrix2x2 operator/( float s ) const noexcept
	{
		return SIRMatrix2x2( m[0][0] / s, m[0][1] / s, m[1][0] / s, m[1][1] / s );
	}

	constexpr SIRMatrix2x2& operator+=( const SIRMatrix2x2& b ) noexcept
	{
		m[0][0] += b.m[0][0];
		m[0][1] += b.m[0][1];
		m[1][0] += b.m[1][0];
		m[1][1] += b.m[1][1];
		return *this;
	}

	constexpr SIRMatrix2x2& operator-=( const SIRMatrix2x2& b ) noexcept
	{
		m[0][0] -= b.m[0][0];
		m[0][1] -= b.m[0][1];
		m[1][0] -= b.m[1][0];
		m[1][1] -= b.m[1][1];
		return *this;
	}

	constexpr SIRMatrix2x2& operator*=( float s ) noexcept
	{
		m[0][0] *= s;
		m[0][1] *= s;
		m[1][0] *= s;
		m[1][1] *= s;
		return *this;
	}

	constexpr SIRMatrix2x2& operator/=( float s ) noexcept
	{
		m[0][0] /= s;
		m[0][1] /= s;
		m[1][0] /= s;
		m[1][1] /= s;
		return *this;
	}

	constexpr bool operator==( const SIRMatrix2x2& b ) const noexcept
	{
		return m[0][0] == b.m[0][0] && m[0][1] == b.m[0][1] && m[1][0] == b.m[1][0] && m[1][1] == b.m[1][1];
	}

	constexpr bool operator!=( const SIRMatrix2x2& b ) const noexcept
	{
		return !( *this == b );
	}

	constexpr SIRMatrix2x2 transposed() const noexcept
	{
		return SIRMatrix2x2( m[0][0], m[1][0], m[0][1], m[1][1] );
	}

	constexpr SIRMatrix2x2 operator*( const SIRMatrix2x2& b ) const noexcept
	{
		return SIRMatrix2x2(
			m[0][0] * b.m[0][0] + m[0][1] * b.m[1][0],
			m[0][0] * b.m[0][1] + m[0][1] * b.m[1][1],
			m[1][0] * b.m[0][0] + m[1][1] * b.m[1][0],
			m[1][0] * b.m[0][1] + m[1][1] * b.m[1][1]
		);
	}

	constexpr SIRVec2 multiplyColumn( const SIRVec2& v ) const noexcept
	{
		return SIRVec2( m[0][0] * v.x + m[0][1] * v.y, m[1][0] * v.x + m[1][1] * v.y );
	}

	constexpr float determinant() const noexcept
	{
		return m[0][0] * m[1][1] - m[0][1] * m[1][0];
	}

	bool tryInverse( SIRMatrix2x2& out, float epsilon = 1.0e-6f ) const noexcept
	{
		const float d = determinant();
		if ( fabsf( d ) <= epsilon )
			return false;
		const float q = 1.0f / d;
		out = SIRMatrix2x2( m[1][1] * q, -m[0][1] * q, -m[1][0] * q, m[0][0] * q );
		return true;
	}
};

constexpr SIRVec2 operator*( const SIRVec2& rV, const SIRMatrix2x2& rM ) noexcept
{
	SIRVec2 out;
	for ( uint32_t j = 0; j < 2; ++j ) {
		for ( uint32_t i = 0; i < 2; ++i ) {
			out[j] += rV[i] * rM.m[i][j];
		}
	}
	return out;
}

constexpr SIRMatrix2x2 operator*( float s, const SIRMatrix2x2& m ) noexcept
{
	return m * s;
}

#endif // __SIR_MATRIX2X2_H__
