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

#ifndef __SIR_MATRIX_BASE_H__
#define __SIR_MATRIX_BASE_H__
#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <stdint.h>
#include <type_traits>
#include <Core/Math/SIRIntegerMath.h>
#include <Core/SIMD/SIRSIMD.h>
#include <Core/SIMD/SIRSIMDTypes.h>

template <typename Derived, uint32_t N, uint32_t C = N, typename T = float>
class SIRMatrixBase
{
public:
	using component_type = T;
	static constexpr uint32_t Rows = N, Columns = C;

	constexpr T *operator[]( uint32_t r ) noexcept
	{
		return self().m[r];
	}

	constexpr const T *operator[]( uint32_t r ) const noexcept
	{
		return self().m[r];
	}

	constexpr T& operator()( uint32_t r, uint32_t c ) noexcept
	{
		return self().m[r][c];
	}

	constexpr const T& operator()( uint32_t r, uint32_t c ) const noexcept
	{
		return self().m[r][c];
	}

	constexpr T *data() noexcept
	{
		return &self().m[0][0];
	}

	constexpr const T *data() const noexcept
	{
		return &self().m[0][0];
	}

	// Unary plus.
	constexpr Derived operator+( void ) const noexcept
	{
		return self();
	}

	// Unary minus (negation). Float types route through the SIMD unary kernel.
	Derived operator-( void ) const noexcept
	{
		if constexpr ( std::is_floating_point<T>::value ) {
			Derived o( 0 );
			auto& rKernels = SIRSIMD::getMathKernels();
			rKernels.mathUnaryFloat( o.data(), self().data(), N * C, SIRSIMDUnaryOp::Negate );
			return o;
		} else {
			Derived o( 0 );
			for ( uint32_t r = 0; r < N; ++r ) {
				for ( uint32_t c = 0; c < C; ++c ) {
					o.m[r][c] = wrappingSubtract( T( 0 ), self().m[r][c] );
				}
			}
			return o;
		}
	}

	constexpr Derived operator+( const Derived& b ) const noexcept
	{
		Derived o( 0 );
		for ( uint32_t r = 0; r < N; ++r ) {
			for ( uint32_t c = 0; c < C; ++c ) {
				o.m[r][c] = wrappingAdd( self().m[r][c], b.m[r][c] );
			}
		}
		return o;
	}

	constexpr Derived operator-( const Derived& b ) const noexcept
	{
		Derived o( 0 );
		for ( uint32_t r = 0; r < N; ++r ) {
			for ( uint32_t c = 0; c < C; ++c ) {
				o.m[r][c] = wrappingSubtract( self().m[r][c], b.m[r][c] );
			}
		}
		return o;
	}

	// Scalar multiply routed through SIMD for float types.
	Derived operator*( T s ) const noexcept
	{
		if constexpr ( std::is_floating_point<T>::value ) {
			Derived o( 0 );
			auto& rKernels = SIRSIMD::getMathKernels();
			rKernels.mathScalarFloat( o.data(), self().data(), s, N * C, SIRSIMDScalarOp::Multiply );
			return o;
		} else {
			Derived o( 0 );
			for ( uint32_t r = 0; r < N; ++r ) {
				for ( uint32_t c = 0; c < C; ++c ) {
					o.m[r][c] = wrappingMultiply( self().m[r][c], s );
				}
			}
			return o;
		}
	}

	// Scalar divide routed through SIMD for float types.
	Derived operator/( T s ) const noexcept
	{
		if constexpr ( std::is_floating_point<T>::value ) {
			Derived o( 0 );
			auto& rKernels = SIRSIMD::getMathKernels();
			rKernels.mathScalarFloat( o.data(), self().data(), s, N * C, SIRSIMDScalarOp::Divide );
			return o;
		} else {
			Derived o( 0 );
			for ( uint32_t r = 0; r < N; ++r ) {
				for ( uint32_t c = 0; c < C; ++c ) {
					o.m[r][c] = wrappingDivide( self().m[r][c], s );
				}
			}
			return o;
		}
	}

	constexpr Derived& operator+=( const Derived& b ) noexcept
	{
		for ( uint32_t r = 0; r < N; ++r ) {
			for ( uint32_t c = 0; c < C; ++c ) {
				self().m[r][c] = wrappingAdd( self().m[r][c], b.m[r][c] );
			}
		}
		return self();
	}

	constexpr Derived& operator-=( const Derived& b ) noexcept
	{
		for ( uint32_t r = 0; r < N; ++r ) {
			for ( uint32_t c = 0; c < C; ++c ) {
				self().m[r][c] = wrappingSubtract( self().m[r][c], b.m[r][c] );
			}
		}
		return self();
	}

