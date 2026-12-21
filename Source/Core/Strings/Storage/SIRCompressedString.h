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

#ifndef __SIR_COMPRESSEDSTRING_H__
#define __SIR_COMPRESSEDSTRING_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRString.h>

// Fixed static dictionary: up to 255 symbols of 1-8 bytes. Code 255 escapes a
// literal byte. This is an engine-local format inspired by FSST, not FSST wire format.
// Dictionary initialization is exclusive; it must remain immutable while encoded data lives.
class SIRStringDictionary final
{
public:
	explicit SIRStringDictionary( void ) noexcept = default;
	explicit SIRStringDictionary( const SIRStringDictionary& ) = delete;
	explicit SIRStringDictionary( SIRStringDictionary&& ) = delete;
	~SIRStringDictionary() noexcept;
	[[nodiscard]] bool tryRetain( void ) const noexcept;
	void release( void ) const noexcept;

	SIRStringDictionary& operator=( const SIRStringDictionary& ) = delete;
	SIRStringDictionary& operator=( SIRStringDictionary&& ) = delete;

	[[nodiscard]] bool tryInitialize( const SIRStringView *pSymbols, uint32_t nCount ) noexcept;
	[[nodiscard]] uint32_t getMatch( SIRStringView input ) const noexcept;
	[[nodiscard]] uint32_t getOptimalMatch( SIRStringView input, const uint32_t *pCosts ) const noexcept;
	[[nodiscard]] SIRStringView getSymbol( uint32_t iCode ) const noexcept;


	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] bool try_initialize( const SIRStringView *pSymbols, uint32_t nCount ) noexcept
	{
		return tryInitialize( pSymbols, nCount );
	}

private:
	static constexpr uint32_t MAX_SYMBOLS = 255;
	char m_szSymbols[MAX_SYMBOLS][8]{};
	uint8_t m_nLengths[MAX_SYMBOLS]{};
	uint16_t m_iHeads[256]{};
	uint16_t m_iNext[MAX_SYMBOLS]{};
	uint32_t m_nCount{};
	mutable std::atomic<uint32_t> m_nReaders{ 0 };
};

// Caller-owned DP workspace; one entry per input byte plus one sentinel.
struct SIRStringEncodeWorkspace
{
	uint32_t *pCosts;
	uint32_t nCount;
};

struct SIRStringEncodeOutput
{
	char *pBytes;
	uint32_t nCapacity;
};

// Non-owning encoded byte span and decoded length. Caller owns encoded storage and dictionary.
// Encoding/decoding perform a complete preflight before changing the destination.
class SIRCompressedTextCodec final
{
public:
	explicit SIRCompressedTextCodec( void ) noexcept;
	explicit SIRCompressedTextCodec( const SIRCompressedTextCodec& ) noexcept = default;
	explicit SIRCompressedTextCodec( SIRCompressedTextCodec&& ) noexcept = default;
	~SIRCompressedTextCodec() noexcept = default;

	SIRCompressedTextCodec& operator=( const SIRCompressedTextCodec& ) noexcept = default;
	SIRCompressedTextCodec& operator=( SIRCompressedTextCodec&& ) noexcept = default;

	[[nodiscard]] uint32_t getDecodedBytes( void ) const noexcept;
	[[nodiscard]] SIRStringView getEncodedView( void ) const noexcept;
	[[nodiscard]] bool tryEncode( const SIRStringDictionary& dictionary, SIRStringView input, char *pOutput, uint32_t nCapacity ) noexcept;
	[[nodiscard]] bool tryEncodeOptimal( const SIRStringDictionary& dictionary,
		SIRStringView input,
		const SIRStringEncodeOutput& output,
		const SIRStringEncodeWorkspace& workspace ) noexcept;
	[[nodiscard]] bool tryBindRaw( SIRStringView raw ) noexcept;
	[[nodiscard]] bool isRaw( void ) const noexcept;
	[[nodiscard]] bool tryBind( const SIRStringDictionary& dictionary, SIRStringView encoded, uint32_t nDecodedBytes ) noexcept;
	[[nodiscard]] bool tryDecode( char *pszOutput, uint32_t nCapacity ) const noexcept;


	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] bool try_encode( const SIRStringDictionary& dictionary, SIRStringView input, char *pOutput, uint32_t nCapacity ) noexcept
	{
		return tryEncode( dictionary, input, pOutput, nCapacity );
	}

	[[nodiscard]] bool try_encode_optimal( const SIRStringDictionary& dictionary, SIRStringView input, const SIRStringEncodeOutput& output, const SIRStringEncodeWorkspace& workspace ) noexcept
	{
		return tryEncodeOptimal( dictionary, input, output, workspace );
	}

	[[nodiscard]] bool try_bind_raw( SIRStringView raw ) noexcept
	{
		return tryBindRaw( raw );
	}

	[[nodiscard]] bool try_bind( const SIRStringDictionary& dictionary, SIRStringView encoded, uint32_t nDecodedBytes ) noexcept
	{
		return tryBind( dictionary, encoded, nDecodedBytes );
	}

	[[nodiscard]] bool try_decode( char *pszOutput, uint32_t nCapacity ) const noexcept
	{
		return tryDecode( pszOutput, nCapacity );
	}

