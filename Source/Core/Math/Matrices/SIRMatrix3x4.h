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

#ifndef __SIR_MATRIX3X4_H__
#define __SIR_MATRIX3X4_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <stdint.h>

struct SIRMatrix3x4
{
 using component_type=float;
 static constexpr uint32_t Rows=3,Columns=4;
 float m[3][4]{};
 constexpr SIRMatrix3x4() noexcept = default;
 constexpr explicit SIRMatrix3x4(float d) noexcept { for(uint32_t i=0;i<3;++i) { m[i][i]=d; } }
 constexpr float* operator[](uint32_t i) noexcept { return m[i]; }
 constexpr const float* operator[](uint32_t i) const noexcept { return m[i]; }
 constexpr float& operator()(uint32_t i,uint32_t j) noexcept { return m[i][j]; }
 constexpr const float& operator()(uint32_t i,uint32_t j) const noexcept { return m[i][j]; }

	// Unary plus.
	constexpr SIRMatrix3x4 operator+( void ) const noexcept { return *this; }

	// Unary minus (negation).
	constexpr SIRMatrix3x4 operator-( void ) const noexcept { SIRMatrix3x4 o;for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { o.m[i][j]=-m[i][j]; } } return o; }

 constexpr SIRMatrix3x4 operator+(const SIRMatrix3x4& b) const noexcept { SIRMatrix3x4 o;for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { o.m[i][j]=m[i][j]+b.m[i][j]; } } return o; }
 constexpr SIRMatrix3x4 operator-(const SIRMatrix3x4& b) const noexcept { SIRMatrix3x4 o;for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { o.m[i][j]=m[i][j]-b.m[i][j]; } } return o; }
 constexpr SIRMatrix3x4 operator*(float b) const noexcept { SIRMatrix3x4 o;for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { o.m[i][j]=m[i][j]*b; } } return o; }
 constexpr SIRMatrix3x4 operator/(float b) const noexcept { SIRMatrix3x4 o;for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { o.m[i][j]=m[i][j]/b; } } return o; }

	constexpr SIRMatrix3x4& operator+=(const SIRMatrix3x4& b) noexcept { for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { m[i][j]+=b.m[i][j]; } } return *this; }
	constexpr SIRMatrix3x4& operator-=(const SIRMatrix3x4& b) noexcept { for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { m[i][j]-=b.m[i][j]; } } return *this; }
	constexpr SIRMatrix3x4& operator*=(float b) noexcept { for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { m[i][j]*=b; } } return *this; }
	constexpr SIRMatrix3x4& operator/=(float b) noexcept { for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { m[i][j]/=b; } } return *this; }

	constexpr bool operator==(const SIRMatrix3x4& b) const noexcept { for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { if(m[i][j]!=b.m[i][j]) { return false; } } } return true; }
	constexpr bool operator!=(const SIRMatrix3x4& b) const noexcept { return !(*this==b); }
};
static_assert(sizeof(SIRMatrix3x4)==48,"rectangular layout");

constexpr SIRMatrix3x4 operator*( float s, const SIRMatrix3x4& m ) noexcept
{
	return m * s;
}

#endif
