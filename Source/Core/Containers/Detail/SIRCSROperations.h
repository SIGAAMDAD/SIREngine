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

#ifndef __SIR_CSR_OPERATIONS_H__
#define __SIR_CSR_OPERATIONS_H__

#include <Core/SIRPCH.h>
#include <Core/SIMD/SIRSIMD.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Containers/Views/SIRSpan.h>
#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/Algorithms/SIRBitOps.h>

// Internal row cursor; valid only until the owning graph is edited or rebuilt.
struct SIRGraphNeighborCursor
{
	uint32_t iPosition = 0;
	uint32_t iLimit = 0;
	uint32_t iBase = 0;
	uint64_t nBits = 0;
};

// Dense vertex IDs and checked count arithmetic shared by graph representations.
class SIRCSROperations
{
public:
	static constexpr uint32_t INVALID_VERTEX = UINT32_MAX;

	static uint32_t lower_bound( const uint32_t *pValues, uint32_t nSize, uint32_t iVertex ) noexcept
	{
		return SIRAlgorithms::lowerBoundOrdered( pValues, nSize, iVertex, std::less<uint32_t>() );
	}

	// Small rows favor vector membership; sorted large rows narrow to a
	// bounded SIMD search interval. No read beyond the live row.
	static bool contains( const uint32_t *pValues, uint32_t nSize, uint32_t iVertex, bool bSorted ) noexcept
	{
		if ( bSorted ) {
			while ( nSize > 64 ) {
				const uint32_t nHalf = nSize / 2;
				if ( pValues[nHalf] < iVertex ) {
					pValues += nHalf + 1;
					nSize -= nHalf + 1;
				} else {
					nSize = nHalf + 1;
				}
			}
			return SIRSIMD::getKernels().containsU32( pValues, nSize, iVertex );
		}
		return SIRAlgorithms::findU32( pValues, nSize, iVertex ) != nSize;
	}

	template <typename T, SIRContainerGrowthPolicy Growth>
	static bool resize( SIRVector<T, Growth>& rVector, uint32_t nCount ) noexcept
	{
		const bool eResult = rVector.reserve( nCount );
		if ( !eResult ) {
			return eResult;
		}
		return rVector.resize( nCount );
	}

	static bool valid_span( const void *pData, size_t nCount ) noexcept
	{
		return nCount == 0 || pData != nullptr;
	}
};

#endif // __SIR_CSR_OPERATIONS_H__
