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

#ifndef __SIR_BTREELEAFSTORAGE_H__
#define __SIR_BTREELEAFSTORAGE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Algorithms/SIRMemoryOps.h>

#include <stdint.h>
#include <string.h>
#include <Core/Containers/Detail/SIRLifetimeOps.h>

// EBO means small-payload containers have no per-node cache overhead.
template <typename K, uint32_t nCapacity, bool bEnabled>
class SIRInlineKeyPlane
{
protected:
	void set_key( uint32_t, const K& ) noexcept
	{
	}

	void shift_keys( uint32_t, uint32_t, uint32_t ) noexcept
	{
	}

	void copy_keys_from( const SIRInlineKeyPlane&, uint32_t, uint32_t, uint32_t ) noexcept
	{
	}
};

template <typename K, uint32_t nCapacity>
class SIRInlineKeyPlane<K, nCapacity, true>
{
protected:
	void set_key( uint32_t iIndex, const K& rKey ) noexcept
	{
		m_szKeys[iIndex] = rKey;
	}

	void shift_keys( uint32_t iTarget, uint32_t iSource, uint32_t nCount ) noexcept
	{
		SIRMemoryOps::moveBytes( m_szKeys + iTarget, m_szKeys + iSource, static_cast<size_t>( nCount ) * sizeof( K ) );
	}

	void copy_keys_from( const SIRInlineKeyPlane& rOther, uint32_t iTarget, uint32_t iSource, uint32_t nCount ) noexcept
	{
		SIRMemoryOps::copyBytes( m_szKeys + iTarget, rOther.m_szKeys + iSource, static_cast<size_t>( nCount ) * sizeof( K ) );
	}

	constexpr const K *keys( void ) const noexcept
	{
		return m_szKeys;
	}

	K m_szKeys[nCapacity]{};
};

// A gap consists solely of unconstructed slots between two live runs.
// Move it using contiguous relocation, preserving every live object lifetime.
class SIRGapStorageOps final
{
public:
	template <typename T>
	static void move( T *pStorage, uint32_t iOld, uint32_t iNew, uint32_t nGap ) noexcept
	{
		if ( iOld == iNew || nGap == 0 ) {
			return;
		}
		if constexpr ( std::is_trivially_copyable<T>::value ) {
			if ( iNew < iOld ) {
				SIRMemoryOps::moveBytes( pStorage + iNew + nGap, pStorage + iNew, size_t( iOld - iNew ) * sizeof( T ) );
			} else {
				SIRMemoryOps::moveBytes( pStorage + iOld, pStorage + iOld + nGap, size_t( iNew - iOld ) * sizeof( T ) );
			}
		} else if ( iNew < iOld ) {
			for ( uint32_t iSource = iOld; iSource > iNew; ) {
				--iSource;
				SIRLifetimeOps<T>::relocate( pStorage + iSource + nGap, pStorage + iSource, 1 );
				SIRLifetimeOps<T>::destroy_source_after_relocate( pStorage + iSource, 1 );
			}
		} else {
			for ( uint32_t iDestination = iOld; iDestination < iNew; ++iDestination ) {
				SIRLifetimeOps<T>::relocate( pStorage + iDestination, pStorage + iDestination + nGap, 1 );
				SIRLifetimeOps<T>::destroy_source_after_relocate( pStorage + iDestination + nGap, 1 );
			}
		}
	}
};

template <bool ENABLED>
class SIRGapStoragePosition
{
protected:
	constexpr uint32_t gap_position( uint32_t nCount ) const noexcept
	{
		return nCount;
	}

	constexpr void set_gap_position( uint32_t ) noexcept
	{
	}
};

template <>
class SIRGapStoragePosition<true>
{
protected:
	constexpr uint32_t gap_position( uint32_t ) const noexcept
	{
		return m_iGap;
	}

	constexpr void set_gap_position( uint32_t iGap ) noexcept
	{
		m_iGap = iGap;
	}

private:
	uint32_t m_iGap = 0;
};

#endif // __SIR_BTREELEAFSTORAGE_H__
