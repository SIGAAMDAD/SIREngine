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

#ifndef __SIR_COMPRESSION_CODEC_H__
#define __SIR_COMPRESSION_CODEC_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Views/SIRSpan.h>

enum class SIRCompressionType : uint8_t
{
	CompressionTypeLz4,
	CompressionTypeZstd,
	CompressionTypeZlib,
	CompressionTypeBzip2
};

enum class SIRCompressionResult : uint8_t
{
	CompressionSuccess = 0,
	CompressionInvalidArgument,
	CompressionUnsupportedCodec,
	CompressionUnsupportedVersion,
	CompressionUnsupportedLevel,
	CompressionInsufficientCapacity,
	CompressionInsufficientScratch,
	CompressionOutOfMemory,
	CompressionCorruptedData,
	CompressionTruncatedData,
	CompressionSizeMismatch,
	CompressionDictionaryRequired,
	CompressionDictionaryMismatch,
	CompressionEncodingFailed,
	CompressionDecodingFailed,
	CompressionInternalError
};

class SIRCompressionCodec
{
public:
	virtual ~SIRCompressionCodec() noexcept = default;

	virtual SIRCompressionType getType( void ) const noexcept = 0;
	virtual uint64_t getMaximumEncodedSize( uint64_t nDecodedBytes ) const noexcept = 0;

	virtual uint64_t getScratchSize( void ) const noexcept
	{
		return 0;
	}

	virtual SIRCompressionResult encode( const SIRSpan<uint8_t>& input, SIRSpan<uint8_t>& output, size_t& nBytesWritten ) noexcept = 0;
	virtual SIRCompressionResult decode( const SIRSpan<uint8_t>& input, SIRSpan<uint8_t>& output, size_t& nBytesWritten ) noexcept = 0;

	virtual SIRCompressionResult encode( const SIRSpan<uint8_t>& input, SIRSpan<uint8_t>& output, SIRSpan<uint8_t>&, size_t& nBytesWritten ) noexcept
	{
		return encode( input, output, nBytesWritten );
	}

	virtual SIRCompressionResult decode( const SIRSpan<uint8_t>& input, SIRSpan<uint8_t>& output, SIRSpan<uint8_t>&, size_t& nBytesWritten ) noexcept
	{
		return decode( input, output, nBytesWritten );
	}

protected:
	static bool prepareBuffers( const SIRSpan<uint8_t>& rInput, const SIRSpan<uint8_t>& rOutput, size_t& nBytesWritten ) noexcept
	{
		nBytesWritten = 0;
		return ( rInput.size() == 0 || rInput.data() != nullptr ) && ( rOutput.size() == 0 || rOutput.data() != nullptr );
	}
};

#endif // __SIR_COMPRESSION_CODEC_H__
