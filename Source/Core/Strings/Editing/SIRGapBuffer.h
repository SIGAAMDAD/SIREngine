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

#ifndef __SIR_GAPBUFFER_H__
#define __SIR_GAPBUFFER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRString.h>

class SIRMemorySegment;

// Single-writer bounded editor buffer over caller-owned or budgeted memory. Logical text is
// split around a movable gap. Input/output must not overlap backing storage.
class SIRGapBuffer final
{
public:
	explicit SIRGapBuffer() noexcept;
	explicit SIRGapBuffer( char *pStorage, uint32_t nCapacity ) noexcept;
	explicit SIRGapBuffer( const SIRGapBuffer& ) = delete;
	explicit SIRGapBuffer( SIRGapBuffer&& ) = delete;
	~SIRGapBuffer() noexcept;
	SIRGapBuffer& operator=( const SIRGapBuffer& ) = delete;
	SIRGapBuffer& operator=( SIRGapBuffer&& ) = delete;

	[[nodiscard]] uint32_t getByteLength( void ) const noexcept;
	[[nodiscard]] SIRStringView getPrefix( void ) const noexcept;
	[[nodiscard]] SIRStringView getSuffix( void ) const noexcept;
	[[nodiscard]] uint32_t getGapSize( void ) const noexcept;
	[[nodiscard]] bool tryGetByte( uint32_t iByte, char& nByte ) const noexcept;
	[[nodiscard]] bool tryInsert( uint32_t iPosition, SIRStringView view ) noexcept;
	[[nodiscard]] bool tryErase( uint32_t iPosition, uint32_t nBytes ) noexcept;
	[[nodiscard]] bool tryCopyTo( char *pszOutput, uint32_t nCapacity ) const noexcept;
	[[nodiscard]] bool tryPublish( SIRStringPool& rPool, SIRString& rOutput ) const noexcept;
	// Compatibility entry point now uses the default general heap.
	[[nodiscard]] bool tryInitializeVirtual( uint32_t nCapacity ) noexcept;
	[[nodiscard]] bool try_initialize( const SIRContainerAllocator *pAllocator, uint32_t nCapacity ) noexcept;
	[[nodiscard]] bool try_initialize( SIRMemorySegment *pSegment, uint32_t nCapacity ) noexcept;
	[[nodiscard]] bool try_release( void ) noexcept;
	[[nodiscard]] uint32_t size( void ) const noexcept { return getByteLength(); }
	[[nodiscard]] bool empty( void ) const noexcept { return size() == 0; }
	[[nodiscard]] uint32_t capacity( void ) const noexcept { return m_nCapacity; }
	void clear( void ) noexcept;


	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] bool try_get_byte( uint32_t iByte, char& nByte ) const noexcept
	{
		return tryGetByte( iByte, nByte );
	}

	[[nodiscard]] bool try_insert( uint32_t iPosition, SIRStringView view ) noexcept
	{
		return tryInsert( iPosition, view );
	}

	[[nodiscard]] bool try_erase( uint32_t iPosition, uint32_t nBytes ) noexcept
	{
		return tryErase( iPosition, nBytes );
	}

	[[nodiscard]] bool try_copy_to( char *pszOutput, uint32_t nCapacity ) const noexcept
	{
		return tryCopyTo( pszOutput, nCapacity );
	}

	[[nodiscard]] bool try_initialize_virtual( uint32_t nCapacity ) noexcept
	{
		return tryInitializeVirtual( nCapacity );
	}

private:
	void moveGap( uint32_t iPosition ) noexcept;

	SIRMemorySegment *m_pSegment{};
	const SIRContainerAllocator *m_pAllocator{};
	size_t m_nBackingBytes{};
	char *m_pStorage;
	uint32_t m_nCapacity;
	uint32_t m_iGapBegin{};
	uint32_t m_iGapEnd;
};

#endif // __SIR_GAPBUFFER_H__
