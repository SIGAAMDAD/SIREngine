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

#ifndef __SIR_VEC3_H__
#define __SIR_VEC3_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Math/Vectors/SIRVecBase.h>

struct SIRVec3 : SIRVecBase<float, 3, SIRVec3>
{
	using Base = SIRVecBase<float, 3, SIRVec3>;
	using Base::Base;

	constexpr SIRVec3() noexcept = default;
	constexpr SIRVec3( const SIRVec3& ) noexcept = default;
	SIRVec3& operator=( const SIRVec3& ) noexcept = default;
	~SIRVec3() noexcept = default;
};

static_assert( sizeof( SIRVec3 ) == sizeof( float ) * 3, "SIRVec3 must remain tightly packed." );
static_assert( std::is_standard_layout<SIRVec3>::value, "SIRVec3 must preserve standard layout." );

#endif // __SIR_VEC3_H__
