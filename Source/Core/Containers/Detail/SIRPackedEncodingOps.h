// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_VARINT32_H__
#define __SIR_VARINT32_H__
#include <Core/Algorithms/SIRMemoryOps.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <Core/SIMD/SIRSIMD.h>
#include <cassert>
#include <cstring>

class SIRVarint32
{
public:
	static constexpr uint32_t encoded_length( uint32_t nValue ) noexcept
	{
		return 1u + uint32_t( nValue >= ( 1u << 7 ) ) + uint32_t( nValue >= ( 1u << 14 ) ) + uint32_t( nValue >= ( 1u << 21 ) ) +
			   uint32_t( nValue >= ( 1u << 28 ) );
	}

	static uint32_t encode( uint8_t *pBytes, uint32_t nValue ) noexcept
	{
		if ( nValue < 0x80u ) {
			pBytes[0] = static_cast<uint8_t>( nValue );
			return 1;
		}
		const uint32_t nLength = encoded_length( nValue );
		uint8_t bytes[5] = { static_cast<uint8_t>( nValue | 128u ),
			static_cast<uint8_t>( ( nValue >> 7 ) | 128u ),
			static_cast<uint8_t>( ( nValue >> 14 ) | 128u ),
			static_cast<uint8_t>( ( nValue >> 21 ) | 128u ),
			static_cast<uint8_t>( nValue >> 28 ) };
		bytes[nLength - 1] &= 127u;
		memcpy( pBytes, bytes, nLength );
		return nLength;
	}

	static uint32_t decode( const uint8_t *pBytes, uint32_t& iByte, uint32_t iEnd ) noexcept
	{
		SIR_ASSERT( iByte < iEnd );
		// A single byte is the common case for sorted adjacency deltas.
		// Resolve it without a variable-length load and bit-scan dependency.
		const uint8_t nFirst = pBytes[iByte];
		if ( ( nFirst & 0x80u ) == 0 ) {
			++iByte;
			return nFirst;
		}
		const uint32_t nAvailable = iEnd - iByte < 5 ? iEnd - iByte : 5;
		SIR_ASSERT( nAvailable >= 2 );
		uint64_t nPacked = SIRMemoryOps::loadLittleWord( pBytes + iByte, nAvailable );
		const uint64_t nStop = ~nPacked & UINT64_C( 0x8080808080 );
		SIR_ASSERT( nStop != 0 );
		const uint32_t nLength = SIRBitOps::firstBit( nStop ) / 8 + 1;
		SIR_ASSERT( nLength <= nAvailable );
		iByte += nLength;
		nPacked &= ( UINT64_C( 1 ) << ( nLength * 8 ) ) - 1;
		return SIRSIMD::getBitManipulationKernels().unpackVarint32( nPacked );
	}
};
#endif

#ifndef __SIR_PACKEDOPS_H__
#define __SIR_PACKEDOPS_H__

#include <Core/SIRPCH.h>
#include <utility>

// Format v1 is byte-order independent, word-aligned, and self-delimiting.
// The first 4 bytes are ASCII S I R P; all integer fields are little-endian.
class SIRPackedIntegerEncoding
{
public:
	static void write_native( uint64_t *pWords, uint64_t iBit, uint32_t nWidth, uint64_t nValue ) noexcept
	{
		if ( nWidth == 0 ) {
			return;
		}
		const uint64_t iWord = iBit >> 6;
		const uint32_t nShift = static_cast<uint32_t>( iBit & 63u );
		pWords[iWord] |= nValue << nShift;
		if ( nWidth > 64 - nShift ) {
			pWords[iWord + 1] |= nValue >> ( 64 - nShift );
		}
	}

	static constexpr uint32_t MAGIC = 0x50524953;
	static constexpr uint32_t HEADER_BYTES = 16;

	static uint32_t count_words( uint64_t nCount, uint8_t nBits ) noexcept
	{
		if ( nBits == 0 || nBits > 64 || nCount > UINT32_MAX ) {
			return 0;
		}
		const uint64_t nWords = ( nCount * nBits + 63 ) / 64;
		return nWords > UINT32_MAX ? 0 : static_cast<uint32_t>( nWords );
	}

