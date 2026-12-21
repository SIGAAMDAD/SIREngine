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

#ifndef __SIR_VIRTUALSTRINGARENA_H__
#define __SIR_VIRTUALSTRINGARENA_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRString.h>

class SIRMemorySegment;

// Single-writer arena. Explicit segments commit only touched pages. Generic
// fallback owns one allocation from the supplied allocator (default heap).
// Reset/release require all borrowers to retire; no direct OS reservation.
class SIRVirtualStringArena final
{
public:
	explicit SIRVirtualStringArena() noexcept = default;
	explicit SIRVirtualStringArena( const SIRVirtualStringArena& ) = delete;
	explicit SIRVirtualStringArena( SIRVirtualStringArena&& ) = delete;
	~SIRVirtualStringArena() noexcept;
	SIRVirtualStringArena& operator=( const SIRVirtualStringArena& ) = delete;
	SIRVirtualStringArena& operator=( SIRVirtualStringArena&& ) = delete;
	[[nodiscard]] uint32_t getUsedBytes( void ) const noexcept;
	// Generic fallback reports requested backing bytes, not allocator rounding.
	[[nodiscard]] size_t getCommittedBytes( void ) const noexcept;
	[[nodiscard]] size_t getReservedBytes( void ) const noexcept;
	[[nodiscard]] bool tryInitialize( uint32_t nCapacity ) noexcept;
	[[nodiscard]] bool try_initialize( SIRMemorySegment *pSegment, uint32_t nCapacity ) noexcept;
	[[nodiscard]] bool try_initialize( const SIRContainerAllocator *pAllocator, uint32_t nCapacity ) noexcept;
	[[nodiscard]] bool trySave( SIRStringView input, SIRStringView& output ) noexcept;
	[[nodiscard]] bool tryReset( bool bDecommit ) noexcept;
	[[nodiscard]] bool tryRelease( void ) noexcept;


	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] bool try_initialize( uint32_t nCapacity ) noexcept
	{
		return tryInitialize( nCapacity );
	}

	[[nodiscard]] bool try_save( SIRStringView input, SIRStringView& output ) noexcept
	{
		return trySave( input, output );
	}

	[[nodiscard]] bool try_reset( bool bDecommit ) noexcept
	{
		return tryReset( bDecommit );
	}

	[[nodiscard]] bool try_release( void ) noexcept
	{
		return tryRelease();
	}

private:
	bool ensureBacking( uint32_t nEnd ) noexcept;
	SIRMemorySegment *m_pSegment{};
	const SIRContainerAllocator *m_pAllocator{};
	char *m_pBytes{};
	size_t m_nReserved{};
	size_t m_nCommitted{};
	size_t m_nPage{};
	uint32_t m_nCapacity{};
	uint32_t m_nUsed{};
};

#endif // __SIR_VIRTUALSTRINGARENA_H__
