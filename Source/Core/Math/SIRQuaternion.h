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

#ifndef __SIR_QUATERNION_H__
#define __SIR_QUATERNION_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/Vectors/SIRVectorMath.h>
#include <Core/Math/SIRInterpolation.h>

template <typename T>
struct SIRQuatBase
{
	using component_type = T;
	static constexpr size_t Dimensions = 4;
	T x = 0, y = 0, z = 0, w = 1;
	constexpr SIRQuatBase() noexcept = default;

	constexpr SIRQuatBase( T a, T b, T c, T d ) noexcept
		: x( a ),
		  y( b ),
		  z( c ),
		  w( d )
	{
	}

	constexpr explicit SIRQuatBase( T a ) noexcept
		: x( a ),
		  y( a ),
		  z( a ),
		  w( a )
	{
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return 4;
	}

	constexpr T& operator[]( uint32_t i ) noexcept
	{
		return i == 0 ? x : i == 1 ? y : i == 2 ? z : w;
	}

	constexpr const T& operator[]( uint32_t i ) const noexcept
	{
		return i == 0 ? x : i == 1 ? y : i == 2 ? z : w;
	}

	constexpr SIRQuatBase operator+( const SIRQuatBase& b ) const noexcept
	{
		return { x + b.x, y + b.y, z + b.z, w + b.w };
	}

	constexpr SIRQuatBase operator-( const SIRQuatBase& b ) const noexcept
	{
		return { x - b.x, y - b.y, z - b.z, w - b.w };
	}

	constexpr SIRQuatBase operator-( void ) const noexcept
	{
		return { -x, -y, -z, -w };
	}

	constexpr SIRQuatBase operator*( T s ) const noexcept
	{
		return { x * s, y * s, z * s, w * s };
	}

	constexpr SIRQuatBase operator/( T s ) const noexcept
	{
		return { x / s, y / s, z / s, w / s };
	}

	constexpr SIRQuatBase operator*( const SIRQuatBase& b ) const noexcept
	{
		return { w * b.x + x * b.w + y * b.z - z * b.y,
			w * b.y - x * b.z + y * b.w + z * b.x,
			w * b.z + x * b.y - y * b.x + z * b.w,
			w * b.w - x * b.x - y * b.y - z * b.z };
	}

	constexpr bool operator==( const SIRQuatBase& b ) const noexcept
	{
		return x == b.x && y == b.y && z == b.z && w == b.w;
	}

	constexpr bool operator!=( const SIRQuatBase& b ) const noexcept
	{
		return !( *this == b );
	}
};

using SIRQuaternion = SIRQuatBase<float>;
using SIRQuaterniond = SIRQuatBase<double>;
static_assert( sizeof( SIRQuaternion ) == 16, "quaternion layout" );

constexpr SIRQuaternion sirConjugate( const SIRQuaternion& q ) noexcept
{
	return { -q.x, -q.y, -q.z, q.w };
}

SIR_FORCEINLINE bool sirTryInverse( const SIRQuaternion& q, SIRQuaternion& out ) noexcept
{
	const double n = double( q.x ) * q.x + double( q.y ) * q.y + double( q.z ) * q.z + double( q.w ) * q.w;
	if ( !( n > 0 ) || !std::isfinite( n ) ) {
		return false;
	}
	const SIRQuaternion r( float( -q.x / n ), float( -q.y / n ), float( -q.z / n ), float( q.w / n ) );
	if ( !sirAll( sirIsFinite( r ), 4 ) ) {
		return false;
	}
	out = r;
	return true;
}

SIR_FORCEINLINE SIRQuaternion sirInverse( const SIRQuaternion& q ) noexcept
{
	SIRQuaternion r;
	if ( !sirTryInverse( q, r ) ) {
		return SIRQuaternion( std::numeric_limits<float>::quiet_NaN() );
	}
	return r;
}

SIR_FORCEINLINE SIRQuaternion sirQuaternionFromAxisAngle( const SIRVec3& axis, float angle ) noexcept
{
	SIRVec3 n;
	if ( !sirTryNormalize( axis, n ) ) {
		return {};
	}
	const float s = std::sin( angle * 0.5f );
	return { n.x * s, n.y * s, n.z * s, std::cos( angle * 0.5f ) };
}

SIR_FORCEINLINE SIRQuaternion sirQuaternionFromEuler( const SIRVec3& v ) noexcept
{
	return sirQuaternionFromAxisAngle( SIRVec3( 0, 0, 1 ), v.z ) * sirQuaternionFromAxisAngle( SIRVec3( 0, 1, 0 ), v.y ) *
		   sirQuaternionFromAxisAngle( SIRVec3( 1, 0, 0 ), v.x );
}

