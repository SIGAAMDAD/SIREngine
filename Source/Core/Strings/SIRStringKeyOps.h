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

#ifndef __SIR_STRING_KEY_OPS_H__
#define __SIR_STRING_KEY_OPS_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Strings/SIRStringOps.h>
#include <Core/Hashing/SIRHashOps.h>
#include <string>

class SIRStringKeyOps final
{
public:
	static SIRStringView view( SIRStringView text ) noexcept { return text; }
	static SIRStringView view( const char *pszText ) noexcept { return SIRStringView::fromCString( pszText ); }
	static SIRStringView view( std::string_view text ) noexcept { return SIRStringView( text ); }
	template <typename TTraits, typename TAllocator>
	static SIRStringView view( const std::basic_string<char, TTraits, TAllocator>& text ) noexcept
	{
		SIR_CHECK( text.size() <= UINT32_MAX );
		return SIRStringView( text.data(), static_cast<uint32_t>( text.size() ) );
	}
	template <typename TString>
	static SIRStringView view( const TString& text ) noexcept { return text.getView(); }
	template <size_t N>
	static SIRStringView view( const char ( &szText )[N] ) noexcept { return SIRStringView::fromCString( szText, static_cast<uint32_t>( N ) ); }
};

struct SIRStringLess
{
	using is_transparent = void;
	template <typename TLeft, typename TRight>
	bool operator()( const TLeft& left, const TRight& right ) const noexcept
	{
		return SIRStringOps::compareInline( SIRStringKeyOps::view( left ), SIRStringKeyOps::view( right ) ) < 0;
	}
};
struct SIRStringEqual
{
	using is_transparent = void;
	template <typename TLeft, typename TRight>
	bool operator()( const TLeft& left, const TRight& right ) const noexcept
	{
		return SIRStringKeyOps::view( left ).equals( SIRStringKeyOps::view( right ) );
	}
};
struct SIRStringHash
{
	using is_transparent = void;
	template <typename TText>
	size_t operator()( const TText& text ) const noexcept
	{
		const SIRStringView bytes = SIRStringKeyOps::view( text );
		return static_cast<size_t>( SIRHashOps::fnv64( bytes.data(), bytes.size() ) );
	}
};
#endif // __SIR_STRING_KEY_OPS_H__
