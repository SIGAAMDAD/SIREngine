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

#ifndef __SIR_PAGETABLEPREFIXOPS_H__
#define __SIR_PAGETABLEPREFIXOPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/SIRSIMD.h>
#include <Core/Base/SIRHashOps.h>

// The reversible prefix hash is split into an implicit bucket address and
// an exact quotient. Overflow is recorded independently of the leaf ID.
class SIRPageTablePrefixOps final
{
public:
	struct Lookup
	{
		uint32_t iLeaf;
		bool bOverflow;
	};

	static SIR_FORCEINLINE Lookup find( const uint64_t *pCache, uint64_t nPrefix, uint32_t nMask, uint32_t nOverflow ) noexcept
	{
		const uint64_t nHash = SIRHashOps::singleMultiply( nPrefix );
		const uint64_t *pEntries = pCache + ( ( uint32_t( nHash ) & nMask ) << 1 );
		const uint64_t nTag = nHash & ~uint64_t( nMask );
		const uint64_t nFirst = pEntries[0];
		const uint32_t iLeaf = uint32_t( SIRSIMD::getKernels().selectPacked2( pEntries, ~uint64_t( nMask ), nTag ) ) & ( nOverflow - 1 );
		return { iLeaf, bool( ( iLeaf == 0 ) & ( ( nFirst & nOverflow ) != 0 ) ) };
	}

	static SIR_FORCEINLINE void insert( uint64_t *pCache, uint64_t nPrefix, uint32_t nMask, uint32_t iLeaf ) noexcept
	{
		const uint32_t nOverflow = ( nMask + 1 ) >> 1;
		const uint64_t nHash = SIRHashOps::singleMultiply( nPrefix );
		uint64_t *pEntries = pCache + ( ( uint32_t( nHash ) & nMask ) << 1 );
		const uint64_t nTag = nHash & ~uint64_t( nMask );
		for ( uint32_t i = 0; i < 2; ++i ) {
			if ( !( pEntries[i] & ( nOverflow - 1 ) ) || ( pEntries[i] & ~uint64_t( nMask ) ) == nTag ) {
				pEntries[i] = nTag | iLeaf | ( pEntries[i] & nOverflow );
				return;
			}
		}
		pEntries[0] |= nOverflow;
	}
};
#endif // __SIR_PAGETABLEPREFIXOPS_H__
