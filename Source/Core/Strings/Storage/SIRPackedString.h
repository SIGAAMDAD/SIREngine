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

#ifndef __SIR_PACKEDSTRING_H__
#define __SIR_PACKEDSTRING_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRIndexViewOps.h>
#include <Core/Strings/SIRString.h>
#include <Core/Strings/Storage/SIRStringWordCodec.h>

// The first publication chooses canonical storage. A later matching owner
// reuses that same entry, even when it was originally published as raw text.
template <typename TWord>
class SIRPackedString final : public SIRString
{
	static_assert( std::is_integral<TWord>::value && std::is_unsigned<TWord>::value, "Unsigned word required" );
	static_assert( sizeof( TWord ) == 2 || sizeof( TWord ) == 4 || sizeof( TWord ) == 8, "Use 16, 32 or 64 bit words" );
	static constexpr uint32_t CAPACITY = ( sizeof( TWord ) * 8 - 4 ) / 6;
public:
	SIRPackedString( const SIRPackedString& rOther ) = default;
	SIRPackedString( SIRPackedString&& rOther ) noexcept = default;
	SIRPackedString& operator=( const SIRPackedString& rOther ) = default;
	SIRPackedString& operator=( SIRPackedString&& rOther ) noexcept = default;
	~SIRPackedString( void ) noexcept = default;

	static bool try_clone_construct( SIRPackedString *pDestination, const SIRPackedString& rSource ) noexcept
	{
		return tryCloneOwner( pDestination, rSource );
	}

	explicit SIRPackedString( void ) noexcept;
	explicit SIRPackedString( SIRStringPool& rPool ) noexcept;
	using SIRString::operator=;
	TWord getPacked( void ) const noexcept;
	bool tryConcat( const SIRPackedString& rOther ) noexcept { return tryAppend( rOther ); }
	bool tryTruncate( uint32_t nLength ) noexcept { return nLength <= size() && tryErase( nLength ); }
	bool try_concat( const SIRPackedString& rOther ) noexcept { return tryConcat( rOther ); }
	bool try_truncate( uint32_t nLength ) noexcept { return tryTruncate( nLength ); }
};

template <typename TWord>
SIRPackedString<TWord>::SIRPackedString( void ) noexcept
	: SIRString( CAPACITY, getDefaultAllocator(), SIRStringEncoding::Packed64, sizeof( TWord ) * 8 )
{
}

template <typename TWord>
SIRPackedString<TWord>::SIRPackedString( SIRStringPool& rPool ) noexcept
	: SIRPackedString()
{
	SIR_CHECK( tryBindPool( rPool ) );
}

template <typename TWord>
TWord SIRPackedString<TWord>::getPacked( void ) const noexcept
{
	uint64_t nWord = 0;
	SIR_CHECK( SIRStringWordCodec::tryEncode( getView(), SIRStringEncoding::Packed64, sizeof( TWord ) * 8, nWord ) );
	return static_cast<TWord>( nWord );
}

template <typename TWord, auto nRadixValue = 36>
class SIRRadixString final : public SIRString
{
	static constexpr uint32_t RADIX = SIRTemplateExtent<nRadixValue>::template as<uint32_t>();
	static_assert( std::is_integral<TWord>::value && std::is_unsigned<TWord>::value, "Unsigned word required" );
	static_assert( sizeof( TWord ) == 2 || sizeof( TWord ) == 4 || sizeof( TWord ) == 8, "Use 16, 32 or 64 bit words" );
	static_assert( RADIX == 36 || RADIX == 64, "Unsupported alphabet" );
	static constexpr SIRStringEncoding ENCODING = RADIX == 36 ? SIRStringEncoding::Radix36 : SIRStringEncoding::Radix64;
	static constexpr uint32_t maxEncodedLength( void ) noexcept
	{
		uint64_t nWord = std::numeric_limits<TWord>::max();
		uint32_t nLength = 0;
		while ( nWord != 0 ) {
			nWord = ( nWord - 1 ) / RADIX;
			++nLength;
		}
		return nLength;
	}
public:
	SIRRadixString( const SIRRadixString& rOther ) = default;
	SIRRadixString( SIRRadixString&& rOther ) noexcept = default;
	SIRRadixString& operator=( const SIRRadixString& rOther ) = default;
	SIRRadixString& operator=( SIRRadixString&& rOther ) noexcept = default;
	~SIRRadixString( void ) noexcept = default;

	static bool try_clone_construct( SIRRadixString *pDestination, const SIRRadixString& rSource ) noexcept
	{
		return tryCloneOwner( pDestination, rSource );
	}

	using SIRString::operator=;
	explicit SIRRadixString( void ) noexcept;
	explicit SIRRadixString( SIRStringPool& rPool ) noexcept;
	TWord getPacked( void ) const noexcept;
};

template <typename TWord, auto nRadixValue>
SIRRadixString<TWord, nRadixValue>::SIRRadixString( void ) noexcept
	: SIRString( maxEncodedLength(), getDefaultAllocator(), ENCODING, sizeof( TWord ) * 8 )
{
}

template <typename TWord, auto nRadixValue>
SIRRadixString<TWord, nRadixValue>::SIRRadixString( SIRStringPool& rPool ) noexcept
	: SIRRadixString()
{
	SIR_CHECK( tryBindPool( rPool ) );
}

template <typename TWord, auto nRadixValue>
TWord SIRRadixString<TWord, nRadixValue>::getPacked( void ) const noexcept
{
	uint64_t nWord = 0;
	SIR_CHECK( SIRStringWordCodec::tryEncode( getView(), ENCODING, sizeof( TWord ) * 8, nWord ) );
	return static_cast<TWord>( nWord );
}

#endif // __SIR_PACKEDSTRING_H__
