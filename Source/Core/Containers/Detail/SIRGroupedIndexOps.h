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

#ifndef __SIR_GROUPEDINDEXOPS_H__
#define __SIR_GROUPEDINDEXOPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Containers/Sequences/SIRVectorAppendWriter.h>

class SIRGroupedIndexOps final
{
public:
	template <typename Entry, typename Key, Key Entry::*Member, typename Less>
	struct EntryLess
	{
		const Less& rLess;

		constexpr bool operator()( const Entry& rLeft, const Entry& rRight ) const
		{
			return rLess( rLeft.*Member, rRight.*Member );
		}
	};

	template <typename Entry, typename Key, Key Entry::*Member, typename Less>
	static bool copy_sort( SIRVector<Entry>& rSorted, const Entry *pEntries, uint32_t nCount, const Less& rLess )
	{
		SIRVectorAppendWriter<Entry> writer( rSorted );
		bool eResult = writer.try_begin_append( nCount );
		if ( !eResult ) {
			return eResult;
		}
		writer.append_range_reserved( pEntries, nCount );
		eResult = writer.commit();
		if ( !eResult ) {
			return eResult;
		}
		SIRAlgorithms::sort( rSorted.data(), rSorted.size(), EntryLess<Entry, Key, Member, Less>{ rLess } );
		return true;
	}

	template <typename Entry, typename Key, typename Value, Key Entry::*KeyMember, Value Entry::*ValueMember, typename Less>
	static bool append_sorted( const Entry *pEntries,
		uint32_t nCount,
		SIRVector<Key>& rKeys,
		SIRVector<uint32_t>& rOffsets,
		SIRVector<Value>& rValues,
		const Less& rLess )
	{
		// Outputs are fresh staged planes. Count distinct groups before allocation
		// so the key directory is proportional to keys, not the value population.
		uint32_t nDistinct = 0;
		for ( uint32_t iEntry = 0; iEntry < nCount; ++iEntry ) {
			if ( iEntry == 0 || rLess( pEntries[iEntry - 1].*KeyMember, pEntries[iEntry].*KeyMember ) ) {
				++nDistinct;
			}
		}
		if ( nDistinct == UINT32_MAX ) {
			return false;
		}
		bool eResult = rKeys.reserve( nDistinct );
		if ( !eResult ) {
			return eResult;
		}
		eResult = rOffsets.reserve( nDistinct + 1 );
		if ( !eResult ) {
			return eResult;
		}
		eResult = rValues.reserve( nCount );
		if ( !eResult ) {
			return eResult;
		}
		SIRVectorAppendWriter<Key> keyWriter( rKeys );
		SIRVectorAppendWriter<uint32_t> offsetWriter( rOffsets );
		SIRVectorAppendWriter<Value> valueWriter( rValues );
		eResult = keyWriter.try_begin_append( nDistinct );
		if ( !eResult ) {
			return eResult;
		}
		eResult = offsetWriter.try_begin_append( nDistinct + 1 );
		if ( !eResult ) {
			return eResult;
		}
		eResult = valueWriter.try_begin_append( nCount );
		if ( !eResult ) {
			return eResult;
		}
		for ( uint32_t iEntry = 0; iEntry < nCount; ++iEntry ) {
			const Entry& rEntry = pEntries[iEntry];
			if ( iEntry == 0 || rLess( pEntries[iEntry - 1].*KeyMember, rEntry.*KeyMember ) ) {
				keyWriter.emplace_next_reserved( rEntry.*KeyMember );
				offsetWriter.emplace_next_reserved( iEntry );
			}
			valueWriter.emplace_next_reserved( rEntry.*ValueMember );
		}
		offsetWriter.emplace_next_reserved( nCount );
		eResult = keyWriter.commit();
		if ( !eResult ) {
			return eResult;
		}
		eResult = offsetWriter.commit();
		if ( !eResult ) {
			return eResult;
		}
		return valueWriter.commit();
	}

	template <typename Key, typename Value, typename Less>
	static bool find( const SIRVector<Key>& rKeys,
		const SIRVector<uint32_t>& rOffsets,
		const SIRVector<Value>& rValues,
		const Key& rKey,
		const Value **ppValues,
		uint32_t *pCount,
		const Less& rLess )
	{
		if ( ppValues == nullptr || pCount == nullptr ) {
			return false;
		}
		const uint32_t iGroup = SIRAlgorithms::boundRange( rKeys.data(), 0, rKeys.size(), rKey, rLess );
		if ( iGroup == rKeys.size() || rLess( rKey, rKeys[iGroup] ) ) {
			return false;
		}
		*ppValues = rValues.data() + rOffsets[iGroup];
		*pCount = rOffsets[iGroup + 1] - rOffsets[iGroup];
		return true;
	}
};

#endif // __SIR_GROUPEDINDEXOPS_H__