private:
	[[nodiscard]] static bool measureEncoded( const SIRStringDictionary& dictionary, SIRStringView input, uint32_t& nBytes ) noexcept;
	[[nodiscard]] static bool measureDecoded( const SIRStringDictionary& dictionary, SIRStringView encoded, uint32_t& nBytes ) noexcept;

	const SIRStringDictionary *m_pDictionary{};
	SIRStringView m_Encoded{};
	uint32_t m_nDecodedBytes{};
	bool m_bRaw : 1;
};

// Owning dictionary-compressed string. The canonical pool owns the encoded
// allocation and retains the immutable dictionary until final reclamation.
class SIRCompressedString final : public SIRString
{
public:
	SIRCompressedString( const SIRCompressedString& rOther ) = default;
	SIRCompressedString( SIRCompressedString&& rOther ) noexcept = default;
	SIRCompressedString& operator=( const SIRCompressedString& rOther ) = default;
	SIRCompressedString& operator=( SIRCompressedString&& rOther ) noexcept = default;
	~SIRCompressedString( void ) noexcept = default;

	static bool try_clone_construct( SIRCompressedString *pDestination, const SIRCompressedString& rSource ) noexcept
	{
		return tryCloneOwner( pDestination, rSource );
	}

	using SIRString::operator=;
	explicit SIRCompressedString( void ) noexcept = default;
	explicit SIRCompressedString( SIRStringPool& rPool ) noexcept : SIRString( rPool ) {}
	uint32_t getDecodedBytes( void ) const noexcept { return size(); }
	SIRStringView getEncodedView( void ) const noexcept;
	bool isRaw( void ) const noexcept;
	bool tryEncode( const SIRStringDictionary& rDictionary, SIRStringView input, char *pOutput, uint32_t nCapacity ) noexcept;
	bool tryEncodeOptimal( const SIRStringDictionary& rDictionary, SIRStringView input, const SIRStringEncodeOutput& rOutput, const SIRStringEncodeWorkspace& rWorkspace ) noexcept;
	bool tryBindRaw( SIRStringView raw ) noexcept { return tryAssign( raw ); }
	bool tryBind( const SIRStringDictionary& rDictionary, SIRStringView encoded, uint32_t nDecodedBytes ) noexcept;
	bool tryDecode( char *pOutput, uint32_t nCapacity ) const noexcept;
	bool try_encode( const SIRStringDictionary& rDictionary, SIRStringView input, char *pOutput, uint32_t nCapacity ) noexcept { return tryEncode( rDictionary, input, pOutput, nCapacity ); }
	bool try_encode_optimal( const SIRStringDictionary& rDictionary, SIRStringView input, const SIRStringEncodeOutput& rOutput, const SIRStringEncodeWorkspace& rWorkspace ) noexcept { return tryEncodeOptimal( rDictionary, input, rOutput, rWorkspace ); }
	bool try_bind_raw( SIRStringView raw ) noexcept { return tryBindRaw( raw ); }
	bool try_bind( const SIRStringDictionary& rDictionary, SIRStringView encoded, uint32_t nDecodedBytes ) noexcept { return tryBind( rDictionary, encoded, nDecodedBytes ); }
	bool try_decode( char *pOutput, uint32_t nCapacity ) const noexcept { return tryDecode( pOutput, nCapacity ); }
private:
	bool tryPublish( const SIRStringDictionary& rDictionary, SIRStringView input, SIRStringView encoded ) noexcept;
};

#endif // __SIR_COMPRESSEDSTRING_H__