	static uint32_t read32( const uint8_t *pBytes ) noexcept
	{
		return SIRMemoryOps::readLittle<uint32_t>( pBytes );
	}

	static uint64_t read64( const uint8_t *pBytes ) noexcept
	{
		return SIRMemoryOps::readLittle<uint64_t>( pBytes );
	}

	static void write32( uint8_t *pBytes, uint32_t nValue ) noexcept
	{
		SIRMemoryOps::writeLittle( pBytes, nValue );
	}

	static void write64( uint8_t *pBytes, uint64_t nValue ) noexcept
	{
		SIRMemoryOps::writeLittle( pBytes, nValue );
	}
};

class SIRPackedOps final
{
private:
	static constexpr uint32_t gcd( uint32_t a, uint32_t b ) noexcept
	{
		while ( b != 0 ) {
			const uint32_t nRemainder = a % b;
			a = b;
			b = nRemainder;
		}
		return a;
	}

	template <uint32_t BITS, uint32_t WORD, size_t INDEX>
	static uint64_t pack_part( const uint64_t *pValues ) noexcept
	{
		constexpr uint32_t FIRST = WORD * 64 / BITS;
		constexpr int32_t SHIFT = static_cast<int32_t>( ( FIRST + INDEX ) * BITS ) - static_cast<int32_t>( WORD * 64 );
		if constexpr ( SHIFT < 0 ) {
			return pValues[FIRST + INDEX] >> -SHIFT;
		} else {
			return pValues[FIRST + INDEX] << SHIFT;
		}
	}

	template <uint32_t BITS, uint32_t WORD, size_t... INDICES>
	static uint64_t pack_word( const uint64_t *pValues, std::index_sequence<INDICES...> ) noexcept
	{
		return ( pack_part<BITS, WORD, INDICES>( pValues ) | ... );
	}

	template <uint32_t BITS, size_t... WORDS>
	static void pack_group( const uint64_t *pValues, uint64_t *pWords, std::index_sequence<WORDS...> ) noexcept
	{
		( ( pWords[WORDS] = pack_word<BITS, WORDS>( pValues, std::make_index_sequence<( WORDS * 64 + 63 ) / BITS - WORDS * 64 / BITS + 1>{} ) ), ... );
	}

	// Full groups start and end on word boundaries. The scalar tail handles
	// every partial group, including the valid prefix of an invalid build.
	template <uint32_t BITS>
	static uint32_t pack_full_groups( const uint64_t *pValues, uint32_t nCount, uint64_t *pWords ) noexcept
	{
		constexpr uint32_t GROUP_VALUES = 64 / gcd( BITS, 64 );
		constexpr uint32_t GROUP_WORDS = BITS / gcd( BITS, 64 );
		const uint32_t nComplete = nCount / GROUP_VALUES;
		for ( uint32_t iGroup = 0; iGroup < nComplete; ++iGroup ) {
			pack_group<BITS>(
				pValues + static_cast<size_t>( iGroup ) * GROUP_VALUES,
				pWords + static_cast<size_t>( iGroup ) * GROUP_WORDS,
				std::make_index_sequence<GROUP_WORDS>{}
			);
		}
		return nComplete * GROUP_VALUES;
	}

public:
	template <typename Word>
	static SIR_FORCEINLINE uint64_t read_aligned_word( const uint8_t *pBytes ) noexcept
	{
		static_assert( std::is_unsigned<Word>::value, "Unsigned packed lane" );
		return SIRMemoryOps::readLittle<Word>( pBytes );
	}

	template <typename Word>
	static SIR_FORCEINLINE void write_aligned_word( uint8_t *pBytes, uint64_t nValue ) noexcept
	{
		static_assert( std::is_unsigned<Word>::value, "Unsigned packed lane" );
		SIRMemoryOps::writeLittle( pBytes, static_cast<Word>( nValue ) );
	}

	template <uint32_t WIDTH>
	static uint32_t read_byte_lane( const uint8_t *pBytes, uint32_t iLane ) noexcept
	{
		static_assert( WIDTH == 1 || WIDTH == 2 || WIDTH == 4 || WIDTH == 8, "Byte lane width" );
		constexpr uint32_t LANES = 8 / WIDTH;
		return ( pBytes[iLane / LANES] >> ( ( iLane % LANES ) * WIDTH ) ) & ( ( 1u << WIDTH ) - 1 );
	}

