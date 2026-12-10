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

#ifndef __SIR_CONST_HASH_H__
#define __SIR_CONST_HASH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <assert.h>
#include <stddef.h>
#include <stdint.h>

// CRTP base for constant-evaluable, one-shot byte hash policies.
// TFunction implements hashBytesImpl(const uint8_t *, size_t, uint64_t) and
// may override DEFAULT_SEED.
template <typename TFunction>
class SIRConstHash
{
public:
	static constexpr uint64_t DEFAULT_SEED = 0;

	explicit constexpr SIRConstHash() noexcept = default;
	explicit constexpr SIRConstHash( const SIRConstHash& ) noexcept = default;
	explicit constexpr SIRConstHash( SIRConstHash&& ) noexcept = default;
	~SIRConstHash() noexcept = default;
	SIRConstHash& operator=( const SIRConstHash& ) noexcept = default;
	SIRConstHash& operator=( SIRConstHash&& ) noexcept = default;

	[[nodiscard]] constexpr uint64_t hashBytes( const uint8_t *pBytes, size_t nBytes ) const noexcept;
	[[nodiscard]] constexpr uint64_t hashBytes( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept;
};

template <typename TFunction>
constexpr uint64_t SIRConstHash<TFunction>::hashBytes( const uint8_t *pBytes, size_t nBytes ) const noexcept
{
	return hashBytes( pBytes, nBytes, TFunction::DEFAULT_SEED );
}

template <typename TFunction>
constexpr uint64_t SIRConstHash<TFunction>::hashBytes( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
{
	SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
	return static_cast<const TFunction *>( this )->hashBytesImpl( pBytes, nBytes, nSeed );
}

#endif // __SIR_CONST_HASH_H__
