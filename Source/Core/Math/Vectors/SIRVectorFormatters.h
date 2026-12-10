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

#ifndef __SIR_VECTOR_FORMATTERS_H__
#define __SIR_VECTOR_FORMATTERS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <fmt/format.h>
#include <Core/Math/Vectors/SIRVec2.h>
#include <Core/Math/Vectors/SIRVec3.h>
#include <Core/Math/Vectors/SIRVec4.h>

template <>
struct fmt::formatter<SIRVec2>
{
	constexpr fmt::format_parse_context::iterator parse( fmt::format_parse_context& context )
	{
		return context.begin();
	}

	template <typename Context>
	typename Context::iterator format( const SIRVec2& value, Context& context ) const
	{
		return fmt::format_to( context.out(), FMT_STRING( "({}, {})" ), value.x, value.y );
	}
};

template <>
struct fmt::formatter<SIRVec3>
{
	constexpr fmt::format_parse_context::iterator parse( fmt::format_parse_context& context )
	{
		return context.begin();
	}

	template <typename Context>
	typename Context::iterator format( const SIRVec3& value, Context& context ) const
	{
		return fmt::format_to( context.out(), FMT_STRING( "({}, {}, {})" ), value.x, value.y, value.z );
	}
};

template <>
struct fmt::formatter<SIRVec4>
{
	constexpr fmt::format_parse_context::iterator parse( fmt::format_parse_context& context )
	{
		return context.begin();
	}

	template <typename Context>
	typename Context::iterator format( const SIRVec4& value, Context& context ) const
	{
		return fmt::format_to( context.out(), FMT_STRING( "({}, {}, {}, {})" ), value.x, value.y, value.z, value.w );
	}
};
#endif // __SIR_VECTOR_FORMATTERS_H__
