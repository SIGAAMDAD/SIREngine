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

#ifndef __SIR_HASH_FUNCTION_H__
#define __SIR_HASH_FUNCTION_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <Core/Hashing/SIRHash.h>
#include <assert.h>
#include <stddef.h>
#include <stdint.h>

typedef uint64_t ( *sirHashBytesFunction_t )( const void *pContext, const void *pBytes, size_t nBytes, uint64_t nSeed ) noexcept;

// Non-owning runtime hash view. The callback context or hash object must
// outlive this value. Copies retain the same borrowed context. Invocation is
// runtime-only in C++17 because void* casts are not constant expressions.
class SIRHashFunction
{
public:
	explicit constexpr SIRHashFunction() noexcept = default;
	explicit constexpr SIRHashFunction( sirHashBytesFunction_t pfnHash, const void *pContext = nullptr, uint64_t nDefaultSeed = 0 ) noexcept;
	explicit constexpr SIRHashFunction( const SIRHashFunction& ) noexcept = default;
	explicit constexpr SIRHashFunction( SIRHashFunction&& ) noexcept = default;
	~SIRHashFunction() noexcept = default;

	SIRHashFunction& operator=( const SIRHashFunction& ) noexcept = default;
	SIRHashFunction& operator=( SIRHashFunction&& ) noexcept = default;

	[[nodiscard]] constexpr bool isValid( void ) const noexcept;
	[[nodiscard]] constexpr uint64_t getDefaultSeed() const noexcept;
	[[nodiscard]] constexpr uint64_t hashBytes( const void *pBytes, size_t nBytes ) const noexcept;
	[[nodiscard]] constexpr uint64_t hashBytes( const void *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept;
	constexpr void reset( void ) noexcept;

	[[nodiscard]] static SIRHashFunction fromHash( const SIRHash& hash ) noexcept;

	template <typename TFunction>
	[[nodiscard]] static constexpr SIRHashFunction fromFunction( const TFunction& function ) noexcept
	{
		return SIRHashFunction( &invokeConstHash<TFunction>, &function, TFunction::DEFAULT_SEED );
	}

private:
	template <typename TFunction>
	[[nodiscard]] static constexpr uint64_t invokeConstHash( const void *pContext, const void *pBytes, size_t nBytes, uint64_t nSeed ) noexcept
	{
		return static_cast<const TFunction *>( pContext )->hashBytes( static_cast<const uint8_t *>( pBytes ), nBytes, nSeed );
	}

	[[nodiscard]] static uint64_t invokeRuntimeHash( const void *pContext, const void *pBytes, size_t nBytes, uint64_t nSeed ) noexcept;

	sirHashBytesFunction_t m_pfnHash = nullptr;
	const void *m_pContext = nullptr;
	uint64_t m_nDefaultSeed = 0;
};

constexpr SIRHashFunction::SIRHashFunction( sirHashBytesFunction_t pfnHash, const void *pContext, uint64_t nDefaultSeed ) noexcept
	: m_pfnHash( pfnHash ),
	  m_pContext( pContext ),
	  m_nDefaultSeed( nDefaultSeed )
{
}

constexpr bool SIRHashFunction::isValid( void ) const noexcept
{
	return m_pfnHash != nullptr;
}

constexpr uint64_t SIRHashFunction::getDefaultSeed() const noexcept
{
	return m_nDefaultSeed;
}

constexpr uint64_t SIRHashFunction::hashBytes( const void *pBytes, size_t nBytes ) const noexcept
{
	return hashBytes( pBytes, nBytes, m_nDefaultSeed );
}

constexpr uint64_t SIRHashFunction::hashBytes( const void *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
{
	SIR_ASSERT( m_pfnHash != nullptr );
	SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
	return m_pfnHash( m_pContext, pBytes, nBytes, nSeed );
}

constexpr void SIRHashFunction::reset( void ) noexcept
{
	m_pfnHash = nullptr;
	m_pContext = nullptr;
	m_nDefaultSeed = 0;
}

inline SIRHashFunction SIRHashFunction::fromHash( const SIRHash& hash ) noexcept
{
	return SIRHashFunction( &invokeRuntimeHash, &hash, hash.getDefaultSeed() );
}

#endif // __SIR_HASH_FUNCTION_H__
