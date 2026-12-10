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

#include <Core/Compression/SIRZlibCodec.h>
#include <limits.h>
#include <zlib.h>

SIRCompressionType SIRZlibCodec::getType( void ) const noexcept
{
	return SIRCompressionType::CompressionTypeZlib;
}

uint64_t SIRZlibCodec::getMaximumEncodedSize( uint64_t nDecodedBytes ) const noexcept
{
	if ( nDecodedBytes > static_cast<uint64_t>( ULONG_MAX ) ) {
		return 0;
	}
	return static_cast<uint64_t>( compressBound( static_cast<uLong>( nDecodedBytes ) ) );
}

SIRCompressionResult SIRZlibCodec::encode( const SIRSpan<uint8_t>& rInput, SIRSpan<uint8_t>& rOutput, size_t& nBytesWritten ) noexcept
{
	if ( !prepareBuffers( rInput, rOutput, nBytesWritten ) ) {
		return SIRCompressionResult::CompressionInvalidArgument;
	}
	if ( rInput.size() > static_cast<size_t>( ULONG_MAX ) || rOutput.size() > static_cast<size_t>( ULONG_MAX ) ) {
		return SIRCompressionResult::CompressionSizeMismatch;
	}
	const uint64_t nBound = getMaximumEncodedSize( rInput.size() );
	if ( nBound == 0 || rOutput.size() < nBound ) {
		return SIRCompressionResult::CompressionInsufficientCapacity;
	}
	uint8_t nEmpty = 0;
	const Bytef *pInput = rInput.data() == nullptr ? &nEmpty : rInput.data();
	uLongf nEncoded = static_cast<uLongf>( rOutput.size() );
	const int nResult = compress2( reinterpret_cast<Bytef *>( rOutput.data() ), &nEncoded, pInput, static_cast<uLong>( rInput.size() ), Z_DEFAULT_COMPRESSION );
	if ( nResult != Z_OK ) {
		if ( nResult == Z_MEM_ERROR ) {
			return SIRCompressionResult::CompressionOutOfMemory;
		}
		if ( nResult == Z_BUF_ERROR ) {
			return SIRCompressionResult::CompressionInsufficientCapacity;
		}
		return SIRCompressionResult::CompressionEncodingFailed;
	}
	nBytesWritten = static_cast<size_t>( nEncoded );
	return SIRCompressionResult::CompressionSuccess;
}

SIRCompressionResult SIRZlibCodec::decode( const SIRSpan<uint8_t>& rInput, SIRSpan<uint8_t>& rOutput, size_t& nBytesWritten ) noexcept
{
	if ( !prepareBuffers( rInput, rOutput, nBytesWritten ) ) {
		return SIRCompressionResult::CompressionInvalidArgument;
	}
	if ( rInput.size() > static_cast<size_t>( ULONG_MAX ) || rOutput.size() > static_cast<size_t>( ULONG_MAX ) ) {
		return SIRCompressionResult::CompressionSizeMismatch;
	}
	if ( rInput.size() == 0 ) {
		return SIRCompressionResult::CompressionSuccess;
	}
	if ( rOutput.size() == 0 ) {
		return SIRCompressionResult::CompressionInsufficientCapacity;
	}
	uLongf nDecoded = static_cast<uLongf>( rOutput.size() );
	const int nResult = uncompress( reinterpret_cast<Bytef *>( rOutput.data() ), &nDecoded, rInput.data(), static_cast<uLong>( rInput.size() ) );
	if ( nResult != Z_OK ) {
		if ( nResult == Z_BUF_ERROR ) {
			return SIRCompressionResult::CompressionInsufficientCapacity;
		}
		if ( nResult == Z_MEM_ERROR ) {
			return SIRCompressionResult::CompressionOutOfMemory;
		}
		if ( nResult == Z_VERSION_ERROR ) {
			return SIRCompressionResult::CompressionUnsupportedVersion;
		}
		if ( nResult == Z_DATA_ERROR ) {
			return SIRCompressionResult::CompressionCorruptedData;
		}
		return SIRCompressionResult::CompressionDecodingFailed;
	}
	nBytesWritten = static_cast<size_t>( nDecoded );
	return SIRCompressionResult::CompressionSuccess;
}