	template <uint32_t WIDTH>
	static void write_byte_lane( uint8_t *pBytes, uint32_t iLane, uint32_t nValue ) noexcept
	{
		static_assert( WIDTH == 1 || WIDTH == 2 || WIDTH == 4 || WIDTH == 8, "Byte lane width" );
		constexpr uint32_t LANES = 8 / WIDTH;
		constexpr uint32_t MASK = ( 1u << WIDTH ) - 1;
		const uint32_t nShift = ( iLane % LANES ) * WIDTH;
		uint8_t& rByte = pBytes[iLane / LANES];
		rByte = static_cast<uint8_t>( ( rByte & ~( MASK << nShift ) ) | ( ( nValue & MASK ) << nShift ) );
	}

	// The writer guarantees that all touched bytes are allocated and initially zero
	// beyond the existing prefix. Width is 1..64; no shift by 64 occurs.
	static void write_bits( uint8_t *pBytes, uint64_t iBit, uint64_t nValue, uint32_t nWidth ) noexcept
	{
#if defined( _WIN32 ) || ( defined( __BYTE_ORDER__ ) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ )
		const uint64_t iByte = iBit >> 3;
		const uint32_t nOffset = static_cast<uint32_t>( iBit & 7 );
		const uint32_t nTouched = ( nWidth + nOffset + 7 ) >> 3;
		const uint64_t nMask = nWidth == 64 ? UINT64_MAX : ( uint64_t( 1 ) << nWidth ) - 1u;
		const uint64_t nLow = ( ( nValue & nMask ) << nOffset ) | ( pBytes[iByte] & ( ( 1u << nOffset ) - 1u ) );
		const uint32_t nLowBytes = nTouched < 8 ? nTouched : 8;
		memcpy( pBytes + iByte, &nLow, nLowBytes );
		if ( nTouched == 9 ) {
			pBytes[iByte + 8] = static_cast<uint8_t>( nValue >> ( 64 - nOffset ) );
		}
#else
		uint32_t nLeft = nWidth;
		while ( nLeft != 0 ) {
			const uint32_t iShift = static_cast<uint32_t>( iBit & 7u );
			uint32_t nChunk = 8 - iShift;
			if ( nChunk > nLeft ) {
				nChunk = nLeft;
			}
			const uint8_t nMask = static_cast<uint8_t>( ( 1u << nChunk ) - 1u );
			pBytes[iBit >> 3] |= static_cast<uint8_t>( ( nValue & nMask ) << iShift );
			nValue >>= nChunk;
			iBit += nChunk;
			nLeft -= nChunk;
		}
#endif
	}

	struct NativeWords
	{
		const uint64_t *pWords;

		uint64_t operator()( uint32_t iWord ) const noexcept
		{
			return pWords[iWord];
		}
	};

	struct LittleEndianWords
	{
		const uint8_t *pBytes;

		uint64_t operator()( uint32_t iWord ) const noexcept
		{
			return SIRPackedIntegerEncoding::read64( pBytes + static_cast<uint64_t>( iWord ) * 8 );
		}
	};

	static constexpr uint64_t mask( uint32_t nBits ) noexcept
	{
		return UINT64_MAX >> ( 64 - nBits );
	}

	// Width 1..64; caller validates index and backing word count.
	// The next word is read only when the requested value crosses its boundary.
	template <typename Words>
	static uint64_t extract( const Words& rWords, uint32_t iIndex, uint32_t nBits, uint64_t nMask ) noexcept
	{
		if ( nBits == 0 ) {
			return 0;
		}
		const uint64_t nBitOffset = static_cast<uint64_t>( iIndex ) * nBits;
		const uint32_t iWord = static_cast<uint32_t>( nBitOffset >> 6 );
		const uint32_t nShift = static_cast<uint32_t>( nBitOffset & 63 );
		uint64_t nValue = rWords( iWord ) >> nShift;
		if ( nBits > 64 - nShift ) {
			nValue |= rWords( iWord + 1 ) << ( 64 - nShift );
		}
		return nValue & nMask;
	}

