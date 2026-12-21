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

#ifndef __SIR_STRINGWORDCODEC_H__
#define __SIR_STRINGWORDCODEC_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Core/Strings/Interning/SIRStringPool.h>

// Serialization codecs used by the canonical pool and constrained string owners.
class SIRStringWordCodec final
{
public:
	static bool tryEncode( SIRStringView view, SIRStringEncoding eEncoding, uint8_t nBits, uint64_t& rWord ) noexcept;
	static bool tryDecode( uint64_t nWord, SIRStringEncoding eEncoding, uint32_t nLength, char *pOutput, size_t nCapacity ) noexcept;
private:
	static constexpr char PACKED_ALPHABET[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-";
	static constexpr char RADIX_ALPHABET[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789abcdefghijklmnopqrstuvwxyz_-";
};

inline bool SIRStringWordCodec::tryEncode( SIRStringView view, SIRStringEncoding eEncoding, uint8_t nBits, uint64_t& rWord ) noexcept
{
	if ( eEncoding != SIRStringEncoding::Packed64 && eEncoding != SIRStringEncoding::Radix36 && eEncoding != SIRStringEncoding::Radix64 ) {
		return false;
	}
	if ( nBits == 0 || nBits > 64 || ( !view.data() && view.size() ) ) {
		return false;
	}
	const uint64_t nMax = nBits == 64 ? UINT64_MAX : ( uint64_t{ 1 } << nBits ) - 1;
	const bool bPacked = eEncoding == SIRStringEncoding::Packed64;
	const uint32_t nRadix = eEncoding == SIRStringEncoding::Radix36 ? 36 : 64;
	const char *pAlphabet = bPacked ? PACKED_ALPHABET : RADIX_ALPHABET;
	if ( bPacked && ( nBits < 4 || view.size() > ( nBits - 4 ) / 6 ) ) {
		return false;
	}
	uint64_t nWord = bPacked ? view.size() : 0;
	for ( uint32_t iByte = 0; iByte < view.size(); ++iByte ) {
		uint32_t iDigit = 0;
		while ( iDigit < nRadix && pAlphabet[iDigit] != view.data()[iByte] ) {
			++iDigit;
		}
		if ( iDigit == nRadix ) {
			return false;
		}
		if ( bPacked ) {
			nWord |= static_cast<uint64_t>( iDigit ) << ( 4 + iByte * 6 );
		} else {
			const uint64_t nDigit = iDigit + 1;
			if ( nDigit > nMax || nWord > ( nMax - nDigit ) / nRadix ) {
				return false;
			}
			nWord = nWord * nRadix + nDigit;
		}
	}
	rWord = nWord;
	return true;
}

inline bool SIRStringWordCodec::tryDecode( uint64_t nWord, SIRStringEncoding eEncoding, uint32_t nLength, char *pOutput, size_t nCapacity ) noexcept
{
	if ( eEncoding != SIRStringEncoding::Packed64 && eEncoding != SIRStringEncoding::Radix36 && eEncoding != SIRStringEncoding::Radix64 ) {
		return false;
	}
	if ( !pOutput || nCapacity <= nLength || nLength > 13 ) {
		return false;
	}
	if ( eEncoding == SIRStringEncoding::Packed64 ) {
		if ( ( nWord & 15 ) != nLength || nLength > 10 ) {
			return false;
		}
		nWord >>= 4;
		for ( uint32_t iByte = 0; iByte < nLength; ++iByte ) {
			pOutput[iByte] = PACKED_ALPHABET[nWord & 63];
			nWord >>= 6;
		}
	} else {
		const uint32_t nRadix = eEncoding == SIRStringEncoding::Radix36 ? 36 : 64;
		for ( uint32_t iByte = nLength; iByte != 0; --iByte ) {
			if ( nWord == 0 ) {
				return false;
			}
			--nWord;
			pOutput[iByte - 1] = RADIX_ALPHABET[nWord % nRadix];
			nWord /= nRadix;
		}
	}
	pOutput[nLength] = '\0';
	return nWord == 0;
}

#endif // __SIR_STRINGWORDCODEC_H__