	constexpr Derived& operator*=( T s ) noexcept
	{
		for ( uint32_t r = 0; r < N; ++r ) {
			for ( uint32_t c = 0; c < C; ++c ) {
				self().m[r][c] = wrappingMultiply( self().m[r][c], s );
			}
		}
		return self();
	}

	constexpr Derived& operator/=( T s ) noexcept
	{
		self() = self() / s;
		return self();
	}

	constexpr Derived& operator*=( const Derived& b ) noexcept
	{
		self() = self() * b;
		return self();
	}

	// Exact component equality.
	constexpr bool operator==( const Derived& b ) const noexcept
	{
		if constexpr ( std::is_floating_point<T>::value ) {
			auto& rKernels = SIRSIMD::getMathKernels();
			return rKernels.mathEqualFloat( self().data(), b.data(), N * C );
		} else {
			for ( uint32_t r = 0; r < N; ++r ) {
				for ( uint32_t c = 0; c < C; ++c ) {
					if ( self().m[r][c] != b.m[r][c] ) {
						return false;
					}
				}
			}
			return true;
		}
	}

	constexpr bool operator!=( const Derived& b ) const noexcept
	{
		return !( *this == b );
	}

	constexpr Derived transposed() const noexcept
	{
		static_assert( N == C, "square transpose only in derived mode" );
		Derived result( 0 );
		for ( uint32_t r = 0; r < N; ++r ) {
			for ( uint32_t c = 0; c < C; ++c ) {
				result.m[r][c] = self().m[c][r];
			}
		}
		return result;
	}

private:
	friend Derived;
	constexpr SIRMatrixBase() noexcept = default;
	constexpr SIRMatrixBase( const SIRMatrixBase& ) noexcept = default;
	constexpr SIRMatrixBase& operator=( const SIRMatrixBase& ) noexcept = default;
	~SIRMatrixBase() = default;

	constexpr Derived& self() noexcept
	{
		return static_cast<Derived&>( *this );
	}

	constexpr const Derived& self() const noexcept
	{
		return static_cast<const Derived&>( *this );
	}
};

// Generic owning matrix, with the same row-major indexing as named matrices.
template <uint32_t R, uint32_t C, typename T>
class SIRMatrixBase<void, R, C, T>
{
public:
	static_assert( R > 0 && C > 0, "matrix dimensions" );
	using component_type = T;
	static constexpr uint32_t Rows = R, Columns = C;
	T m[R][C]{};

	constexpr SIRMatrixBase() noexcept = default;

	constexpr explicit SIRMatrixBase( T nDiagonal ) noexcept
	{
		for ( uint32_t i = 0; i < R && i < C; ++i ) {
			m[i][i] = nDiagonal;
		}
	}

	constexpr T *operator[]( uint32_t i ) noexcept
	{
		return m[i];
	}

	constexpr const T *operator[]( uint32_t i ) const noexcept
	{
		return m[i];
	}

	constexpr T& operator()( uint32_t i, uint32_t j ) noexcept
	{
		return m[i][j];
	}

	constexpr const T& operator()( uint32_t i, uint32_t j ) const noexcept
	{
		return m[i][j];
	}

	constexpr SIRMatrixBase operator+( const SIRMatrixBase& rB ) const noexcept
	{
		SIRMatrixBase out;
		for ( uint32_t i = 0; i < R; ++i ) {
			for ( uint32_t j = 0; j < C; ++j ) {
				out[i][j] = wrappingAdd( m[i][j], rB[i][j] );
			}
		}
		return out;
	}

	constexpr SIRMatrixBase operator-( const SIRMatrixBase& rB ) const noexcept
	{
		SIRMatrixBase out;
		for ( uint32_t i = 0; i < R; ++i ) {
			for ( uint32_t j = 0; j < C; ++j ) {
				out[i][j] = wrappingSubtract( m[i][j], rB[i][j] );
			}
		}
		return out;
	}

	constexpr SIRMatrixBase operator+( void ) const noexcept
	{
		return *this;
	}

	constexpr SIRMatrixBase operator-( void ) const noexcept
	{
		if constexpr ( std::is_floating_point<T>::value ) {
			SIRMatrixBase out( 0 );
			auto& rKernels = SIRSIMD::getMathKernels();
			rKernels.mathUnaryFloat( &out[0][0], &m[0][0], R * C, SIRSIMDUnaryOp::Negate );
			return out;
		} else {
			SIRMatrixBase out( 0 );
			for ( uint32_t i = 0; i < R; ++i ) {
				for ( uint32_t j = 0; j < C; ++j ) {
					out[i][j] = wrappingSubtract( T( 0 ), m[i][j] );
				}
			}
			return out;
		}
	}

