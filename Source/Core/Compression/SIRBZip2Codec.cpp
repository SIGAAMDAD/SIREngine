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

#include <Core/Compression/SIRBZip2Codec.h>
#include <bzlib.h>
#include <limits.h>

SIRCompressionType SIRBZip2Codec::getType( void ) const noexcept
{
	return SIRCompressionType::CompressionTypeBzip2;
}

uint64_t SIRBZip2Codec::getMaximumEncodedSize( uint64_t nDecodedBytes ) const noexcept
{
	const uint64_t nOverhead = nDecodedBytes / 100 + 601;
	if ( nDecodedBytes > std::numeric_limits<uint64_t>::max() - nOverhead || nDecodedBytes + nOverhead > UINT_MAX ) {
		return 0;
	}
	return nDecodedBytes + nOverhead;
}

SIRCompressionResult SIRBZip2Codec::encode( const SIRSpan<uint8_t>& rInput, SIRSpan<uint8_t>& rOutput, size_t& nBytesWritten ) noexcept
{
	if ( !prepareBuffers( rInput, rOutput, nBytesWritten ) ) {
		return SIRCompressionResult::CompressionInvalidArgument;
	}
	if ( rInput.size() > UINT_MAX || rOutput.size() > UINT_MAX ) {
		return SIRCompressionResult::CompressionSizeMismatch;
	}
	const uint64_t nBound = getMaximumEncodedSize( rInput.size() );
	if ( nBound == 0 || rOutput.size() < nBound ) {
		return SIRCompressionResult::CompressionInsufficientCapacity;
	}
	uint8_t nEmpty = 0;
	uint8_t *pInput = rInput.data() == nullptr ? &nEmpty : rInput.data();
	unsigned int nEncoded = static_cast<unsigned int>( rOutput.size() );
	const int nResult = BZ2_bzBuffToBuffCompress(
		reinterpret_cast<char *>( rOutput.data() ), &nEncoded, reinterpret_cast<char *>( pInput ), static_cast<unsigned int>( rInput.size() ), 9, 0, 30
	);
	if ( nResult != BZ_OK ) {
		if ( nResult == BZ_OUTBUFF_FULL ) {
			return SIRCompressionResult::CompressionInsufficientCapacity;
		}
		if ( nResult == BZ_MEM_ERROR ) {
			return SIRCompressionResult::CompressionOutOfMemory;
		}
		return SIRCompressionResult::CompressionEncodingFailed;
	}
	nBytesWritten = nEncoded;
	return SIRCompressionResult::CompressionSuccess;
}

SIRCompressionResult SIRBZip2Codec::decode( const SIRSpan<uint8_t>& rInput, SIRSpan<uint8_t>& rOutput, size_t& nBytesWritten ) noexcept
{
	if ( !prepareBuffers( rInput, rOutput, nBytesWritten ) ) {
		return SIRCompressionResult::CompressionInvalidArgument;
	}
	if ( rInput.size() > UINT_MAX || rOutput.size() > UINT_MAX ) {
		return SIRCompressionResult::CompressionSizeMismatch;
	}
	if ( rInput.size() == 0 ) {
		return SIRCompressionResult::CompressionSuccess;
	}
	if ( rOutput.size() == 0 ) {
		return SIRCompressionResult::CompressionInsufficientCapacity;
	}
	unsigned int nDecoded = static_cast<unsigned int>( rOutput.size() );
	const int nResult = BZ2_bzBuffToBuffDecompress(
		reinterpret_cast<char *>( rOutput.data() ), &nDecoded, reinterpret_cast<char *>( rInput.data() ), static_cast<unsigned int>( rInput.size() ), 0, 0
	);
	if ( nResult != BZ_OK ) {
		if ( nResult == BZ_OUTBUFF_FULL ) {
			return SIRCompressionResult::CompressionInsufficientCapacity;
		}
		if ( nResult == BZ_MEM_ERROR ) {
			return SIRCompressionResult::CompressionOutOfMemory;
		}
		if ( nResult == BZ_UNEXPECTED_EOF ) {
			return SIRCompressionResult::CompressionTruncatedData;
		}
		if ( nResult == BZ_DATA_ERROR || nResult == BZ_DATA_ERROR_MAGIC ) {
			return SIRCompressionResult::CompressionCorruptedData;
		}
		return SIRCompressionResult::CompressionDecodingFailed;
	}
	nBytesWritten = nDecoded;
	return SIRCompressionResult::CompressionSuccess;
}
