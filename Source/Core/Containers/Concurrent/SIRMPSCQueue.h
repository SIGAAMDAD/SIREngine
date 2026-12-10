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

#ifndef __SIR_MPSC_QUEUE_H__
#define __SIR_MPSC_QUEUE_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Containers/Detail/SIRConcurrentRingOps.h>

// Role contract: multiple producers, exactly one consumer.
// Bounded, power-of-two capacity. A failed operation may reflect contention or unavailable capacity.
template <typename T>
class SIRMPSCQueue final : public SIRConcurrentSequenceQueue<T, false>
{
public:
	explicit SIRMPSCQueue( const SIRContainerAllocator *pAllocator ) noexcept
		: SIRConcurrentSequenceQueue<T, false>( pAllocator )
	{
	}
};

#endif // __SIR_MPSC_QUEUE_H__
