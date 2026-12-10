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

#ifndef __SIR_COMPRESSED_STRING_H__
#define __SIR_COMPRESSED_STRING_H__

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
	~SIRStringDictionary() noexcept = default;

	SIRStringDictionary& operator=( const SIRStringDictionary& ) = delete;
	SIRStringDictionary& operator=( SIRStringDictionary&& ) = delete;

	[[nodiscard]] bool tryInitialize( const SIRStringView *pSymbols, uint32_t nCount ) noexcept;
	[[nodiscard]] uint32_t getMatch( SIRStringView input ) const noexcept;
	[[nodiscard]] uint32_t getOptimalMatch( SIRStringView input, const uint32_t *pCosts ) const noexcept;
	[[nodiscard]] SIRStringView getSymbol( uint32_t iCode ) const noexcept;

private:
	static constexpr uint32_t MAX_SYMBOLS = 255;
	char m_szSymbols[MAX_SYMBOLS][8]{};
	uint8_t m_nLengths[MAX_SYMBOLS]{};
	uint16_t m_iHeads[256]{};
	uint16_t m_iNext[MAX_SYMBOLS]{};
	uint32_t m_nCount{};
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
class SIRCompressedString final
{
public:
	explicit SIRCompressedString( void ) noexcept;
	explicit SIRCompressedString( const SIRCompressedString& ) noexcept = default;
	explicit SIRCompressedString( SIRCompressedString&& ) noexcept = default;
	~SIRCompressedString() noexcept = default;

	SIRCompressedString& operator=( const SIRCompressedString& ) noexcept = default;
	SIRCompressedString& operator=( SIRCompressedString&& ) noexcept = default;

	[[nodiscard]] uint32_t getDecodedBytes( void ) const noexcept;
	[[nodiscard]] SIRStringView getEncodedView( void ) const noexcept;
	[[nodiscard]] bool tryEncode( const SIRStringDictionary& dictionary, SIRStringView input, char *pOutput, uint32_t nCapacity ) noexcept;
	[[nodiscard]] bool tryEncodeOptimal(
		const SIRStringDictionary& dictionary,
		SIRStringView input,
		const SIRStringEncodeOutput& output,
		const SIRStringEncodeWorkspace& workspace
	) noexcept;
	[[nodiscard]] bool tryBindRaw( SIRStringView raw ) noexcept;
	[[nodiscard]] bool isRaw( void ) const noexcept;
	[[nodiscard]] bool tryBind( const SIRStringDictionary& dictionary, SIRStringView encoded, uint32_t nDecodedBytes ) noexcept;
	[[nodiscard]] bool tryDecode( char *pszOutput, uint32_t nCapacity ) const noexcept;

private:
	[[nodiscard]] static bool measureEncoded( const SIRStringDictionary& dictionary, SIRStringView input, uint32_t& nBytes ) noexcept;
	[[nodiscard]] static bool measureDecoded( const SIRStringDictionary& dictionary, SIRStringView encoded, uint32_t& nBytes ) noexcept;

	const SIRStringDictionary *m_pDictionary{};
	SIRStringView m_Encoded{};
	uint32_t m_nDecodedBytes{};
	bool m_bRaw : 1;
};

#endif // __SIR_COMPRESSED_STRING_H__
