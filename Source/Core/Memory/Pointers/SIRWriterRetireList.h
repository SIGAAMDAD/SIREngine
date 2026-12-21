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

#ifndef __SIR_WRITERRETIRELIST_H__
#define __SIR_WRITERRETIRELIST_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRAssertCore.h>

#include <stdint.h>
#include <stdlib.h>

// Bounded single-writer retirement storage; policies only decide eligibility.
template <typename Entry, typename Domain, typename Policy>
class SIRWriterRetireList
{
public:
	constexpr bool retire( const Entry& rEntry ) noexcept;

	uint32_t collect() noexcept;

	constexpr uint32_t pending() const noexcept
	{
		return m_nCount;
	}

	constexpr bool try_retire( const Entry& rEntry ) noexcept
	{
		return retire( rEntry );
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nCount;
	}

	constexpr uint32_t capacity( void ) const noexcept
	{
		return m_nCapacity;
	}

	constexpr uint32_t remaining_capacity( void ) const noexcept
	{
		return m_nCapacity - m_nCount;
	}

	constexpr bool empty( void ) const noexcept
	{
		return m_nCount == 0;
	}

	constexpr bool full( void ) const noexcept
	{
		return m_nCount == m_nCapacity;
	}

private:
	friend Policy;

	constexpr SIRWriterRetireList( Domain& rDomain, Entry *pEntries, uint32_t nCapacity ) noexcept
		: m_pDomain( &rDomain ),
		  m_pEntries( pEntries ),
		  m_nCapacity( pEntries != nullptr ? nCapacity : 0 )
	{
	}

	~SIRWriterRetireList()
	{
		if ( m_nCount != 0 ) {
			SIR_CHECK( false && "SIRWriterRetireList: pending entries at destruction" );
		}
	}

	SIRWriterRetireList( const SIRWriterRetireList& ) = delete;
	SIRWriterRetireList& operator=( const SIRWriterRetireList& ) = delete;

	Domain *m_pDomain;
	Entry *m_pEntries;
	uint32_t m_nCapacity;
	uint32_t m_nCount = 0;
};

template <typename Entry, typename Domain, typename Policy>
constexpr bool SIRWriterRetireList<Entry, Domain, Policy>::retire( const Entry& rEntry ) noexcept
{
	if ( !Policy::validEntry( rEntry ) || rEntry.pDestroy == nullptr || m_nCount >= m_nCapacity ) {
		return false;
	}
	m_pEntries[m_nCount++] = rEntry;
	return true;
}

template <typename Entry, typename Domain, typename Policy>
inline uint32_t SIRWriterRetireList<Entry, Domain, Policy>::collect() noexcept
{
	uint32_t nCollected = 0;
	uint32_t iEntry = 0;
	while ( iEntry < m_nCount ) {
		const Entry entry = m_pEntries[iEntry];
		if ( !Policy::eligible( *m_pDomain, entry ) ) {
			++iEntry;
			continue;
		}
		m_pEntries[iEntry] = m_pEntries[--m_nCount];
		entry.pDestroy( entry.pContext, Policy::object( entry ) );
		++nCollected;
	}
	return nCollected;
}

#endif // __SIR_WRITERRETIRELIST_H__