	// Byte-aligned widths never cross an element boundary. Resolve them directly
	// rather than computing the generic bit offset and fetching a whole word.
	// memcpy preserves unaligned access and avoids strict-aliasing violations.
	static uint64_t extract_byte_aligned( const uint8_t *pBytes, uint32_t iIndex, uint32_t nBits ) noexcept
	{
		const size_t iByte = static_cast<size_t>( iIndex ) * ( nBits >> 3 );
		switch ( nBits ) {
		case 8:
			return pBytes[iByte];
		case 16:
			return SIRMemoryOps::readLittle<uint16_t>( pBytes + iByte );
		case 32:
			return SIRMemoryOps::readLittle<uint32_t>( pBytes + iByte );
		case 64:
			return SIRMemoryOps::readLittle<uint64_t>( pBytes + iByte );
		default:
			return 0;
		}
	}

	static uint64_t extract( const LittleEndianWords& rWords, uint32_t iIndex, uint32_t nBits, uint64_t nMask ) noexcept
	{
		if ( nBits == 8 || nBits == 16 || nBits == 32 || nBits == 64 ) {
			return extract_byte_aligned( rWords.pBytes, iIndex, nBits ) & nMask;
		}
		return extract<LittleEndianWords>( rWords, iIndex, nBits, nMask );
	}

	static uint64_t extract( const NativeWords& rWords, uint32_t iIndex, uint32_t nBits, uint64_t nMask ) noexcept
	{
		if ( nBits == 64 ) {
			return rWords.pWords[iIndex] & nMask;
		}
#if defined( _WIN32 ) || ( defined( __BYTE_ORDER__ ) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ )
		if ( nBits == 8 || nBits == 16 || nBits == 32 ) {
			const uint8_t *pBytes = reinterpret_cast<const uint8_t *>( rWords.pWords );
			return extract_byte_aligned( pBytes, iIndex, nBits ) & nMask;
		}
#endif
		return extract<NativeWords>( rWords, iIndex, nBits, nMask );
	}

	static uint32_t valid_prefix( const uint64_t *pValues, uint32_t nCount, uint64_t nLimit ) noexcept
	{
		return SIRSIMD::getKernels().validPrefix( pValues, nCount, nLimit );
	}

	// Inputs are validated and output word storage sized by the caller.
	// Return the number of bits used in the last partial word.
	static uint32_t pack_validated( const uint64_t *pValues, uint32_t nValid, uint32_t nBits, uint64_t *pWords ) noexcept
	{
		uint32_t nPacked = 0;
		switch ( nBits ) {
		case 1:
			nPacked = pack_full_groups<1>( pValues, nValid, pWords );
			break;
		case 2:
			nPacked = pack_full_groups<2>( pValues, nValid, pWords );
			break;
		case 4:
			nPacked = pack_full_groups<4>( pValues, nValid, pWords );
			break;
		case 10:
			nPacked = pack_full_groups<10>( pValues, nValid, pWords );
			break;
		case 12:
			nPacked = pack_full_groups<12>( pValues, nValid, pWords );
			break;
		case 24:
			nPacked = pack_full_groups<24>( pValues, nValid, pWords );
			break;
		case 8:
			nPacked = SIRSIMD::getPackingKernels().packNarrow( pValues, nValid, 8, pWords );
			break;
		case 16:
			nPacked = SIRSIMD::getPackingKernels().packNarrow( pValues, nValid, 16, pWords );
			break;
		case 32:
			nPacked = SIRSIMD::getPackingKernels().packNarrow( pValues, nValid, 32, pWords );
			break;
		default:
			break;
		}
		uint64_t nWord = 0;
		uint32_t iWord = static_cast<uint32_t>( static_cast<uint64_t>( nPacked ) * nBits / 64 );
		uint32_t nShift = 0;
		for ( uint32_t iValue = nPacked; iValue < nValid; ++iValue ) {
			const uint64_t nValue = pValues[iValue];
			nWord |= nValue << nShift;
			nShift += nBits;
			if ( nShift >= 64 ) {
				pWords[iWord++] = nWord;
				nShift -= 64;
				nWord = nShift == 0 ? 0 : nValue >> ( nBits - nShift );
			}
		}
		if ( nShift != 0 ) {
			pWords[iWord] = nWord;
		}
		return nShift;
	}
};
#endif // __SIR_PACKEDOPS_H__
