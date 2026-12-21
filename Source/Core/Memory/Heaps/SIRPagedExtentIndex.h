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

#ifndef __SIR_PAGEDEXTENTINDEX_H__
#define __SIR_PAGEDEXTENTINDEX_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

class SIRMemorySegment;

// B+ size index. Inner nodes contain inclusive maximum keys; leaves contain
// stable extent IDs. Storage is provisioned before a heap can add extents.
class SIRPagedExtentIndex
{
public:
	static constexpr uint32_t INVALID = UINT32_MAX;
	static uint64_t getRequiredMetadataBytes( uint32_t nEntries );
	bool init( SIRMemorySegment *pSegment, uint32_t nEntries );
	bool reserve( uint32_t nEntries );
	bool shutdown( void );
	void reset( void );
	void insert( uint64_t nKey, uint32_t nValue );
	void remove( uint64_t nKey );

	struct Cursor
	{
		uint32_t nNode = INVALID;
		uint32_t nPosition = 0;
	};

	uint32_t lowerBound( uint64_t nKey ) const;
	uint32_t lowerBound( uint64_t nKey, Cursor& cursor ) const;
	uint32_t next( Cursor& cursor ) const;
	uint32_t last( void ) const;

private:
	static constexpr uint32_t FANOUT = 16;
	static constexpr uint32_t MINIMUM = FANOUT / 2;
	static constexpr uint32_t PAGE_NODES = 16;

	struct alignas( 64 ) Node
	{
		uint64_t nKeys[FANOUT + 1];
		uint32_t nValues[FANOUT + 1];
		uint32_t nParent;
		uint32_t nCount;
		bool bLeaf;
	};

	Node& node( uint32_t nIndex ) const;
	uint32_t acquire( bool bLeaf, uint32_t nParent );
	void recycle( uint32_t nIndex );
	uint32_t leafFor( uint64_t nKey ) const;
	uint32_t position( const Node& entry, uint64_t nKey ) const;
	uint32_t childPosition( const Node& parent, uint32_t nChild ) const;
	void insertEntry( Node& entry, uint32_t nPosition, uint64_t nKey, uint32_t nValue );
	void eraseEntry( Node& entry, uint32_t nPosition );
	void updateParents( uint32_t nIndex );
	void split( uint32_t nIndex );
	void repair( uint32_t nIndex );

	SIRMemorySegment *m_pSegment = nullptr;
	Node **m_pPages = nullptr;
	uint32_t m_nCapacity = 0;
	uint32_t m_nProvisioned = 0;
	uint32_t m_nNext = 0;
	uint32_t m_nFree = INVALID;
	uint32_t m_nRoot = INVALID;
};

#endif // __SIR_PAGEDEXTENTINDEX_H__
