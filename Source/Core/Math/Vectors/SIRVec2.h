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

#ifndef __SIR_VEC2_H__
#define __SIR_VEC2_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Math/Vectors/SIRVecBase.h>

struct SIRVec2 : SIRVecBase<float, 2, SIRVec2>
{
	using Base = SIRVecBase<float, 2, SIRVec2>;
	using Base::Base;

	constexpr SIRVec2() noexcept = default;
	constexpr SIRVec2( const SIRVec2& ) noexcept = default;
	SIRVec2& operator=( const SIRVec2& ) noexcept = default;
	~SIRVec2() noexcept = default;
};

static_assert( sizeof( SIRVec2 ) == sizeof( float ) * 2, "SIRVec2 must remain tightly packed." );
static_assert( std::is_standard_layout<SIRVec2>::value, "SIRVec2 must preserve standard layout." );

#endif // __SIR_VEC2_H__
