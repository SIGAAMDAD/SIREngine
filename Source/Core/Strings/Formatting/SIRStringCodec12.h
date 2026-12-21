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

#ifndef __SIR_STRINGCODEC12_H__
#define __SIR_STRINGCODEC12_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRString.h>

// Engine-local 12-bit static dictionary codec. Codes 0..255 are literal bytes;
// 256..4095 are symbols of 2..8 bytes. Two codes occupy three little-endian bytes.
// The dictionary is immutable while streams are in use. No hidden allocation.
struct SIRStringSymbol12
{
	char szBytes[8];
	uint32_t nBytes;
	uint32_t nFrequency;
};

struct SIRStringCodec12Workspace
{
	uint32_t *pCosts; // input length + 1
	uint16_t *pCodes; // input length
	uint32_t nCapacity;
};

struct SIRStringCodec12Output
{
	uint8_t *pBytes;
	uint32_t nCapacity;
	uint32_t nWritten;
	uint32_t nCodes;
	bool bRaw : 1;
};

class SIRStringCodec12 final
{
public:
	explicit SIRStringCodec12() noexcept = default;
	explicit SIRStringCodec12( const SIRStringCodec12& ) = delete;
	explicit SIRStringCodec12( SIRStringCodec12&& ) = delete;
	~SIRStringCodec12() noexcept = default;

	SIRStringCodec12& operator=( const SIRStringCodec12& ) = delete;
	SIRStringCodec12& operator=( SIRStringCodec12&& ) = delete;

	[[nodiscard]] uint32_t getSymbolCount( void ) const noexcept;
	[[nodiscard]] bool tryInitialize( const SIRStringSymbol12 *pSymbols, uint32_t nCount ) noexcept;

	// Caller-owned open-addressed candidate table, cleared by train. Exhaustion
	// returns CAPACITY_EXCEEDED without changing this dictionary.
	[[nodiscard]] bool tryTrain( const SIRStringView *pCorpus, uint32_t nCount, SIRStringSymbol12 *pCandidates, uint32_t nCapacity ) noexcept;
	[[nodiscard]] bool tryEncode( SIRStringView input, const SIRStringCodec12Workspace& workspace, SIRStringCodec12Output& output ) const noexcept;
	[[nodiscard]] bool tryEncodeAdaptive( SIRStringView input, const SIRStringCodec12Workspace& workspace, SIRStringCodec12Output& output ) const noexcept;
	[[nodiscard]] bool tryDecodeAdaptive( const SIRStringCodec12Output& input, char *pOutput, uint32_t nCapacity ) const noexcept;
	[[nodiscard]] bool tryDecode( SIRStringView encoded, uint32_t nCodes, char *pOutput, uint32_t nCapacity ) const noexcept;


	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] bool try_initialize( const SIRStringSymbol12 *pSymbols, uint32_t nCount ) noexcept
	{
		return tryInitialize( pSymbols, nCount );
	}

	[[nodiscard]] bool try_train( const SIRStringView *pCorpus, uint32_t nCount, SIRStringSymbol12 *pCandidates, uint32_t nCapacity ) noexcept
	{
		return tryTrain( pCorpus, nCount, pCandidates, nCapacity );
	}

	[[nodiscard]] bool try_encode( SIRStringView input, const SIRStringCodec12Workspace& workspace, SIRStringCodec12Output& output ) const noexcept
	{
		return tryEncode( input, workspace, output );
	}

	[[nodiscard]] bool try_encode_adaptive( SIRStringView input, const SIRStringCodec12Workspace& workspace, SIRStringCodec12Output& output ) const noexcept
	{
		return tryEncodeAdaptive( input, workspace, output );
	}

	[[nodiscard]] bool try_decode_adaptive( const SIRStringCodec12Output& input, char *pOutput, uint32_t nCapacity ) const noexcept
	{
		return tryDecodeAdaptive( input, pOutput, nCapacity );
	}

	[[nodiscard]] bool try_decode( SIRStringView encoded, uint32_t nCodes, char *pOutput, uint32_t nCapacity ) const noexcept
	{
		return tryDecode( encoded, nCodes, pOutput, nCapacity );
	}

private:
	[[nodiscard]] bool encodeImpl( SIRStringView input,
		const SIRStringCodec12Workspace& workspace,
		SIRStringCodec12Output& output,
		bool bAdaptive ) const noexcept;
	static constexpr uint32_t MAX_SYMBOLS = 3840;
	[[nodiscard]] static uint64_t score( const SIRStringSymbol12& symbol ) noexcept;
	[[nodiscard]] static uint16_t readCode( const char *pBytes, uint32_t iCode ) noexcept;
	[[nodiscard]] uint32_t symbolLength( uint16_t nCode ) const noexcept;
	void addSymbol( const SIRStringSymbol12& symbol ) noexcept;

	SIRStringSymbol12 m_Symbols[MAX_SYMBOLS]{};
	uint16_t m_iHeads[256]{};
	uint16_t m_iNext[MAX_SYMBOLS]{};
	uint32_t m_nCount{};
};

#include <Core/Strings/SIRString.h>

#endif // __SIR_STRINGCODEC12_H__
