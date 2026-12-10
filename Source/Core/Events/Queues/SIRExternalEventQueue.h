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

#ifndef __SIR_EXTERNAL_EVENT_QUEUE_H__
#define __SIR_EXTERNAL_EVENT_QUEUE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Events/Queues/SIRSingleOwnerEventQueue.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <type_traits>

// Caller-owned typed buffer, normally constructed in a SIR memory domain.
// init/shutdown and operations belong to one owner thread. The queue never
// allocates, deallocates or takes ownership of the supplied typed slots.
// Cold sizing is a caller policy; hot dispatch has no allocator dependency.
template <typename TPayload>
class SIRExternalEventQueue : public SIRSingleOwnerEventQueue<SIRExternalEventQueue<TPayload>, TPayload>
{
public:
	using Base = SIRSingleOwnerEventQueue<SIRExternalEventQueue<TPayload>, TPayload>;
	using typename Base::callback_t;
	SIRExternalEventQueue() noexcept = default;

	static size_t requiredStorageBytes( uint32_t nCapacity ) noexcept
	{
		if ( static_cast<size_t>( nCapacity ) > SIZE_MAX / sizeof( TPayload ) ) {
			return 0;
		}
		return static_cast<size_t>( nCapacity * sizeof( TPayload ) );
	}

	bool init( TPayload *pEvents, uint32_t nCapacity, void *pContext, callback_t pCallback ) noexcept
	{
		if ( m_pEvents != nullptr || pEvents == nullptr || nCapacity == 0 || pCallback == nullptr || m_bPumping ) {
			return false;
		}
		m_pEvents = pEvents;
		m_nCapacity = nCapacity;
		m_pContext = pContext;
		m_pCallback = pCallback;
		m_nHead = 0;
		m_nTail = 0;
		m_nCount = 0;
		return true;
	}

	bool shutdown( void ) noexcept
	{
		if ( m_bPumping ) {
			return false;
		}
		m_pEvents = nullptr;
		m_pContext = nullptr;
		m_pCallback = nullptr;
		m_nCapacity = 0;
		m_nHead = 0;
		m_nTail = 0;
		m_nCount = 0;
		return true;
	}

	uint32_t capacity( void ) const noexcept
	{
		return m_nCapacity;
	}

private:
	friend Base;

	TPayload *slots() noexcept
	{
		return m_pEvents;
	}

	TPayload *m_pEvents = nullptr;
	uint32_t m_nCapacity = 0;
	using Base::m_bPumping;
	using Base::m_nCount;
	using Base::m_nHead;
	using Base::m_nTail;
	using Base::m_pCallback;
	using Base::m_pContext;
};

#endif // __SIR_EXTERNAL_EVENT_QUEUE_H__
