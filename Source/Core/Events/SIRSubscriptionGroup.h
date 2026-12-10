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

#ifndef __SIR_SUBSCRIPTION_GROUP_H__
#define __SIR_SUBSCRIPTION_GROUP_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Events/SIREvent.h>
#include <stdint.h>

// Fixed-capacity subscription owner. Event objects must outlive their group.
// Group mutation is performed by the same owner as the subscribed signals.
struct SIRSubscriptionGroupEntry
{
	void *pOwner;
	SIRSubscriptionHandle handle;
	void ( *pUnsubscribe )( void *, SIRSubscriptionHandle ) noexcept;
};

template <uint32_t Capacity = 16>
class SIRSubscriptionGroup
{
public:
	static_assert( Capacity > 0, "Subscription group requires storage" );

	SIRSubscriptionGroup( void ) noexcept
		: m_nCount( 0 )
	{
	}

	~SIRSubscriptionGroup() noexcept
	{
		clear();
	}

	SIRSubscriptionGroup( const SIRSubscriptionGroup& ) = delete;
	SIRSubscriptionGroup& operator=( const SIRSubscriptionGroup& ) = delete;

	template <typename TPayload, uint32_t EventCapacity>
	bool add( SIREvent<TPayload, EventCapacity>& event, SIRSubscriptionHandle handle ) noexcept
	{
		if ( !handle.isValid() || handle.pOwner != &event || m_nCount == Capacity || !event.contains( handle ) ) {
			return false;
		}
		m_Entries[m_nCount++] = { &event, handle, []( void *pOwner, SIRSubscriptionHandle item ) noexcept {
									 ( ( SIREvent<TPayload, EventCapacity> * )pOwner )->unsubscribe( item );
								 } };
		return true;
	}

	void clear( void ) noexcept
	{
		// Reversing order allows callbacks to unsubscribe each other safely.
		while ( m_nCount != 0 ) {
			const SIRSubscriptionGroupEntry entry = m_Entries[--m_nCount];
			entry.pUnsubscribe( entry.pOwner, entry.handle );
		}
	}

	uint32_t count( void ) const noexcept
	{
		return m_nCount;
	}

private:
	SIRSubscriptionGroupEntry m_Entries[Capacity]{};
	uint32_t m_nCount;
};

#endif // __SIR_SUBSCRIPTION_GROUP_H__
