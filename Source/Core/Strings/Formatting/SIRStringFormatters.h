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

#ifndef __SIR_STRINGFORMATTERS_H__
#define __SIR_STRINGFORMATTERS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <fmt/format.h>
#include <Core/Base/SIRStringView.h>
#include <Core/Strings/SIRFixedString.h>
#include <Core/Strings/SIRString.h>

template <>
struct fmt::formatter<SIRStringView> : fmt::formatter<fmt::string_view>
{
	template <typename Context>
	typename Context::iterator format( SIRStringView value, Context& context ) const
	{
		return fmt::formatter<fmt::string_view>::format( fmt::string_view( value.isEmpty() ? "" : value.getData(), value.getSize() ), context );
	}
};

template <>
struct fmt::formatter<SIRString> : fmt::formatter<SIRStringView>
{
	template <typename Context>
	typename Context::iterator format( const SIRString& value, Context& context ) const
	{
		return fmt::formatter<SIRStringView>::format( value.getView(), context );
	}
};

template <auto N>
struct fmt::formatter<SIRFixedString<N>> : fmt::formatter<SIRStringView>
{
	template <typename Context>
	typename Context::iterator format( const SIRFixedString<N>& value, Context& context ) const
	{
		return fmt::formatter<SIRStringView>::format( value.getView(), context );
	}
};
#endif // __SIR_STRINGFORMATTERS_H__
