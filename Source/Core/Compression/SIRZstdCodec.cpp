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

#include <Core/Compression/SIRZstdCodec.h>
#include <zstd.h>
#include <zstd_errors.h>

SIRCompressionType SIRZstdCodec::getType( void ) const noexcept
{
	return SIRCompressionType::CompressionTypeZstd;
}

uint64_t SIRZstdCodec::getMaximumEncodedSize( uint64_t nDecodedBytes ) const noexcept
{
	const size_t nBound = ZSTD_compressBound( static_cast<size_t>( nDecodedBytes ) );
	if ( nBound == ZSTD_CONTENTSIZE_ERROR || nBound == ZSTD_CONTENTSIZE_UNKNOWN ) {
		return 0;
	}
	return static_cast<uint64_t>( nBound );
}

SIRCompressionResult SIRZstdCodec::encode( const SIRSpan<uint8_t>& rInput, SIRSpan<uint8_t>& rOutput, size_t& nBytesWritten ) noexcept
{
	if ( !prepareBuffers( rInput, rOutput, nBytesWritten ) ) {
		return SIRCompressionResult::CompressionInvalidArgument;
	}
	const uint64_t nBound = getMaximumEncodedSize( rInput.size() );
	if ( nBound == 0 || rOutput.size() < nBound ) {
		return SIRCompressionResult::CompressionInsufficientCapacity;
	}
	uint8_t nEmpty = 0;
	const void *pInput = rInput.data() == nullptr ? &nEmpty : rInput.data();
	const size_t nEncoded = ZSTD_compress( rOutput.data(), rOutput.size(), pInput, rInput.size(), 3 );
	if ( ZSTD_isError( nEncoded ) ) {
		if ( ZSTD_getErrorCode( nEncoded ) == ZSTD_error_memory_allocation ) {
			return SIRCompressionResult::CompressionOutOfMemory;
		}
		if ( ZSTD_getErrorCode( nEncoded ) == ZSTD_error_dstSize_tooSmall ) {
			return SIRCompressionResult::CompressionInsufficientCapacity;
		}
		return SIRCompressionResult::CompressionEncodingFailed;
	}
	nBytesWritten = nEncoded;
	return SIRCompressionResult::CompressionSuccess;
}

SIRCompressionResult SIRZstdCodec::decode( const SIRSpan<uint8_t>& rInput, SIRSpan<uint8_t>& rOutput, size_t& nBytesWritten ) noexcept
{
	if ( !prepareBuffers( rInput, rOutput, nBytesWritten ) ) {
		return SIRCompressionResult::CompressionInvalidArgument;
	}
	if ( rInput.size() == 0 ) {
		return SIRCompressionResult::CompressionSuccess;
	}
	if ( rOutput.size() == 0 ) {
		return SIRCompressionResult::CompressionInsufficientCapacity;
	}
	const size_t nDecoded = ZSTD_decompress( rOutput.data(), rOutput.size(), rInput.data(), rInput.size() );
	if ( ZSTD_isError( nDecoded ) ) {
		const ZSTD_ErrorCode eError = ZSTD_getErrorCode( nDecoded );
		if ( eError == ZSTD_error_dstSize_tooSmall ) {
			return SIRCompressionResult::CompressionInsufficientCapacity;
		}
		if ( eError == ZSTD_error_srcSize_wrong ) {
			return SIRCompressionResult::CompressionTruncatedData;
		}
		if ( eError == ZSTD_error_memory_allocation ) {
			return SIRCompressionResult::CompressionOutOfMemory;
		}
		return SIRCompressionResult::CompressionCorruptedData;
	}
	nBytesWritten = nDecoded;
	return SIRCompressionResult::CompressionSuccess;
}
