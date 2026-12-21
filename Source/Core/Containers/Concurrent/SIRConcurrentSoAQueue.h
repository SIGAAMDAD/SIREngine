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

#ifndef __SIR_CONCURRENTSOAQUEUE_H__
#define __SIR_CONCURRENTSOAQUEUE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Threading/SIRThread.h>
#include <Core/Containers/Detail/SIRConcurrentSequenceQueue.h>

// Separate sequence and value planes preserve the SoA allocation geometry.
// Claim, publication and retirement use the same protocol as MPSC/MPMC.
template <typename T, bool bMultipleConsumers>
class SIRConcurrentSoAQueue : public SIRConcurrentSequenceQueue<T, bMultipleConsumers, true>
{
public:
	explicit SIRConcurrentSoAQueue( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: SIRConcurrentSequenceQueue<T, bMultipleConsumers, true>( pAllocator )
	{
	}
	SIRConcurrentSoAQueue( const SIRConcurrentSoAQueue& ) = delete;
	SIRConcurrentSoAQueue& operator=( const SIRConcurrentSoAQueue& ) = delete;
	SIRConcurrentSoAQueue( SIRConcurrentSoAQueue&& ) = delete;
	SIRConcurrentSoAQueue& operator=( SIRConcurrentSoAQueue&& ) = delete;
	~SIRConcurrentSoAQueue( void ) = default;

};

#endif // __SIR_CONCURRENTSOAQUEUE_H__