SIR_FORCEINLINE SIRVec3 sirRotate( const SIRQuaternion& q, const SIRVec3& v ) noexcept
{
	const SIRVec3 u( q.x, q.y, q.z );
	const SIRVec3 t = sirCross( u, v ) * 2.0f;
	return v + t * q.w + sirCross( u, t );
}

SIR_FORCEINLINE SIRVec3 sirInverseRotate( const SIRQuaternion& q, const SIRVec3& v ) noexcept
{
	return sirRotate( sirConjugate( q ), v );
}

SIR_FORCEINLINE void sirQuaternionToAxisAngle( const SIRQuaternion& q, SIRVec3& axis, float& angle ) noexcept
{
	const SIRQuaternion n = sirNormalize( q );
	const float len = sirLength( SIRVec3( n.x, n.y, n.z ) );
	angle = 2 * std::atan2( len, n.w );
	axis = len > 0 ? SIRVec3( n.x, n.y, n.z ) / len : SIRVec3( 1, 0, 0 );
}

SIR_FORCEINLINE SIRQuaternion sirQuaternionExp( const SIRQuaternion& q ) noexcept
{
	const float a = sirLength( SIRVec3( q.x, q.y, q.z ) );
	const float e = std::exp( q.w );
	const float s = a == 0 ? e : e * std::sin( a ) / a;
	return { q.x * s, q.y * s, q.z * s, e * std::cos( a ) };
}

SIR_FORCEINLINE SIRQuaternion sirQuaternionLog( const SIRQuaternion& q ) noexcept
{
	const float a = sirLength( SIRVec3( q.x, q.y, q.z ) );
	const float n = sirLength( q );
	if ( a == 0 ) {
		return { q.w < 0 ? SIR_PI : 0, 0, 0, std::log( n ) };
	}
	const float s = std::atan2( a, q.w ) / a;
	return { q.x * s, q.y * s, q.z * s, std::log( n ) };
}

SIR_FORCEINLINE SIRQuaternion sirQuaternionLerp( const SIRQuaternion& a, const SIRQuaternion& b, float t ) noexcept
{
	return a + ( b - a ) * t;
}

SIR_FORCEINLINE SIRQuaternion sirNlerp( const SIRQuaternion& a, const SIRQuaternion& b, float t ) noexcept
{
	return sirNormalize( sirQuaternionLerp( a, sirDot( a, b ) < 0 ? -b : b, t ) );
}

SIR_FORCEINLINE SIRQuaternion sirSlerp( const SIRQuaternion& a, const SIRQuaternion& b, float t ) noexcept
{
	const float d = sirDot( a, b );
	const SIRQuaternion c = d < 0 ? -b : b;
	const float cosTheta = sirClamp( std::fabs( d ), 0.0f, 1.0f );
	if ( cosTheta > 0.9995f ) {
		return sirNlerp( a, c, t );
	}
	const float theta = std::acos( cosTheta );
	return ( a * std::sin( ( 1 - t ) * theta ) + c * std::sin( t * theta ) ) / std::sin( theta );
}

SIR_FORCEINLINE SIRQuaternion sirSquadControl( const SIRQuaternion& prev, const SIRQuaternion& q, const SIRQuaternion& next ) noexcept
{
	const SIRQuaternion inv = sirConjugate( q );
	const SIRQuaternion a = sirDot( prev, q ) < 0 ? -prev : prev;
	const SIRQuaternion b = sirDot( next, q ) < 0 ? -next : next;
	return q * sirQuaternionExp( ( sirQuaternionLog( inv * a ) + sirQuaternionLog( inv * b ) ) * -0.25f );
}

SIR_FORCEINLINE SIRQuaternion sirSquad( const SIRQuaternion& a, const SIRQuaternion& b, const SIRQuaternion& u, const SIRQuaternion& v, float t ) noexcept
{
	return sirSlerp( sirSlerp( a, b, t ), sirSlerp( u, v, t ), 2 * t * ( 1 - t ) );
}

SIR_FORCEINLINE SIRQuaternion sirQuaternionBarycentric( const SIRQuaternion& a, const SIRQuaternion& b, const SIRQuaternion& c, float u, float v ) noexcept
{
	const float t = u + v;
	return t == 0 ? a : sirSlerp( sirSlerp( a, b, t ), sirSlerp( a, c, t ), v / t );
}

SIR_FORCEINLINE bool sirRotationEquivalent( const SIRQuaternion& a, const SIRQuaternion& b, float eps ) noexcept
{
	return std::fabs( std::fabs( sirDot( a, b ) ) - 1 ) <= eps;
}

SIR_FORCEINLINE bool sirIsIdentity( const SIRQuaternion& q ) noexcept
{
	return q == SIRQuaternion{};
}

#endif
