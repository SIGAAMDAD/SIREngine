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

#ifndef __SIR_INTEGERHASHCAPACITY_H__
#define __SIR_INTEGERHASHCAPACITY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on


// Shared capacity policy for the narrow integer hash tables.
class SIRIntegerHashCapacity final
{
public:
	static uint32_t reserve_slots( uint32_t nCount, uint32_t nMinimum ) noexcept
	{
		if ( nCount > ( 1u << 29 ) ) {
			return 0;
		}
		while ( nMinimum / 2 < nCount ) {
			nMinimum <<= 1;
		}
		return nMinimum;
	}

	static uint32_t growth_slots( uint32_t nOld, uint32_t nSize, uint32_t nMinimum ) noexcept
	{
		if ( nOld >= ( 1u << 30 ) && nSize >= nOld / 2 ) {
			return 0;
		}
		return !nOld ? nMinimum : nSize >= nOld / 2 ? nOld * 2 : nOld;
	}
};

#endif // __SIR_INTEGERHASHCAPACITY_H__
