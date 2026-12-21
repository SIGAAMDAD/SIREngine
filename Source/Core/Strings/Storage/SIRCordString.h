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

#ifndef __SIR_CORDSTRING_H__
#define __SIR_CORDSTRING_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRString.h>
#include <Core/Strings/Storage/SIRSharedString.h>
#include <Core/Strings/Storage/SIRSegmentedText.h>

// Bounded circular sequence of shared immutable chunks. The caller provides an array
// of default-constructed, exclusively reserved SIRSharedString slots for the cord lifetime.
// Append/prepend share bytes, never flatten or move existing chunks. Single writer.
class SIRCordEditor final
{
public:
	explicit SIRCordEditor( void ) noexcept;
	explicit SIRCordEditor( SIRSharedString *pSlots, uint32_t nCapacity ) noexcept;
	explicit SIRCordEditor( const SIRCordEditor& ) = delete;
	explicit SIRCordEditor( SIRCordEditor&& ) = delete;
	~SIRCordEditor() noexcept;
	SIRCordEditor& operator=( const SIRCordEditor& ) = delete;
	SIRCordEditor& operator=( SIRCordEditor&& ) = delete;

	[[nodiscard]] uint32_t getByteLength( void ) const noexcept;
	[[nodiscard]] uint32_t getChunkCount( void ) const noexcept;
	[[nodiscard]] bool tryGetChunk( uint32_t iChunk, SIRStringView& view ) const noexcept;
	[[nodiscard]] bool tryAppend( const SIRSharedString& chunk ) noexcept;
	// Optional caller-owned exclusive array of nCapacity uint32_t entries.
	[[nodiscard]] bool tryEnableIndex( uint32_t *pIndex, uint32_t nEntries ) noexcept;
	[[nodiscard]] bool tryAppendOwned( SIRSharedString& chunk ) noexcept;
	[[nodiscard]] bool tryGetByte( uint32_t iByte, char& nByte ) const noexcept;
	[[nodiscard]] bool tryPrepend( const SIRSharedString& chunk ) noexcept;
	[[nodiscard]] bool tryCopyTo( char *pszOutput, uint32_t nCapacity ) const noexcept;
	[[nodiscard]] bool tryPublish( SIRStringPool& rPool, SIRString& rOutput ) const noexcept;
	[[nodiscard]] bool tryPopFront( void ) noexcept;
	[[nodiscard]] bool tryPopBack( void ) noexcept;
	void clear( void ) noexcept;


	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] bool try_get_chunk( uint32_t iChunk, SIRStringView& view ) const noexcept
	{
		return tryGetChunk( iChunk, view );
	}

	[[nodiscard]] bool try_append( const SIRSharedString& chunk ) noexcept
	{
		return tryAppend( chunk );
	}

	[[nodiscard]] bool try_enable_index( uint32_t *pIndex, uint32_t nEntries ) noexcept
	{
		return tryEnableIndex( pIndex, nEntries );
	}

	[[nodiscard]] bool try_append_owned( SIRSharedString& chunk ) noexcept
	{
		return tryAppendOwned( chunk );
	}

	[[nodiscard]] bool try_get_byte( uint32_t iByte, char& nByte ) const noexcept
	{
		return tryGetByte( iByte, nByte );
	}

	[[nodiscard]] bool try_prepend( const SIRSharedString& chunk ) noexcept
	{
		return tryPrepend( chunk );
	}

	[[nodiscard]] bool try_copy_to( char *pszOutput, uint32_t nCapacity ) const noexcept
	{
		return tryCopyTo( pszOutput, nCapacity );
	}

	[[nodiscard]] bool try_pop_front( void ) noexcept
	{
		return tryPopFront();
	}

	[[nodiscard]] bool try_pop_back( void ) noexcept
	{
		return tryPopBack();
	}

private:
	[[nodiscard]] uint32_t indexOf( uint32_t iChunk ) const noexcept;
	[[nodiscard]] bool tryInsert( const SIRSharedString& chunk, bool bPrepend ) noexcept;
	void updateIndex( uint32_t iSlot, uint32_t nBytes, bool bRemove ) noexcept;
	[[nodiscard]] uint32_t prefixBytes( uint32_t nSlots ) const noexcept;
	[[nodiscard]] uint32_t indexedSlot( uint32_t& iByte ) const noexcept;

	SIRSharedString m_Inline[2];
	uint32_t *m_pIndex{};
	SIRSharedString *m_pSlots;
	uint32_t m_nCapacity;
	uint32_t m_iHead{};
	uint32_t m_nCount{};
	uint32_t m_nLength{};
};

// Published cord values are scoped, immutable segmented records. The base
// performs transactional copy-on-write edits; chunks share physical blocks.
class SIRCordString final : public SIRString
{
public:
	SIRCordString( const SIRCordString& rOther ) = default;
	SIRCordString( SIRCordString&& rOther ) noexcept = default;
	SIRCordString& operator=( const SIRCordString& rOther ) = default;
	SIRCordString& operator=( SIRCordString&& rOther ) noexcept = default;
	~SIRCordString( void ) noexcept = default;

	static bool try_clone_construct( SIRCordString *pDestination, const SIRCordString& rSource ) noexcept
	{
		return tryCloneOwner( pDestination, rSource );
	}

	using SIRString::operator=;
	explicit SIRCordString( void ) noexcept;
	explicit SIRCordString( SIRStringPool& rPool, uint32_t nChunks = 4096 ) noexcept;
	uint32_t getChunkCount( void ) const noexcept;
	bool tryGetChunk( uint32_t iChunk, SIRStringView& rView ) const noexcept;
	using SIRString::tryAppend;
	bool tryAppendOwned( SIRSharedString& rChunk ) noexcept;
	bool tryPrepend( const SIRSharedString& rChunk ) noexcept;
	bool tryPopFront( void ) noexcept;
	bool tryPopBack( void ) noexcept;
	bool try_get_chunk( uint32_t iChunk, SIRStringView& rView ) const noexcept { return tryGetChunk( iChunk, rView ); }
	bool try_append_owned( SIRSharedString& rChunk ) noexcept { return tryAppendOwned( rChunk ); }
	bool try_prepend( const SIRSharedString& rChunk ) noexcept { return tryPrepend( rChunk ); }
	// Chunk removal is distinct from the inherited single-byte try_pop_back().
	bool try_pop_front_chunk( void ) noexcept { return tryPopFront(); }
	bool try_pop_front( void ) noexcept { return tryPopFront(); }
	bool try_pop_back_chunk( void ) noexcept { return tryPopBack(); }
};

#endif // __SIR_CORDSTRING_H__
