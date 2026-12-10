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

#ifndef __SIR_CHANNEL_EVENT_QUEUE_H__
#define __SIR_CHANNEL_EVENT_QUEUE_H__

#include <Core/SIRPCH.h>
#include <Core/Events/Queues/SIRSingleOwnerEventQueue.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Events/SIREventTypes.h>
#include <stdint.h>
#include <string.h>
#include <type_traits>

// Fixed storage; common dispatch is specialized with compile-time capacity.
template <typename TPayload, uint32_t Capacity = 256>
class SIRChannelEventQueue : public SIRSingleOwnerEventQueue<SIRChannelEventQueue<TPayload, Capacity>, TPayload>
{
public:
	using Base = SIRSingleOwnerEventQueue<SIRChannelEventQueue<TPayload, Capacity>, TPayload>;
	using typename Base::callback_t;
	static_assert( Capacity > 0, "Channel queue requires slots" );
	SIRChannelEventQueue() noexcept = default;

	bool bind( void *pContext, callback_t pCallback ) noexcept
	{
		if ( this->m_bPumping || pCallback == nullptr ) {
			return false;
		}
		this->m_pContext = pContext;
		this->m_pCallback = pCallback;
		return true;
	}

	static constexpr uint32_t capacity() noexcept
	{
		return Capacity;
	}

private:
	friend Base;

	TPayload *slots() noexcept
	{
		return m_Events;
	}

	TPayload m_Events[Capacity];
};

#endif // __SIR_CHANNEL_EVENT_QUEUE_H__
