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

#ifndef __SIR_HASH_H__
#define __SIR_HASH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <assert.h>
#include <stddef.h>
#include <stdint.h>

// Abstract base for runtime-selected, one-shot byte hash implementations.
class SIRHash
{
public:
	explicit SIRHash() noexcept = default;
	explicit SIRHash( const SIRHash& ) noexcept = default;
	explicit SIRHash( SIRHash&& ) noexcept = default;
	virtual ~SIRHash() noexcept = default;

	SIRHash& operator=( const SIRHash& ) noexcept = default;
	SIRHash& operator=( SIRHash&& ) noexcept = default;

	[[nodiscard]] virtual uint64_t getDefaultSeed( void ) const noexcept;
	[[nodiscard]] uint64_t hashBytes( const void *pBytes, size_t nBytes ) const noexcept;
	[[nodiscard]] uint64_t hashBytes( const void *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept;

protected:
	[[nodiscard]] virtual uint64_t hashBytesImpl( const void *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept = 0;
};

// Adapt a stateless one-shot policy to the existing single virtual hash call.
template <typename Policy>
class SIRRuntimeHashAdapter : public SIRHash
{
public:
	[[nodiscard]] uint64_t getDefaultSeed( void ) const noexcept override
	{
		return Policy::DEFAULT_SEED;
	}

protected:
	[[nodiscard]] uint64_t hashBytesImpl( const void *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept override
	{
		return Policy::hashOneShot( static_cast<const uint8_t *>( pBytes ), nBytes, nSeed );
	}
};

#endif // __SIR_HASH_H__
