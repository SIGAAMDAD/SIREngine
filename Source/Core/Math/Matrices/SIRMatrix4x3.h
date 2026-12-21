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

#ifndef __SIR_MATRIX4X3_H__
#define __SIR_MATRIX4X3_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <stdint.h>

struct SIRMatrix4x3
{
 using component_type=float;
 static constexpr uint32_t Rows=4,Columns=3;
 float m[4][3]{};
 constexpr SIRMatrix4x3() noexcept = default;
 constexpr explicit SIRMatrix4x3(float d) noexcept { for(uint32_t i=0;i<3;++i) { m[i][i]=d; } }
 constexpr float* operator[](uint32_t i) noexcept { return m[i]; }
 constexpr const float* operator[](uint32_t i) const noexcept { return m[i]; }
 constexpr float& operator()(uint32_t i,uint32_t j) noexcept { return m[i][j]; }
 constexpr const float& operator()(uint32_t i,uint32_t j) const noexcept { return m[i][j]; }

	// Unary plus.
	constexpr SIRMatrix4x3 operator+( void ) const noexcept { return *this; }

	// Unary minus (negation).
	constexpr SIRMatrix4x3 operator-( void ) const noexcept { SIRMatrix4x3 o;for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { o.m[i][j]=-m[i][j]; } } return o; }

 constexpr SIRMatrix4x3 operator+(const SIRMatrix4x3& b) const noexcept { SIRMatrix4x3 o;for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { o.m[i][j]=m[i][j]+b.m[i][j]; } } return o; }
 constexpr SIRMatrix4x3 operator-(const SIRMatrix4x3& b) const noexcept { SIRMatrix4x3 o;for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { o.m[i][j]=m[i][j]-b.m[i][j]; } } return o; }
 constexpr SIRMatrix4x3 operator*(float b) const noexcept { SIRMatrix4x3 o;for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { o.m[i][j]=m[i][j]*b; } } return o; }
 constexpr SIRMatrix4x3 operator/(float b) const noexcept { SIRMatrix4x3 o;for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { o.m[i][j]=m[i][j]/b; } } return o; }

	constexpr SIRMatrix4x3& operator+=(const SIRMatrix4x3& b) noexcept { for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { m[i][j]+=b.m[i][j]; } } return *this; }
	constexpr SIRMatrix4x3& operator-=(const SIRMatrix4x3& b) noexcept { for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { m[i][j]-=b.m[i][j]; } } return *this; }
	constexpr SIRMatrix4x3& operator*=(float b) noexcept { for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { m[i][j]*=b; } } return *this; }
	constexpr SIRMatrix4x3& operator/=(float b) noexcept { for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { m[i][j]/=b; } } return *this; }

	constexpr bool operator==(const SIRMatrix4x3& b) const noexcept { for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { if(m[i][j]!=b.m[i][j]) { return false; } } } return true; }
	constexpr bool operator!=(const SIRMatrix4x3& b) const noexcept { return !(*this==b); }
};
static_assert(sizeof(SIRMatrix4x3)==48,"rectangular layout");

constexpr SIRMatrix4x3 operator*( float s, const SIRMatrix4x3& m ) noexcept
{
	return m * s;
}

#endif
