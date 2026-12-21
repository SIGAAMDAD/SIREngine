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

#ifndef __SIR_FROZENLOOKUPPLANE_H__
#define __SIR_FROZENLOOKUPPLANE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Memory/Storage/SIRStorageTypes.h>

// Conditionally materialize a compact search-only plane. The disabled
// specialization carries no dynamic storage or allocation requests.
template <typename T, bool bEnabled>
class SIRFrozenLookupPlane;

template <typename T>
class SIRFrozenLookupPlane<T, false>
{
public:
	explicit constexpr SIRFrozenLookupPlane( const SIRContainerAllocator * ) noexcept
	{
	}

	constexpr SIRFrozenLookupPlane( const SIRFrozenLookupPlane& ) noexcept = default;
	constexpr SIRFrozenLookupPlane( SIRFrozenLookupPlane&& ) noexcept = default;
	constexpr SIRFrozenLookupPlane& operator=( const SIRFrozenLookupPlane& ) noexcept = default;
	constexpr SIRFrozenLookupPlane& operator=( SIRFrozenLookupPlane&& ) noexcept = default;
	~SIRFrozenLookupPlane( void ) = default;

	constexpr bool resize( uint32_t ) noexcept
	{
		return true;
	}

	constexpr void set( uint32_t, const T& ) noexcept
	{
	}

	constexpr const T *data( void ) const noexcept
	{
		return nullptr;
	}

	constexpr SIRContainerFootprint footprint( void ) const noexcept
	{
		return {};
	}
};

template <typename T>
class SIRFrozenLookupPlane<T, true>
{
public:
	explicit constexpr SIRFrozenLookupPlane( const SIRContainerAllocator *pAllocator ) noexcept
		: m_items( pAllocator )
	{
	}

	SIRFrozenLookupPlane( const SIRFrozenLookupPlane& ) = default;
	SIRFrozenLookupPlane( SIRFrozenLookupPlane&& ) = default;
	SIRFrozenLookupPlane& operator=( const SIRFrozenLookupPlane& ) = default;
	SIRFrozenLookupPlane& operator=( SIRFrozenLookupPlane&& ) = default;
	~SIRFrozenLookupPlane( void ) = default;

	bool resize( uint32_t nCount )
	{
		return m_items.resize( nCount );
	}

	bool reserve( uint32_t nCount )
	{
		return m_items.reserve( nCount );
	}

	uint32_t capacity( void ) const noexcept
	{
		return m_items.capacity();
	}

	bool insert( uint32_t iIndex, const T& rValue )
	{
		const uint32_t nSize = m_items.size();
		if ( iIndex > nSize ) {
			return false;
		}
		if ( iIndex == nSize ) {
			return m_items.emplace_back( rValue );
		}
		if constexpr ( std::is_trivially_copyable<T>::value ) {
			const T staged = rValue;
			const bool eResult = m_items.resize( nSize + 1 );
			if ( !eResult ) {
				return eResult;
			}
			SIRMemoryOps::moveBytes( m_items.data() + iIndex + 1, m_items.data() + iIndex, static_cast<size_t>( nSize - iIndex ) * sizeof( T ) );
			m_items[iIndex] = staged;
			return true;
		} else {
			return m_items.insert( iIndex, rValue );
		}
	}

	bool try_erase_ordered( uint32_t iIndex ) noexcept
	{
		return m_items.try_erase_ordered( iIndex );
	}

	bool erase_range( uint32_t iIndex, uint32_t nCount ) noexcept
	{
		return m_items.erase_range( iIndex, nCount );
	}

	void clear( void ) noexcept
	{
		m_items.clear();
	}

	void shift_left( uint32_t iVacant, uint32_t iLast ) noexcept
	{
		static_assert( std::is_trivially_copyable<T>::value, "Cold-plane keys must support block relocation" );
		if ( iLast > iVacant ) {
			SIRMemoryOps::moveBytes( m_items.data() + iVacant, m_items.data() + iVacant + 1, static_cast<size_t>( iLast - iVacant ) * sizeof( T ) );
		}
	}

	void shift_right( uint32_t iFirst, uint32_t iVacant ) noexcept
	{
		static_assert( std::is_trivially_copyable<T>::value, "Cold-plane keys must support block relocation" );
		if ( iFirst < iVacant ) {
			SIRMemoryOps::moveBytes( m_items.data() + iFirst + 1, m_items.data() + iFirst, static_cast<size_t>( iVacant - iFirst ) * sizeof( T ) );
		}
	}

	T& operator[]( uint32_t iIndex ) noexcept
	{
		return m_items[iIndex];
	}

	void set( uint32_t iIndex, const T& rValue ) noexcept
	{
		m_items[iIndex] = rValue;
	}

	constexpr const T *data( void ) const noexcept
	{
		return m_items.data();
	}

	const T& operator[]( uint32_t iIndex ) const noexcept
	{
		return m_items[iIndex];
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return m_items.footprint();
	}

private:
	SIRVector<T> m_items;
};

#endif // __SIR_FROZENLOOKUPPLANE_H__
