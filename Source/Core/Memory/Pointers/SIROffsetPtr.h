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

#ifndef __SIR_OFFSETPTR_H__
#define __SIR_OFFSETPTR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <stdint.h>
#include <Core/Base/SIRAssertCore.h>

// Base-relative, bounded 32-bit offset suitable for immutable cooked blobs.
// Offset 0xffffffff is null. Not a memory owner; base and blob lifetime are external.
template <typename T>
class SIROffsetPtr
{
public:
	using element_type = T;
	using pointer = const T *;

	constexpr SIROffsetPtr( void ) noexcept
		: m_nOffset( std::numeric_limits<uint32_t>::max() )
	{
	}

	constexpr explicit SIROffsetPtr( uint32_t nOffset ) noexcept
		: m_nOffset( nOffset )
	{
	}

	constexpr uint32_t getOffset( void ) const noexcept
	{
		return m_nOffset;
	}

	constexpr bool isValid( void ) const noexcept
	{
		return m_nOffset != std::numeric_limits<uint32_t>::max();
	}

	constexpr const T *resolve( const void *pBase, uint64_t nBytes ) const noexcept;

	constexpr void reset( void ) noexcept
	{
		m_nOffset = std::numeric_limits<uint32_t>::max();
	}

	constexpr uint32_t get_offset( void ) const noexcept
	{
		return getOffset();
	}

	constexpr bool is_valid( void ) const noexcept
	{
		return isValid();
	}

	constexpr explicit operator bool( void ) const noexcept
	{
		return isValid();
	}

	constexpr bool try_resolve( const void *pBase, uint64_t nBytes, const T *& rpObject ) const noexcept
	{
		rpObject = resolve( pBase, nBytes );
		return rpObject != nullptr;
	}

	const T& resolve_checked( const void *pBase, uint64_t nBytes ) const;

private:
	uint32_t m_nOffset;
};

template <typename T>
constexpr const T *SIROffsetPtr<T>::resolve( const void *pBase, uint64_t nBytes ) const noexcept
{
	if ( pBase == nullptr || !isValid() ) {
		return nullptr;
	}
	if ( static_cast<uint64_t>( m_nOffset ) > nBytes || sizeof( T ) > nBytes - m_nOffset ) {
		return nullptr;
	}
	const uintptr_t nAddress = reinterpret_cast<uintptr_t>( pBase ) + m_nOffset;
	if ( nAddress < reinterpret_cast<uintptr_t>( pBase ) || nAddress % alignof( T ) != 0 ) {
		return nullptr;
	}
	return reinterpret_cast<const T *>( nAddress );
}

template <typename T>
inline const T& SIROffsetPtr<T>::resolve_checked( const void *pBase, uint64_t nBytes ) const
{
	const T *pObject = resolve( pBase, nBytes );
	SIR_CHECK( pObject != nullptr && "SIROffsetPtr: invalid offset or blob" );
	return *pObject;
}

#endif // __SIR_OFFSETPTR_H__
