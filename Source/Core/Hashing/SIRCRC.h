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

#ifndef __SIR_CRC_H__
#define __SIR_CRC_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRCRCKernels.h>


#include <Core/Hashing/SIRConstHash.h>
#include <Core/Hashing/SIRHash.h>
#include <Core/SIMD/SIRSIMD.h>
#include <stddef.h>
#include <stdint.h>

// CRC-32 (IEEE) one-shot policy.
class SIRCRC32 final : public SIRConstHash<SIRCRC32>
{
public:
	explicit constexpr SIRCRC32() noexcept = default;
	explicit constexpr SIRCRC32( const SIRCRC32& ) noexcept = default;
	explicit constexpr SIRCRC32( SIRCRC32&& ) noexcept = default;
	~SIRCRC32() noexcept = default;
	SIRCRC32& operator=( const SIRCRC32& ) noexcept = default;
	SIRCRC32& operator=( SIRCRC32&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint32_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint32_t nSeed = 0 ) noexcept
	{
		return SIRCRCDetail::crc32Slice8( nSeed, pBytes, nBytes, SIRCRCDetail::CRC32_IEEE_TABLE );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, static_cast<uint32_t>( nSeed ) );
	}
};

// CRC-32C (Castagnoli) one-shot policy.
class SIRCRC32C final : public SIRConstHash<SIRCRC32C>
{
public:
	explicit constexpr SIRCRC32C() noexcept = default;
	explicit constexpr SIRCRC32C( const SIRCRC32C& ) noexcept = default;
	explicit constexpr SIRCRC32C( SIRCRC32C&& ) noexcept = default;
	~SIRCRC32C() noexcept = default;
	SIRCRC32C& operator=( const SIRCRC32C& ) noexcept = default;
	SIRCRC32C& operator=( SIRCRC32C&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint32_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint32_t nSeed = 0 ) noexcept
	{
		if ( nBytes == 0 ) {
			return nSeed;
		}
		SIRSIMDKernelTable& rKernels = SIRSIMD::getCRCKernels();
		while ( nBytes != 0 ) {
			const uint32_t nChunk = static_cast<uint32_t>( nBytes > UINT32_MAX ? UINT32_MAX : nBytes );
			nSeed = rKernels.crc32( pBytes, nChunk, nSeed );
			pBytes += nChunk;
			nBytes -= nChunk;
		}
		return nSeed;
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, static_cast<uint32_t>( nSeed ) );
	}
};

// CRC-64/XZ one-shot policy.
class SIRCRC64 final : public SIRConstHash<SIRCRC64>
{
public:
	explicit constexpr SIRCRC64() noexcept = default;
	explicit constexpr SIRCRC64( const SIRCRC64& ) noexcept = default;
	explicit constexpr SIRCRC64( SIRCRC64&& ) noexcept = default;
	~SIRCRC64() noexcept = default;
	SIRCRC64& operator=( const SIRCRC64& ) noexcept = default;
	SIRCRC64& operator=( SIRCRC64&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		return SIRCRCDetail::crc64XZ( nSeed, pBytes, nBytes );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

class SIRCRC32Runtime final : public SIRRuntimeHashAdapter<SIRCRC32>
{
public:
	explicit SIRCRC32Runtime( void ) noexcept = default;
};

class SIRCRC64Runtime final : public SIRRuntimeHashAdapter<SIRCRC64>
{
public:
	explicit SIRCRC64Runtime( void ) noexcept = default;
};

#endif // __SIR_CRC_H__
