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

#ifndef __SIR_MPMCQUEUE_H__
#define __SIR_MPMCQUEUE_H__

#include <Core/SIRPCH.h>
#include <Core/Containers/Detail/SIRConcurrentSequenceQueue.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on


// Role contract: multiple producers, multiple consumers.
// Bounded, power-of-two capacity. A failed operation may reflect contention or unavailable capacity.
template <typename T>
class SIRMPMCQueue final : public SIRConcurrentSequenceQueue<T, true>
{
public:
	explicit SIRMPMCQueue( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: SIRConcurrentSequenceQueue<T, true>( pAllocator )
	{
	}
	SIRMPMCQueue( const SIRMPMCQueue& ) = delete;
	SIRMPMCQueue& operator=( const SIRMPMCQueue& ) = delete;
	SIRMPMCQueue( SIRMPMCQueue&& ) = delete;
	SIRMPMCQueue& operator=( SIRMPMCQueue&& ) = delete;
	~SIRMPMCQueue( void ) = default;

};

#endif // __SIR_MPMCQUEUE_H__
