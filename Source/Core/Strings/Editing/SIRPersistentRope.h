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

#ifndef __SIR_PERSISTENTROPE_H__
#define __SIR_PERSISTENTROPE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRString.h>

// Immutable leaves and branches occupy separate pools. Six-way branch records
// have cumulative byte boundaries and fit in one 64-byte cache line. Snapshots
// are arena-scoped indices; all borrowed text and pools must outlive snapshots.
struct SIRWideRopeLeaf
{
	SIRStringView fragments[3];
	uint32_t nCount;
	uint32_t nBytes;
	uint32_t nNewlines;
	uint32_t nUtf8Starts;
};

struct SIRWideRopeBranch
{
	uint32_t iChildren[6];
	uint32_t nEnds[6];
	uint32_t nCount;
	uint32_t nHeight;
	uint32_t nNewlines;
	uint32_t nUtf8Starts;
};

struct SIRWideRopeSummary
{
	uint64_t nHash;
	uint32_t nUtf16Units;
};

struct SIRWideRopeStorage
{
	SIRWideRopeLeaf *pLeaves;
	SIRWideRopeBranch *pBranches;
	uint32_t nLeaves;
	uint32_t nBranches;
	// Optional pair of non-overlapping summary arrays, sized to the respective pools.
	SIRWideRopeSummary *pLeafSummaries{};
	SIRWideRopeSummary *pBranchSummaries{};
};

struct SIRWideRopeSnapshot
{
	uint32_t iRoot;
	uint32_t nGeneration;
};

// Single writer; snapshots may be read concurrently only after publication,
// and while pool allocation/reset are externally synchronized with readers.
// Failed edits roll back all new nodes. Reset invalidates every snapshot.
class SIRPersistentRope final
{
public:
	explicit SIRPersistentRope( const SIRWideRopeStorage& storage ) noexcept;
	explicit SIRPersistentRope( const SIRPersistentRope& ) = delete;
	explicit SIRPersistentRope( SIRPersistentRope&& ) = delete;
	~SIRPersistentRope() noexcept = default;
	SIRPersistentRope& operator=( const SIRPersistentRope& ) = delete;
	SIRPersistentRope& operator=( SIRPersistentRope&& ) = delete;
	[[nodiscard]] SIRWideRopeSnapshot empty( void ) const noexcept;
	[[nodiscard]] uint32_t getByteLength( SIRWideRopeSnapshot snapshot ) const noexcept;
	[[nodiscard]] bool tryGetByte( SIRWideRopeSnapshot snapshot, uint32_t iByte, char& nByte ) const noexcept;
	[[nodiscard]] bool tryInsert( SIRWideRopeSnapshot& snapshot, uint32_t iPosition, SIRStringView input ) noexcept;
	[[nodiscard]] bool tryErase( SIRWideRopeSnapshot& snapshot, uint32_t iPosition, uint32_t nBytes ) noexcept;
	[[nodiscard]] uint32_t getNewlineCount( SIRWideRopeSnapshot snapshot ) const noexcept;
	// Counts non-continuation bytes, exact code-point count for valid UTF-8 text.
	[[nodiscard]] uint32_t getUtf8Starts( SIRWideRopeSnapshot snapshot ) const noexcept;
	[[nodiscard]] bool tryGetSummary( SIRWideRopeSnapshot snapshot, SIRWideRopeSummary& output ) const noexcept;
	[[nodiscard]] bool tryGetLineStart( SIRWideRopeSnapshot snapshot, uint32_t iLine, uint32_t& iByte ) const noexcept;
	// Copy only reachable nodes into a distinct pool; both snapshots remain valid.
	[[nodiscard]] bool tryCompactTo( SIRWideRopeSnapshot snapshot, SIRPersistentRope& target, SIRWideRopeSnapshot& output ) const noexcept;
	[[nodiscard]] bool tryPublish( SIRWideRopeSnapshot snapshot, SIRStringPool& rPool, SIRString& rOutput ) const noexcept;
	void reset( void ) noexcept;


	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] bool try_get_byte( SIRWideRopeSnapshot snapshot, uint32_t iByte, char& nByte ) const noexcept
	{
		return tryGetByte( snapshot, iByte, nByte );
	}

	[[nodiscard]] bool try_insert( SIRWideRopeSnapshot& snapshot, uint32_t iPosition, SIRStringView input ) noexcept
	{
		return tryInsert( snapshot, iPosition, input );
	}

	[[nodiscard]] bool try_erase( SIRWideRopeSnapshot& snapshot, uint32_t iPosition, uint32_t nBytes ) noexcept
	{
		return tryErase( snapshot, iPosition, nBytes );
	}

	[[nodiscard]] bool try_get_summary( SIRWideRopeSnapshot snapshot, SIRWideRopeSummary& output ) const noexcept
	{
		return tryGetSummary( snapshot, output );
	}

	[[nodiscard]] bool try_get_line_start( SIRWideRopeSnapshot snapshot, uint32_t iLine, uint32_t& iByte ) const noexcept
	{
		return tryGetLineStart( snapshot, iLine, iByte );
	}

	[[nodiscard]] bool try_compact_to( SIRWideRopeSnapshot snapshot, SIRPersistentRope& target, SIRWideRopeSnapshot& output ) const noexcept
	{
		return tryCompactTo( snapshot, target, output );
	}

private:
	static constexpr uint32_t LEAF = 0x80000000u;
	static constexpr uint32_t Failed = UINT32_MAX;

	struct SIRNodePair
	{
		uint32_t iFirst;
		uint32_t iSecond;
	};

	void copyNode( uint32_t iNode, char *pOutput, uint32_t& riOffset ) const noexcept;
	[[nodiscard]] bool isValid( SIRWideRopeSnapshot snapshot ) const noexcept;
	[[nodiscard]] uint32_t bytes( uint32_t iNode ) const noexcept;
	[[nodiscard]] uint32_t height( uint32_t iNode ) const noexcept;
	[[nodiscard]] uint32_t newlines( uint32_t iNode ) const noexcept;
	[[nodiscard]] uint32_t utf8Starts( uint32_t iNode ) const noexcept;
	[[nodiscard]] bool hasSummaries( void ) const noexcept;
	[[nodiscard]] SIRWideRopeSummary summary( uint32_t iNode ) const noexcept;

	[[nodiscard]] uint32_t cloneNode( uint32_t iNode, SIRPersistentRope& target ) const noexcept;
	[[nodiscard]] uint32_t createLeaf( const SIRStringView *pFragments, uint32_t nCount ) noexcept;
	[[nodiscard]] uint32_t createBranch( const uint32_t *pChildren, uint32_t nCount ) noexcept;
	[[nodiscard]] SIRNodePair packLeaves( const SIRStringView *pFragments, uint32_t nCount ) noexcept;
	[[nodiscard]] SIRNodePair packBranches( const uint32_t *pChildren, uint32_t nCount ) noexcept;
	[[nodiscard]] SIRNodePair insertNode( uint32_t iNode, uint32_t iPosition, SIRStringView input ) noexcept;
	[[nodiscard]] SIRNodePair eraseNode( uint32_t iNode, uint32_t iPosition, uint32_t nBytes ) noexcept;
	[[nodiscard]] bool commit( SIRWideRopeSnapshot& snapshot, SIRNodePair pair, uint32_t nOldLeaves, uint32_t nOldBranches ) noexcept;
	SIRWideRopeStorage m_Storage;
	uint32_t m_nLeaves{};
	uint32_t m_nBranches{};
	uint32_t m_nGeneration{ 1 };
};

#endif // __SIR_PERSISTENTROPE_H__
