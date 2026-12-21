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

#ifndef __SIR_ARENASTRING_H__
#define __SIR_ARENASTRING_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRString.h>
#include <Core/Strings/Storage/SIROffsetString.h>
#include <atomic>

class SIRStringArena;

// Owning scoped arena string. The scoped pool supplies the backing arena.
class SIRArenaString final : public SIRString
{
public:
	SIRArenaString( const SIRArenaString& rOther ) = default;
	SIRArenaString( SIRArenaString&& rOther ) noexcept = default;
	SIRArenaString& operator=( const SIRArenaString& rOther ) = default;
	SIRArenaString& operator=( SIRArenaString&& rOther ) noexcept = default;
	~SIRArenaString( void ) noexcept = default;

	static bool try_clone_construct( SIRArenaString *pDestination, const SIRArenaString& rSource ) noexcept
	{
		return tryCloneOwner( pDestination, rSource );
	}

	using SIRString::operator=;
	explicit SIRArenaString( void ) noexcept;
	explicit SIRArenaString( SIRStringPool& rPool ) noexcept;
};

// Caller owns one contiguous character span. Single writer. No per-string allocation.
class SIRStringArena final
{
public:
	explicit SIRStringArena( char *pStorage, uint32_t nCapacity ) noexcept;
	explicit SIRStringArena( SIRStringPool& rPool ) noexcept;
	explicit SIRStringArena( const SIRStringArena& ) = delete;
	explicit SIRStringArena( SIRStringArena&& ) = delete;
	~SIRStringArena() noexcept = default;

	SIRStringArena& operator=( const SIRStringArena& ) = delete;
	SIRStringArena& operator=( SIRStringArena&& ) = delete;

	[[nodiscard]] uint32_t getUsedBytes( void ) const noexcept;
	[[nodiscard]] bool trySave( SIRStringView view, SIRArenaString& output ) noexcept;
	[[nodiscard]] bool trySaveRelative( SIRStringView view, SIROffsetString& output ) noexcept;
	[[nodiscard]] SIRStringView getTable( void ) const noexcept;
	[[nodiscard]] bool tryGenerate( uint32_t nBytes, void ( *pfnWrite )( char *, uint32_t ) noexcept, SIRArenaString& output ) noexcept;
	[[nodiscard]] bool tryReset( void ) noexcept;
	void reset( void ) noexcept;


	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] bool try_save( SIRStringView view, SIRArenaString& output ) noexcept
	{
		return trySave( view, output );
	}

	[[nodiscard]] bool try_save_relative( SIRStringView view, SIROffsetString& output ) noexcept
	{
		return trySaveRelative( view, output );
	}

	[[nodiscard]] bool try_generate( uint32_t nBytes, void ( *pfnWrite )( char *, uint32_t ) noexcept, SIRArenaString& output ) noexcept
	{
		return tryGenerate( nBytes, pfnWrite, output );
	}

private:
	SIRStringPool *m_pPool = nullptr;
	char *m_pStorage = nullptr;
	uint32_t m_nCapacity = 0;
	uint32_t m_nUsed{};
};

// Caller provides a persistent backing span. Slabs are disjoint and exclusively
// assigned to one writer. Reset is legal only after every slab reader/writer retires.
struct SIRStringArenaSlab
{
	char *pBytes;
	uint32_t nCapacity;
};

class SIRStringArenaSlabSource final
{
public:
	explicit SIRStringArenaSlabSource( char *pStorage, uint32_t nCapacity ) noexcept;
	explicit SIRStringArenaSlabSource( const SIRStringArenaSlabSource& ) = delete;
	explicit SIRStringArenaSlabSource( SIRStringArenaSlabSource&& ) = delete;
	~SIRStringArenaSlabSource() noexcept = default;

	SIRStringArenaSlabSource& operator=( const SIRStringArenaSlabSource& ) = delete;
	SIRStringArenaSlabSource& operator=( SIRStringArenaSlabSource&& ) = delete;

	[[nodiscard]] bool tryAcquire( uint32_t nBytes, SIRStringArenaSlab& slab ) noexcept;
	void reset( void ) noexcept;


	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] bool try_acquire( uint32_t nBytes, SIRStringArenaSlab& slab ) noexcept
	{
		return tryAcquire( nBytes, slab );
	}

private:
	char *m_pStorage;
	uint32_t m_nCapacity;
	std::atomic<uint32_t> m_nUsed{};
};

#endif // __SIR_ARENASTRING_H__
