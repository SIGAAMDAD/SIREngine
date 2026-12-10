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

#ifndef __SIR_CORE_EVENT_TYPES_H__
#define __SIR_CORE_EVENT_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <stdint.h>

struct SIRSubscriptionHandle
{
	const void *pOwner;
	uint64_t nToken;

	constexpr bool isValid( void ) const noexcept
	{
		return pOwner != nullptr && nToken != 0;
	}
};

// Compact, eight-byte resource locator. Generation belongs to the owning
// subsystem, which validates it at the point of consumption.
struct SIRCompactEventRef
{
	uint32_t nSlot;
	uint32_t nGeneration;

	constexpr bool isValid( void ) const noexcept
	{
		return nSlot != 0 && nGeneration != 0;
	}
};

struct SIREventHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;

	constexpr bool isValid( void ) const noexcept
	{
		return nSlot != 0 && nGeneration != 0;
	}
};

struct SIREventScheduleHandle
{
	const void *pOwner;
	uint32_t nSlot;
	uint32_t nGeneration;

	constexpr bool isValid( void ) const noexcept
	{
		return pOwner != nullptr && nSlot != 0 && nGeneration != 0;
	}
};

class SIREventTimerOps
{
public:
	static bool validTiming( uint64_t nNow, uint64_t nDelay, uint64_t nInterval ) noexcept
	{
		return nNow <= UINT64_MAX - nDelay && ( nInterval == 0 || nDelay != 0 );
	}

	static void advanceGeneration( uint32_t& nGeneration ) noexcept
	{
		if ( ++nGeneration == 0 ) {
			++nGeneration;
		}
	}

	template <typename Slot, typename Payload, typename Callback>
	static void assign( Slot& rSlot, const Payload& rPayload, Callback pCallback, void *pContext ) noexcept
	{
		rSlot.payload = rPayload;
		rSlot.pContext = pContext;
		rSlot.pCallback = pCallback;
	}
};

enum class SIREventPriority : uint8_t
{
	EventPriorityVeryLow = 0,
	EventPriorityLow = 1,
	EventPriorityNormal = 2,
	EventPriorityHigh = 3,
	EventPriorityVeryHigh = 4,
	EventPriorityCritical = 5,
	EventPriorityCount = 6
};

enum class SIREventEnqueueStatus : uint8_t
{
	EventEnqueueOk = 0,
	EventEnqueueFull = 1,
	EventEnqueueStopped = 2,
	EventEnqueueNoListeners = 3
};

enum class SIREventEntryState : uint8_t
{
	EventEntryDead = 0,
	EventEntryActive = 1,
	EventEntryPending = 2
};

template <typename TPayload>
struct SIREventDelegate
{
	void *pContext;
	void ( *pInvoke )( void *, const TPayload& ) noexcept;
};

template <typename TPayload>
using sirEventDelegate_t = SIREventDelegate<TPayload>;

template <typename TPayload>
class SIREventMemberCallback final
{
public:
	template <typename TObject, void ( TObject::*Method )( const TPayload& ) noexcept>
	static void invoke( void *pContext, const TPayload& rPayload ) noexcept
	{
		( static_cast<TObject *>( pContext )->*Method )( rPayload );
	}

	template <typename TObject, void ( TObject::*Method )( const TPayload& ) const noexcept>
	static void invoke( void *pContext, const TPayload& rPayload ) noexcept
	{
		( static_cast<const TObject *>( pContext )->*Method )( rPayload );
	}
};

#endif // __SIR_CORE_EVENT_TYPES_H__
