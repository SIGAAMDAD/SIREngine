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

#ifndef __SIR_PAGEDGAPBUFFER_H__
#define __SIR_PAGEDGAPBUFFER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRString.h>

// Fixed-size pages with independent gaps. Storage and descriptors are exclusive
// caller-owned spans; input/output must not alias them. Single writer.
struct SIRPagedGapPage
{
	uint32_t iGapBegin;
	uint32_t iGapEnd;
	uint32_t iNext;
};

struct SIRPagedGapStorage
{
	char *pBytes;
	SIRPagedGapPage *pPages;
	uint32_t nPages;
	uint32_t nPageBytes;
	// Optional arrays, each nPages entries, exclusive and non-overlapping.
	uint32_t *pOrder{};
	uint32_t *pWeights{};
};

class SIRPagedGapBuffer final
{
public:
	explicit SIRPagedGapBuffer( const SIRPagedGapStorage& storage ) noexcept;
	explicit SIRPagedGapBuffer( const SIRPagedGapBuffer& ) = delete;
	explicit SIRPagedGapBuffer( SIRPagedGapBuffer&& ) = delete;
	~SIRPagedGapBuffer() noexcept = default;
	SIRPagedGapBuffer& operator=( const SIRPagedGapBuffer& ) = delete;
	SIRPagedGapBuffer& operator=( SIRPagedGapBuffer&& ) = delete;
	[[nodiscard]] uint32_t getByteLength( void ) const noexcept;
	[[nodiscard]] uint32_t getFreePages( void ) const noexcept;
	[[nodiscard]] bool tryInsert( uint32_t iPosition, SIRStringView input ) noexcept;
	[[nodiscard]] bool tryErase( uint32_t iPosition, uint32_t nBytes ) noexcept;
	[[nodiscard]] bool tryGetByte( uint32_t iPosition, char& nByte ) const noexcept;
	[[nodiscard]] bool tryCopyTo( char *pOutput, uint32_t nCapacity ) const noexcept;
	[[nodiscard]] bool tryPublish( SIRStringPool& rPool, SIRString& rOutput ) const noexcept;
	void clear( void ) noexcept;


	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] bool try_insert( uint32_t iPosition, SIRStringView input ) noexcept
	{
		return tryInsert( iPosition, input );
	}

	[[nodiscard]] bool try_erase( uint32_t iPosition, uint32_t nBytes ) noexcept
	{
		return tryErase( iPosition, nBytes );
	}

	[[nodiscard]] bool try_get_byte( uint32_t iPosition, char& nByte ) const noexcept
	{
		return tryGetByte( iPosition, nByte );
	}

	[[nodiscard]] bool try_copy_to( char *pOutput, uint32_t nCapacity ) const noexcept
	{
		return tryCopyTo( pOutput, nCapacity );
	}

private:
	static constexpr uint32_t INVALID = UINT32_MAX;
	[[nodiscard]] bool overlapsStorage( SIRStringView view ) const noexcept;
	[[nodiscard]] uint32_t length( uint32_t iPage ) const noexcept;
	[[nodiscard]] uint32_t locate( uint32_t& iPosition, uint32_t& iPrevious, uint32_t *pRank = nullptr ) const noexcept;
	[[nodiscard]] uint32_t allocateAfter( uint32_t iPrevious ) noexcept;
	[[nodiscard]] char *data( uint32_t iPage ) const noexcept;
	void moveGap( uint32_t iPage, uint32_t iPosition ) noexcept;
	void release( uint32_t iPage, uint32_t iPrevious ) noexcept;
	void rebuildIndex( void ) noexcept;
	void updateIndex( uint32_t iRank, uint32_t nAdded, uint32_t nRemoved ) noexcept;
	[[nodiscard]] uint32_t rankAt( uint32_t& iPosition ) const noexcept;
	uint32_t m_nIndexed{};
	SIRPagedGapStorage m_Storage;
	uint32_t m_iHead{ INVALID };
	uint32_t m_iFree{ INVALID };
	uint32_t m_nVirgin{};
	uint32_t m_nFree{};
	uint32_t m_nLength{};
};

#endif // __SIR_PAGEDGAPBUFFER_H__