	constexpr SIRMatrixBase operator*( T nScale ) const noexcept
	{
		if constexpr ( std::is_floating_point<T>::value ) {
			SIRMatrixBase out( 0 );
			auto& rKernels = SIRSIMD::getMathKernels();
			rKernels.mathScalarFloat( &out[0][0], &m[0][0], nScale, R * C, SIRSIMDScalarOp::Multiply );
			return out;
		} else {
			SIRMatrixBase out;
			for ( uint32_t i = 0; i < R; ++i ) {
				for ( uint32_t j = 0; j < C; ++j ) {
					out[i][j] = wrappingMultiply( m[i][j], nScale );
				}
			}
			return out;
		}
	}

	constexpr SIRMatrixBase operator/( T nScale ) const noexcept
	{
		if constexpr ( std::is_floating_point<T>::value ) {
			SIRMatrixBase out( 0 );
			auto& rKernels = SIRSIMD::getMathKernels();
			rKernels.mathScalarFloat( &out[0][0], m, nScale, R * C, SIRSIMDScalarOp::Divide );
			return out;
		} else {
			SIRMatrixBase out;
			for ( uint32_t i = 0; i < R; ++i ) {
				for ( uint32_t j = 0; j < C; ++j ) {
					out[i][j] = wrappingDivide( m[i][j], nScale );
				}
			}
			return out;
		}
	}

	constexpr SIRMatrixBase& operator+=( const SIRMatrixBase& rB ) noexcept
	{
		for ( uint32_t i = 0; i < R; ++i ) {
			for ( uint32_t j = 0; j < C; ++j ) {
				m[i][j] = wrappingAdd( m[i][j], rB[i][j] );
			}
		}
		return *this;
	}

	constexpr SIRMatrixBase& operator-=( const SIRMatrixBase& rB ) noexcept
	{
		for ( uint32_t i = 0; i < R; ++i ) {
			for ( uint32_t j = 0; j < C; ++j ) {
				m[i][j] = wrappingSubtract( m[i][j], rB[i][j] );
			}
		}
		return *this;
	}

	constexpr SIRMatrixBase& operator*=( T nScale ) noexcept
	{
		for ( uint32_t i = 0; i < R; ++i ) {
			for ( uint32_t j = 0; j < C; ++j ) {
				m[i][j] = wrappingMultiply( m[i][j], nScale );
			}
		}
		return *this;
	}

	constexpr SIRMatrixBase& operator/=( T nScale ) noexcept
	{
		for ( uint32_t i = 0; i < R; ++i ) {
			for ( uint32_t j = 0; j < C; ++j ) {
				m[i][j] = wrappingDivide( m[i][j], nScale );
			}
		}
		return *this;
	}

	constexpr bool operator==( const SIRMatrixBase& rB ) const noexcept
	{
		if constexpr ( std::is_floating_point<T>::value ) {
			auto& rKernels = SIRSIMD::getMathKernels();
			return rKernels.mathEqualFloat( &m[0][0], &rB.m[0][0], R * C );
		} else {
			for ( uint32_t i = 0; i < R; ++i ) {
				for ( uint32_t j = 0; j < C; ++j ) {
					if ( m[i][j] != rB.m[i][j] ) {
						return false;
					}
				}
			}
			return true;
		}
	}

	constexpr bool operator!=( const SIRMatrixBase& rB ) const noexcept
	{
		return !( *this == rB );
	}

	constexpr SIRMatrixBase<void, C, R, T> transposed() const noexcept
	{
		SIRMatrixBase<void, C, R, T> out;
		for ( uint32_t i = 0; i < R; ++i ) {
			for ( uint32_t j = 0; j < C; ++j ) {
				out[j][i] = m[i][j];
			}
		}
		return out;
	}

	template <uint32_t K>
	constexpr SIRMatrixBase<void, R, K, T> operator*( const SIRMatrixBase<void, C, K, T>& rB ) const noexcept
	{
		SIRMatrixBase<void, R, K, T> out;
		for ( uint32_t i = 0; i < R; ++i ) {
			for ( uint32_t j = 0; j < K; ++j ) {
				for ( uint32_t k = 0; k < C; ++k ) {
					out[i][j] = wrappingAdd( out[i][j], wrappingMultiply( m[i][k], rB[k][j] ) );
				}
			}
		}
		return out;
	}
};

template <uint32_t R, uint32_t C, typename T>
constexpr SIRMatrixBase<void, R, C, T> operator*( T nScale, const SIRMatrixBase<void, R, C, T>& rM ) noexcept
{
	return rM * nScale;
}

#endif // __SIR_MATRIX_BASE_H__
