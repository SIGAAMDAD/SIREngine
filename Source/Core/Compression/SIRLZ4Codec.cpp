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

#include <Core/Compression/SIRLZ4Codec.h>
#include <limits.h>
#include <lz4.h>

SIRCompressionType SIRLZ4Codec::getType( void ) const noexcept
{
	return SIRCompressionType::CompressionTypeLz4;
}

uint64_t SIRLZ4Codec::getMaximumEncodedSize( uint64_t nDecodedBytes ) const noexcept
{
	if ( nDecodedBytes > static_cast<uint64_t>( INT_MAX ) ) {
		return 0;
	}
	return static_cast<uint64_t>( LZ4_compressBound( static_cast<int>( nDecodedBytes ) ) );
}

SIRCompressionResult SIRLZ4Codec::encode( const SIRSpan<uint8_t>& rInput, SIRSpan<uint8_t>& rOutput, size_t& nBytesWritten ) noexcept
{
	if ( !prepareBuffers( rInput, rOutput, nBytesWritten ) ) {
		return SIRCompressionResult::CompressionInvalidArgument;
	}
	if ( rInput.size() == 0 ) {
		return SIRCompressionResult::CompressionSuccess;
	}
	if ( rInput.size() > static_cast<size_t>( INT_MAX ) || rOutput.size() > static_cast<size_t>( INT_MAX ) ) {
		return SIRCompressionResult::CompressionSizeMismatch;
	}
	const uint64_t nBound = getMaximumEncodedSize( rInput.size() );
	if ( rOutput.size() < nBound ) {
		return SIRCompressionResult::CompressionInsufficientCapacity;
	}
	const int nEncoded = LZ4_compress_default(
		reinterpret_cast<const char *>( rInput.data() ),
		reinterpret_cast<char *>( rOutput.data() ),
		static_cast<int>( rInput.size() ),
		static_cast<int>( rOutput.size() )
	);
	if ( nEncoded <= 0 ) {
		return SIRCompressionResult::CompressionEncodingFailed;
	}
	nBytesWritten = static_cast<size_t>( nEncoded );
	return SIRCompressionResult::CompressionSuccess;
}

SIRCompressionResult SIRLZ4Codec::decode( const SIRSpan<uint8_t>& rInput, SIRSpan<uint8_t>& rOutput, size_t& nBytesWritten ) noexcept
{
	if ( !prepareBuffers( rInput, rOutput, nBytesWritten ) ) {
		return SIRCompressionResult::CompressionInvalidArgument;
	}
	if ( rInput.size() == 0 ) {
		return SIRCompressionResult::CompressionSuccess;
	}
	if ( rInput.size() > static_cast<size_t>( INT_MAX ) || rOutput.size() > static_cast<size_t>( INT_MAX ) ) {
		return SIRCompressionResult::CompressionSizeMismatch;
	}
	if ( rOutput.size() == 0 ) {
		return SIRCompressionResult::CompressionInsufficientCapacity;
	}
	const int nDecoded = LZ4_decompress_safe(
		reinterpret_cast<const char *>( rInput.data() ),
		reinterpret_cast<char *>( rOutput.data() ),
		static_cast<int>( rInput.size() ),
		static_cast<int>( rOutput.size() )
	);
	if ( nDecoded < 0 ) {
		return SIRCompressionResult::CompressionCorruptedData;
	}
	nBytesWritten = static_cast<size_t>( nDecoded );
	return SIRCompressionResult::CompressionSuccess;
}
