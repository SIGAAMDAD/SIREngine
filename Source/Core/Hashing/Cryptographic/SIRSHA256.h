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

#ifndef __SIR_SHA256_H__
#define __SIR_SHA256_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Hashing/SIRConstHash.h>
#include <Core/Hashing/SIRHash.h>
#include <stddef.h>
#include <stdint.h>

class SIRSHA256Detail final
{
public:
	explicit SIRSHA256Detail() = delete;
	explicit SIRSHA256Detail( const SIRSHA256Detail& ) = delete;
	explicit SIRSHA256Detail( SIRSHA256Detail&& ) = delete;
	~SIRSHA256Detail() = delete;
	SIRSHA256Detail& operator=( const SIRSHA256Detail& ) = delete;
	SIRSHA256Detail& operator=( SIRSHA256Detail&& ) = delete;

	static void hash( const uint8_t *pBytes, size_t nBytes, uint8_t *pDigest ) noexcept;

private:
	static void compress( uint32_t *pState, const uint8_t *pBlock ) noexcept;

	static constexpr uint32_t ROUND_CONSTANTS[64] = {
		UINT32_C( 0x428a2f98 ),
		UINT32_C( 0x71374491 ),
		UINT32_C( 0xb5c0fbcf ),
		UINT32_C( 0xe9b5dba5 ),
		UINT32_C( 0x3956c25b ),
		UINT32_C( 0x59f111f1 ),
		UINT32_C( 0x923f82a4 ),
		UINT32_C( 0xab1c5ed5 ),
		UINT32_C( 0xd807aa98 ),
		UINT32_C( 0x12835b01 ),
		UINT32_C( 0x243185be ),
		UINT32_C( 0x550c7dc3 ),
		UINT32_C( 0x72be5d74 ),
		UINT32_C( 0x80deb1fe ),
		UINT32_C( 0x9bdc06a7 ),
		UINT32_C( 0xc19bf174 ),
		UINT32_C( 0xe49b69c1 ),
		UINT32_C( 0xefbe4786 ),
		UINT32_C( 0x0fc19dc6 ),
		UINT32_C( 0x240ca1cc ),
		UINT32_C( 0x2de92c6f ),
		UINT32_C( 0x4a7484aa ),
		UINT32_C( 0x5cb0a9dc ),
		UINT32_C( 0x76f988da ),
		UINT32_C( 0x983e5152 ),
		UINT32_C( 0xa831c66d ),
		UINT32_C( 0xb00327c8 ),
		UINT32_C( 0xbf597fc7 ),
		UINT32_C( 0xc6e00bf3 ),
		UINT32_C( 0xd5a79147 ),
		UINT32_C( 0x06ca6351 ),
		UINT32_C( 0x14292967 ),
		UINT32_C( 0x27b70a85 ),
		UINT32_C( 0x2e1b2138 ),
		UINT32_C( 0x4d2c6dfc ),
		UINT32_C( 0x53380d13 ),
		UINT32_C( 0x650a7354 ),
		UINT32_C( 0x766a0abb ),
		UINT32_C( 0x81c2c92e ),
		UINT32_C( 0x92722c85 ),
		UINT32_C( 0xa2bfe8a1 ),
		UINT32_C( 0xa81a664b ),
		UINT32_C( 0xc24b8b70 ),
		UINT32_C( 0xc76c51a3 ),
		UINT32_C( 0xd192e819 ),
		UINT32_C( 0xd6990624 ),
		UINT32_C( 0xf40e3585 ),
		UINT32_C( 0x106aa070 ),
		UINT32_C( 0x19a4c116 ),
		UINT32_C( 0x1e376c08 ),
		UINT32_C( 0x2748774c ),
		UINT32_C( 0x34b0bcb5 ),
		UINT32_C( 0x391c0cb3 ),
		UINT32_C( 0x4ed8aa4a ),
		UINT32_C( 0x5b9cca4f ),
		UINT32_C( 0x682e6ff3 ),
		UINT32_C( 0x748f82ee ),
		UINT32_C( 0x78a5636f ),
		UINT32_C( 0x84c87814 ),
		UINT32_C( 0x8cc70208 ),
		UINT32_C( 0x90befffa ),
		UINT32_C( 0xa4506ceb ),
		UINT32_C( 0xbef9a3f7 ),
		UINT32_C( 0xc67178f2 ),
	};
};

class SIRSHA256 final : public SIRConstHash<SIRSHA256>
{
public:
	explicit constexpr SIRSHA256() noexcept = default;
	explicit constexpr SIRSHA256( const SIRSHA256& ) noexcept = default;
	explicit constexpr SIRSHA256( SIRSHA256&& ) noexcept = default;
	~SIRSHA256() noexcept = default;
	SIRSHA256& operator=( const SIRSHA256& ) noexcept = default;
	SIRSHA256& operator=( SIRSHA256&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;
	static constexpr size_t DIGEST_SIZE = 32;
	static void hashOneShotDigest( uint8_t *pDigest, const uint8_t *pBytes, size_t nBytes ) noexcept;
	[[nodiscard]] static uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept;
	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept;
};

class SIRSHA256Runtime final : public SIRRuntimeHashAdapter<SIRSHA256>
{
public:
	explicit SIRSHA256Runtime( void ) noexcept = default;
};

#endif // __SIR_SHA256_H__
