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

#include <Core/Base/SIRSpan.h>

// Borrowed byte range. The length is bounded by the engine's string capacity.
// Null plus zero denotes an empty, unassigned view.
struct SIRStringView
{
	SIRSpan<const char, uint32_t> bytes{};

	constexpr SIRStringView( void ) noexcept = default;
	constexpr SIRStringView( const SIRStringView& rOther ) noexcept = default;
	constexpr SIRStringView( SIRStringView&& rOther ) noexcept = default;
	constexpr SIRStringView& operator=( const SIRStringView& rOther ) noexcept = default;
	constexpr SIRStringView& operator=( SIRStringView&& rOther ) noexcept = default;
	~SIRStringView( void ) noexcept = default;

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

	// STL-compatible aliases retain the same borrowed storage and length.
	using value_type = char;
	using size_type = uint32_t;
	using const_iterator = const char *;
	using iterator = const_iterator;

	constexpr const char *data( void ) const noexcept
	{
		return getData();
	}

	constexpr size_type size( void ) const noexcept
	{
		return getSize();
	}

	constexpr bool empty( void ) const noexcept
	{
		return isEmpty();
	}

	constexpr const_iterator begin( void ) const noexcept
	{
		return bytes.begin();
	}

	constexpr const_iterator end( void ) const noexcept
	{
		return bytes.end();
	}

	constexpr const_iterator cbegin( void ) const noexcept
	{
		return begin();
	}

	constexpr const_iterator cend( void ) const noexcept
	{
		return end();
	}

	constexpr char operator[]( size_type iByte ) const
	{
		SIR_ASSERT( iByte < size() && data() != nullptr && "SIRStringView: index out of range" );
		return data()[iByte];
	}

	constexpr char at( size_t nOffset ) const
	{
		SIR_CHECK( nOffset < size() && data() != nullptr && "SIRStringView::at: index out of range" );
		return data()[nOffset];
	}

	[[nodiscard]] constexpr bool try_at( size_type iByte, const char *& rpByte ) const noexcept
	{
		rpByte = iByte < size() && data() != nullptr ? data() + iByte : nullptr;
		return rpByte != nullptr;
	}

	[[nodiscard]] constexpr size_type length( void ) const noexcept
	{
		return size();
	}

	[[nodiscard]] constexpr bool try_substr( uint32_t iOffset, uint32_t nCount, SIRStringView& rOutput ) const noexcept
	{
		if ( iOffset > size() || ( data() == nullptr && size() != 0 ) ) {
			return false;
		}
		rOutput = substr( iOffset, nCount );
		return true;
	}

	constexpr SIRStringView substr( uint32_t nOffset, uint32_t nCount = UINT32_MAX ) const noexcept
	{
		if ( bytes.data() == nullptr ) {
			return {};
		}
		return SIRStringView( bytes.subspan( nOffset, nCount ) );
	}

	bool equals( SIRStringView other ) const noexcept;

	bool starts_with( SIRStringView prefix ) const noexcept
	{
		return prefix.size() <= size() && substr( 0, prefix.size() ).equals( prefix );
	}

	bool ends_with( SIRStringView suffix ) const noexcept
	{
		return suffix.size() <= size() && substr( size() - suffix.size() ).equals( suffix );
	}

	bool contains( SIRStringView other ) const noexcept;
	bool contains( char nByte ) const noexcept;
};

#endif // __SIR_STRING_VIEW_H__
