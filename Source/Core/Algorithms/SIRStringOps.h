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

#ifndef __SIR_STRING_OPS_H__
#define __SIR_STRING_OPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRStringView.h>
#include <Core/Base/SIRByteOps.h>
#include <string.h>

// Shared checked byte-range operations. A null pointer is valid only for an empty view.
class SIRStringOps final
{
public:
	static void moveGap( char *pBytes, uint32_t& iBegin, uint32_t& iEnd, uint32_t iPosition ) noexcept;
	static bool validateCopyOutput( char *pOutput, uint32_t nCapacity, uint32_t nLength, SIRStringView storage ) noexcept;

	static uint32_t copyGapFragments( char *pOutput, const char *pStorage, uint32_t iBegin, uint32_t iEnd, uint32_t nCapacity ) noexcept
	{
		if ( iBegin != 0 ) {
			memcpy( pOutput, pStorage, iBegin );
		}
		if ( iEnd != nCapacity ) {
			memcpy( pOutput + iBegin, pStorage + iEnd, nCapacity - iEnd );
		}
		return iBegin + nCapacity - iEnd;
	}

	explicit SIRStringOps( void ) = delete;
	explicit SIRStringOps( const SIRStringOps& ) = delete;
	explicit SIRStringOps( SIRStringOps&& ) = delete;
	~SIRStringOps() = delete;

	SIRStringOps& operator=( const SIRStringOps& ) = delete;
	SIRStringOps& operator=( SIRStringOps&& ) = delete;

	[[nodiscard]] static constexpr bool isValid( SIRStringView view ) noexcept
	{
		return view.getData() != nullptr || view.getSize() == 0;
	}

	// SIRS v1 codec 0 comparison: query doubles as verified LZ history.
	[[nodiscard]] static bool matchesCookedLZ( SIRStringView query, const uint8_t *pEncoded, uint32_t nEncoded ) noexcept;
	// Decode exactly nOutput bytes without a terminator. On malformed input a prefix may be written.
	// Encoded input and output must not overlap.
	[[nodiscard]] static bool decodeCookedLZ( char *pOutput, uint32_t nOutput, const uint8_t *pEncoded, uint32_t nEncoded ) noexcept;
	[[nodiscard]] static bool equals( SIRStringView left, SIRStringView right ) noexcept;

	[[nodiscard]] static constexpr uint8_t foldAscii( uint8_t nByte ) noexcept
	{
		return nByte >= 'A' && nByte <= 'Z' ? static_cast<uint8_t>( nByte + ( 'a' - 'A' ) ) : nByte;
	}

	[[nodiscard]] static bool equalsAsciiInsensitive( SIRStringView left, SIRStringView right ) noexcept;
	[[nodiscard]] static int compare( SIRStringView left, SIRStringView right ) noexcept;
	[[nodiscard]] static uint32_t findByte( SIRStringView input, char nByte ) noexcept;
	[[nodiscard]] static uint32_t find( SIRStringView input, SIRStringView pattern ) noexcept;

	[[nodiscard]] static bool overlaps( SIRStringView left, SIRStringView right ) noexcept
	{
		return SIRByteOps::rangesOverlap( left.getData(), left.getSize(), right.getData(), right.getSize() );
	}

	[[nodiscard]] static bool copyTerminated( SIRStringView view, char *pszOutput, uint32_t nCapacity ) noexcept
	{
		if ( !isValid( view ) || pszOutput == nullptr || view.getSize() >= nCapacity ) {
			return false;
		}
		if ( view.getSize() != 0 ) {
			memmove( pszOutput, view.getData(), view.getSize() );
		}
		pszOutput[view.getSize()] = '\0';
		return true;
	}

	[[nodiscard]] static uint32_t rfind( SIRStringView input, SIRStringView pattern, uint32_t iLast ) noexcept;
	[[nodiscard]] static uint32_t findLastByte( SIRStringView input, char nByte ) noexcept;
	[[nodiscard]] static uint32_t findEitherByte( SIRStringView input, char nFirst, char nSecond ) noexcept;
	[[nodiscard]] static bool asciiLowercase( SIRStringView input, char *pOutput, uint32_t nCapacity ) noexcept;
	[[nodiscard]] static bool asciiUppercase( SIRStringView input, char *pOutput, uint32_t nCapacity ) noexcept;
	[[nodiscard]] static uint32_t asciiPrefix( SIRStringView input ) noexcept;
	// Input is 0..63 in each byte, count <= 8. Output packs low six bits of each byte.
	[[nodiscard]] static uint64_t packCodes( uint64_t nCodes ) noexcept;
	[[nodiscard]] static uint64_t unpackCodes( uint64_t nPacked ) noexcept;

	[[nodiscard]] static bool isReservedPathComponent( SIRStringView component ) noexcept;
	[[nodiscard]] static bool isValidUtf8( SIRStringView input ) noexcept;
	[[nodiscard]] static bool isValidUtf8( const char *pText, size_t nBytes ) noexcept;
	// Four independent FNV-1a lanes, common prefix only. Caller validates ranges.
};

#endif // __SIR_STRING_OPS_H__
