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

#ifndef __SIR_STRINGID_H__
#define __SIR_STRINGID_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRHashOps.h>

#include <Core/Base/SIRIndexViewOps.h>
#include <type_traits>
#include <Core/Strings/SIRString.h>

// Stable content hash, using FNV-1a.
// Equality compares hashes, not canonical string identity. Verify bytes when identity matters.
class SIRStringID final
{
public:
	explicit constexpr SIRStringID() noexcept = default;

	explicit constexpr SIRStringID( uint64_t nHash ) noexcept
		: m_nHash( nHash )
	{
	}

	explicit SIRStringID( const SIRStringID& ) noexcept = default;
	explicit SIRStringID( SIRStringID&& ) noexcept = default;
	~SIRStringID() noexcept = default;
	SIRStringID& operator=( const SIRStringID& ) noexcept = default;
	SIRStringID& operator=( SIRStringID&& ) noexcept = default;

	[[nodiscard]] constexpr bool operator==( const SIRStringID& other ) const noexcept
	{
		return m_nHash == other.m_nHash;
	}

	[[nodiscard]] constexpr uint64_t getHash( void ) const noexcept
	{
		return m_nHash;
	}

	template <uint32_t nCount>
	[[nodiscard]] static constexpr SIRStringID fromLiteral( const char ( &szText )[nCount] ) noexcept
	{
		return SIRStringID( SIRHashOps::fnv64( szText, nCount - 1 ) );
	}

	template <auto nExtent, typename std::enable_if<std::is_enum<decltype( nExtent )>::value, int>::type = 0>
	[[nodiscard]] static constexpr SIRStringID fromLiteral( const char ( &szText )[SIRTemplateExtent<nExtent>::template as<uint32_t>()] ) noexcept
	{
		constexpr uint32_t N = SIRTemplateExtent<nExtent>::template as<uint32_t>();
		return SIRStringID( SIRHashOps::fnv64( szText, N - 1 ) );
	}

	// Inputs and outputs must not overlap; hashes are independent stable FNV-1a values.
	[[nodiscard]] static bool tryHashBatch( const SIRStringView *pInputs, uint32_t nCount, uint64_t *pHashes ) noexcept;
	[[nodiscard]] bool tryAppend( SIRStringView view ) noexcept;
	[[nodiscard]] bool tryAssign( SIRStringView view ) noexcept;


	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] static bool try_hash_batch( const SIRStringView *pInputs, uint32_t nCount, uint64_t *pHashes ) noexcept
	{
		return tryHashBatch( pInputs, nCount, pHashes );
	}

	[[nodiscard]] bool try_append( SIRStringView view ) noexcept
	{
		return tryAppend( view );
	}

	[[nodiscard]] bool try_assign( SIRStringView view ) noexcept
	{
		return tryAssign( view );
	}

private:
	uint64_t m_nHash{ SIRHashOps::FNV64_SEED };
};

static_assert( sizeof( SIRStringID ) == 8, "String ID must remain eight bytes" );

#endif // __SIR_STRINGID_H__
