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

#ifndef __SIR_ALLOCATIONTRACE_H__
#define __SIR_ALLOCATIONTRACE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/SIRMemoryManager.h>

enum class SIRAllocationTraceKind : uint8_t
{
	Allocate,
	Free
};

struct SIRAllocationTraceRecord
{
	uint64_t nId;
	uint32_t nBytes;
	uint32_t nAlignment;
	SIRMemoryDomain eDomain;
	SIRAllocationTraceKind eKind;
};

// Optional owner-local recording into caller-provided, budgeted storage.
// Never wraps; a truncated trace is marked incomplete and cannot be replayed
// as a complete allocation history. IDs identify allocations, not addresses.
class SIRAllocationTrace
{
public:
	constexpr SIRAllocationTrace( SIRAllocationTraceRecord *pRecords, uint32_t nCapacity ) noexcept;
	SIRAllocationTrace( const SIRAllocationTrace& ) = delete;
	SIRAllocationTrace& operator=( const SIRAllocationTrace& ) = delete;
	bool tryRecord( const SIRAllocationTraceRecord& rRecord ) noexcept;
	constexpr uint32_t size( void ) const noexcept;
	constexpr bool complete( void ) const noexcept;
	constexpr const SIRAllocationTraceRecord *data( void ) const noexcept;

private:
	SIRAllocationTraceRecord *m_pRecords;
	uint32_t m_nCapacity;
	uint32_t m_nSize = 0;
	bool m_bComplete = true;
};

constexpr SIRAllocationTrace::SIRAllocationTrace( SIRAllocationTraceRecord *pRecords, uint32_t nCapacity ) noexcept
	: m_pRecords( pRecords ), m_nCapacity( pRecords == nullptr ? 0 : nCapacity )
{
}

inline bool SIRAllocationTrace::tryRecord( const SIRAllocationTraceRecord& rRecord ) noexcept
{
	if ( m_nSize == m_nCapacity ) {
		m_bComplete = false;
		return false;
	}
	m_pRecords[m_nSize++] = rRecord;
	return true;
}

constexpr uint32_t SIRAllocationTrace::size( void ) const noexcept
{
	return m_nSize;
}

constexpr bool SIRAllocationTrace::complete( void ) const noexcept
{
	return m_bComplete;
}

constexpr const SIRAllocationTraceRecord *SIRAllocationTrace::data( void ) const noexcept
{
	return m_pRecords;
}

#endif // __SIR_ALLOCATIONTRACE_H__
