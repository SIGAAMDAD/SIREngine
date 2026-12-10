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

#ifndef __SIR_STRING_VIEW_H__
#define __SIR_STRING_VIEW_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Views/SIRSpan.h>

// Borrowed byte range. The length is bounded by the engine's string capacity.
// Null plus zero denotes an empty, unassigned view.
struct SIRStringView
{
	SIRSpan<const char, uint32_t> bytes{};

	constexpr SIRStringView( void ) noexcept = default;

	constexpr SIRStringView( const char *pData, uint32_t nLength ) noexcept
		: bytes( pData, nLength )
	{
	}

	constexpr explicit SIRStringView( SIRSpan<const char, uint32_t> rBytes ) noexcept
		: bytes( rBytes )
	{
	}

	template <size_t N>
	constexpr SIRStringView( const char ( &rText )[N] ) noexcept
		: bytes( rText, static_cast<uint32_t>( N - 1 ) )
	{
		static_assert( N - 1 <= UINT32_MAX, "String literal exceeds view capacity" );
	}

	static SIRStringView fromBytes( const uint8_t *pData, uint32_t nLength ) noexcept
	{
		return { reinterpret_cast<const char *>( pData ), nLength };
	}

	static constexpr SIRStringView fromCString( const char *pText, uint32_t nLimit = UINT32_MAX ) noexcept
	{
		if ( pText == nullptr ) {
			return {};
		}
		uint32_t nLength = 0;
		while ( nLength < nLimit && pText[nLength] != '\0' ) {
			++nLength;
		}
		return { pText, nLength };
	}

	constexpr const char *getData( void ) const noexcept
	{
		return bytes.data();
	}

	constexpr uint32_t getSize( void ) const noexcept
	{
		return bytes.size();
	}

	constexpr bool isEmpty( void ) const noexcept
	{
		return bytes.empty();
	}

	constexpr char at( size_t nOffset ) const noexcept
	{
		return bytes.data()[nOffset];
	}

	constexpr SIRStringView substr( uint32_t nOffset, uint32_t nCount = UINT32_MAX ) const noexcept
	{
		if ( bytes.data() == nullptr ) {
			return {};
		}
		return SIRStringView( bytes.subspan( nOffset, nCount ) );
	}

	bool equals( SIRStringView other ) const noexcept;
	bool contains( SIRStringView other ) const noexcept;
	bool contains( char nByte ) const noexcept;
};

#endif // __SIR_STRING_VIEW_H__
