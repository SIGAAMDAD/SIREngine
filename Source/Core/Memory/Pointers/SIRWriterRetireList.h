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

#ifndef __SIR_WRITER_RETIRE_LIST_H__
#define __SIR_WRITER_RETIRE_LIST_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <stdint.h>
#include <stdlib.h>

// Bounded single-writer retirement storage; policies only decide eligibility.
template <typename Entry, typename Domain, typename Policy>
class SIRWriterRetireList
{
public:
	bool retire( const Entry& rEntry ) noexcept
	{
		if ( !Policy::validEntry( rEntry ) || rEntry.pDestroy == nullptr || m_nCount >= m_nCapacity ) {
			return false;
		}
		m_pEntries[m_nCount++] = rEntry;
		return true;
	}

	uint32_t collect() noexcept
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

	uint32_t pending() const noexcept
	{
		return m_nCount;
	}

private:
	friend Policy;

	SIRWriterRetireList( Domain& rDomain, Entry *pEntries, uint32_t nCapacity ) noexcept
		: m_pDomain( &rDomain ),
		  m_pEntries( pEntries ),
		  m_nCapacity( nCapacity )
	{
	}

	~SIRWriterRetireList() noexcept
	{
		if ( m_nCount != 0 ) {
			SIR_CHECK( false );
		}
	}

	SIRWriterRetireList( const SIRWriterRetireList& ) = delete;
	SIRWriterRetireList& operator=( const SIRWriterRetireList& ) = delete;

	Domain *m_pDomain;
	Entry *m_pEntries;
	uint32_t m_nCapacity;
	uint32_t m_nCount = 0;
};

#endif // __SIR_WRITER_RETIRE_LIST_H__
