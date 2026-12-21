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

#ifndef __SIR_OFFSETSTRING_H__
#define __SIR_OFFSETSTRING_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRIndexViewOps.h>
#include <Core/Algorithms/SIRStringOps.h>
#include <Core/Strings/SIRString.h>

// Offset and length are relative to the supplied immutable table. No pointer is persisted.
class SIROffsetString final
{
public:
	explicit constexpr SIROffsetString() noexcept = default;

	explicit constexpr SIROffsetString( uint32_t iOffset, uint32_t nBytes ) noexcept
		: m_iOffset( iOffset ),
		  m_nBytes( nBytes )
	{
	}

	explicit SIROffsetString( const SIROffsetString& ) noexcept = default;
	explicit SIROffsetString( SIROffsetString&& ) noexcept = default;
	~SIROffsetString() noexcept = default;
	SIROffsetString& operator=( const SIROffsetString& ) noexcept = default;
	SIROffsetString& operator=( SIROffsetString&& ) noexcept = default;

	[[nodiscard]] constexpr uint32_t getOffset( void ) const noexcept
	{
		return m_iOffset;
	}

	[[nodiscard]] constexpr uint32_t getByteLength( void ) const noexcept
	{
		return m_nBytes;
	}

	[[nodiscard]] static bool tryFromBoundaries( uint32_t iBegin, uint32_t iEnd, SIROffsetString& output ) noexcept;

	[[nodiscard]] bool tryResolve( SIRStringView table, SIRStringView& view ) const noexcept
	{
		if ( !SIRStringOps::isValid( table ) || m_iOffset > table.getSize() ) {
			return false;
		}
		if ( m_nBytes > table.getSize() - m_iOffset ) {
			return false;
		}
		view = { table.getData() == nullptr ? nullptr : table.getData() + m_iOffset, m_nBytes };
		return true;
	}


	[[nodiscard]] bool tryResolveOwned( SIRStringView table, SIRStringPool& rPool, SIRString& rOutput ) const noexcept
	{
		SIRStringView view;
		return tryResolve( table, view ) && rOutput.tryAssignInPool( rPool, view );
	}

	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] static bool try_from_boundaries( uint32_t iBegin, uint32_t iEnd, SIROffsetString& output ) noexcept
	{
		return tryFromBoundaries( iBegin, iEnd, output );
	}

	[[nodiscard]] bool try_resolve( SIRStringView table, SIRStringView& view ) const noexcept
	{
		return tryResolve( table, view );
	}

private:
	uint32_t m_iOffset{};
	uint32_t m_nBytes{};
};

static_assert( sizeof( SIROffsetString ) == 8, "Offset string must remain eight bytes" );

// Four-byte catalog-relative reference; zero is a valid empty reference.
template <auto nLengthBitsValue>
class SIRPackedOffsetString final
{
	static constexpr uint32_t nLengthBits = SIRTemplateExtent<nLengthBitsValue>::template as<uint32_t>();

public:
	explicit SIRPackedOffsetString() noexcept = default;
	explicit SIRPackedOffsetString( const SIRPackedOffsetString& ) noexcept = default;
	explicit SIRPackedOffsetString( SIRPackedOffsetString&& ) noexcept = default;
	~SIRPackedOffsetString() noexcept = default;
	SIRPackedOffsetString& operator=( const SIRPackedOffsetString& ) noexcept = default;
	SIRPackedOffsetString& operator=( SIRPackedOffsetString&& ) noexcept = default;

	[[nodiscard]] constexpr uint32_t getOffset( void ) const noexcept
	{
		return m_nPacked >> nLengthBits;
	}

	[[nodiscard]] constexpr uint32_t getByteLength( void ) const noexcept
	{
		return m_nPacked & LENGTH_MASK;
	}

	[[nodiscard]] constexpr bool tryAssign( uint32_t iOffset, uint32_t nBytes ) noexcept
	{
		if ( nBytes > LENGTH_MASK || iOffset > ( UINT32_MAX >> nLengthBits ) ) {
			return false;
		}
		m_nPacked = ( iOffset << nLengthBits ) | nBytes;
		return true;
	}

	[[nodiscard]] bool tryResolve( SIRStringView table, SIRStringView& view ) const noexcept;


	[[nodiscard]] bool tryResolveOwned( SIRStringView table, SIRStringPool& rPool, SIRString& rOutput ) const noexcept
	{
		SIRStringView view;
		return tryResolve( table, view ) && rOutput.tryAssignInPool( rPool, view );
	}

	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] constexpr bool try_assign( uint32_t iOffset, uint32_t nBytes ) noexcept
	{
		return tryAssign( iOffset, nBytes );
	}

	[[nodiscard]] bool try_resolve( SIRStringView table, SIRStringView& view ) const noexcept
	{
		return tryResolve( table, view );
	}

private:
	static_assert( nLengthBits > 0 && nLengthBits < 32, "Invalid packed offset width" );
	static constexpr uint32_t LENGTH_MASK = ( uint32_t{ 1 } << nLengthBits ) - 1;
	uint32_t m_nPacked{};
};

template <auto nLengthBitsValue>
bool SIRPackedOffsetString<nLengthBitsValue>::tryResolve( SIRStringView table, SIRStringView& view ) const noexcept
{
	const SIROffsetString offset( getOffset(), getByteLength() );
	return offset.tryResolve( table, view );
}

#endif // __SIR_OFFSETSTRING_H__
