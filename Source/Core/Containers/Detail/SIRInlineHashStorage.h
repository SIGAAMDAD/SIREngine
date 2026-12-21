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

#ifndef __SIR_INLINEHASHSTORAGE_H__
#define __SIR_INLINEHASHSTORAGE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Detail/SIRHashProbe.h>

// Optional small-table storage. The owning flat table relocates live entries
// when moving inline storage; raw bytes must never be copied. The disabled
// specialization is empty and adds no per-object storage.
template <typename Entry, bool COMPACT, uint32_t CAPACITY>
class SIRInlineHashStorage
{
	static_assert( CAPACITY >= SIRHashProbe::MIN_CAPACITY && ( CAPACITY & ( CAPACITY - 1 ) ) == 0, "Inline hash capacity must be a power of two" );
	static_assert( CAPACITY <= 256, "Inline storage is intended for small tables" );
	static constexpr size_t CONTROL_BYTES = COMPACT ? CAPACITY / 2 : CAPACITY + ( CAPACITY >= 16 ? SIRHashProbe::MIRROR_BYTES : 0 );
	static constexpr size_t ENTRY_OFFSET = ( CONTROL_BYTES + alignof( Entry ) - 1 ) & ~( alignof( Entry ) - 1 );
	static constexpr size_t STORAGE_BYTES = ENTRY_OFFSET + size_t( CAPACITY ) * sizeof( Entry );

public:
	SIRInlineHashStorage( void ) noexcept = default;
	SIRInlineHashStorage( const SIRInlineHashStorage& ) = delete;
	SIRInlineHashStorage( SIRInlineHashStorage&& ) = delete;
	SIRInlineHashStorage& operator=( const SIRInlineHashStorage& ) = delete;
	SIRInlineHashStorage& operator=( SIRInlineHashStorage&& ) = delete;
	~SIRInlineHashStorage( void ) = default;

protected:
	bool initialize_inline( SIRHashProbe::TablePlane<Entry>& rTable, const void *pCurrent ) noexcept
	{
		if ( rTable.nCapacity > CAPACITY || owns_inline( pCurrent ) ) {
			return false;
		}
		rTable.nCapacity = CAPACITY;
		rTable.pControl = m_szStorage;
		rTable.pEntries = reinterpret_cast<Entry *>( m_szStorage + ENTRY_OFFSET );
		memset( rTable.pControl, SIRHashProbe::EMPTY, CONTROL_BYTES );
		return true;
	}

	constexpr bool owns_inline( const void *pMemory ) const noexcept
	{
		return pMemory == m_szStorage;
	}

	static constexpr size_t inline_bytes( void ) noexcept
	{
		return STORAGE_BYTES;
	}

private:
	alignas( Entry ) uint8_t m_szStorage[STORAGE_BYTES];
};

template <typename Entry, bool COMPACT>
class SIRInlineHashStorage<Entry, COMPACT, 0>
{
protected:
	constexpr bool initialize_inline( SIRHashProbe::TablePlane<Entry>&, const void * ) noexcept
	{
		return false;
	}

	constexpr bool owns_inline( const void * ) const noexcept
	{
		return false;
	}

	static constexpr size_t inline_bytes( void ) noexcept
	{
		return 0;
	}
};

#endif // __SIR_INLINEHASHSTORAGE_H__
