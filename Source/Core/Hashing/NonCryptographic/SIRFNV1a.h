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

#ifndef __SIR_FNV1A_H__
#define __SIR_FNV1A_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Hashing/SIRHashOps.h>

#include <Core/Hashing/SIRConstHash.h>
#include <Core/Hashing/SIRHash.h>
#include <stddef.h>
#include <stdint.h>

// FNV-1a in 32-bit and 64-bit forms. Constant-evaluable policy plus runtime
// base adapters. The 64-bit policy also defines stable string identities.
class SIRFNV1a64 final : public SIRConstHash<SIRFNV1a64>
{
public:
	explicit constexpr SIRFNV1a64() noexcept = default;
	explicit constexpr SIRFNV1a64( const SIRFNV1a64& ) noexcept = default;
	explicit constexpr SIRFNV1a64( SIRFNV1a64&& ) noexcept = default;
	~SIRFNV1a64() noexcept = default;
	SIRFNV1a64& operator=( const SIRFNV1a64& ) noexcept = default;
	SIRFNV1a64& operator=( SIRFNV1a64&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = SIRHashOps::FNV64_SEED;
	static constexpr uint64_t FNV_PRIME = SIRHashOps::FNV64_PRIME;

	[[nodiscard]] static constexpr uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = DEFAULT_SEED ) noexcept
	{
		return SIRHashOps::fnv64( pBytes, nBytes, nSeed );
	}

	[[nodiscard]] constexpr uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

class SIRFNV1a32 final : public SIRConstHash<SIRFNV1a32>
{
public:
	explicit constexpr SIRFNV1a32() noexcept = default;
	explicit constexpr SIRFNV1a32( const SIRFNV1a32& ) noexcept = default;
	explicit constexpr SIRFNV1a32( SIRFNV1a32&& ) noexcept = default;
	~SIRFNV1a32() noexcept = default;
	SIRFNV1a32& operator=( const SIRFNV1a32& ) noexcept = default;
	SIRFNV1a32& operator=( SIRFNV1a32&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = SIRHashOps::FNV32_SEED;
	static constexpr uint32_t FNV_PRIME = SIRHashOps::FNV32_PRIME;

	[[nodiscard]] static constexpr uint32_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint32_t nSeed = SIRHashOps::FNV32_SEED ) noexcept
	{
		uint32_t nHash = nSeed;
		for ( size_t iByte = 0; iByte < nBytes; ++iByte ) {
			nHash = SIRHashOps::fnv32Append( nHash, pBytes[iByte] );
		}
		return nHash;
	}

	[[nodiscard]] constexpr uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, static_cast<uint32_t>( nSeed ) );
	}
};

// Runtime-selected hash policies.
class SIRFNV1a64Runtime final : public SIRRuntimeHashAdapter<SIRFNV1a64>
{
public:
	explicit SIRFNV1a64Runtime( void ) noexcept = default;
};

class SIRFNV1a32Runtime final : public SIRRuntimeHashAdapter<SIRFNV1a32>
{
public:
	explicit SIRFNV1a32Runtime( void ) noexcept = default;
};

#endif // __SIR_FNV1A_H__
