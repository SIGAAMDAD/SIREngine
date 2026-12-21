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

#ifndef __SIR_CONCURRENTDIRECTSPARSESET16_H__
#define __SIR_CONCURRENTDIRECTSPARSESET16_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Detail/SIRConcurrentDirectSparseStorage.h>

// Direct-index storage with an atomic 32-bit slot and 16-bit value.
class SIRConcurrentDirectSparseSet16 : public SIRConcurrentDirectSparseStorage<uint16_t, uint32_t>
{
public:
	explicit SIRConcurrentDirectSparseSet16( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: SIRConcurrentDirectSparseStorage<uint16_t, uint32_t>( pAllocator )
	{
	}
	SIRConcurrentDirectSparseSet16( const SIRConcurrentDirectSparseSet16& ) = delete;
	SIRConcurrentDirectSparseSet16& operator=( const SIRConcurrentDirectSparseSet16& ) = delete;
	SIRConcurrentDirectSparseSet16( SIRConcurrentDirectSparseSet16&& ) = delete;
	SIRConcurrentDirectSparseSet16& operator=( SIRConcurrentDirectSparseSet16&& ) = delete;
	~SIRConcurrentDirectSparseSet16( void ) = default;

};

#endif // __SIR_CONCURRENTDIRECTSPARSESET16_H__
