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

#ifndef __SIR_SINGLEOWNEREVENTQUEUE_H__
#define __SIR_SINGLEOWNEREVENTQUEUE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <stdint.h>
#include <string.h>
#include <type_traits>

// Shared single-owner dispatch; storage and capacity remain properties of the owner.
template <typename Owner, typename TPayload>
class SIRSingleOwnerEventQueue
{
public:
	typedef void ( *callback_t )( void *, const TPayload& ) noexcept;
	static_assert( std::is_trivially_copyable<TPayload>::value, "Event payload must be trivially copyable" );
	SIRSingleOwnerEventQueue( const SIRSingleOwnerEventQueue& ) = delete;
	SIRSingleOwnerEventQueue& operator=( const SIRSingleOwnerEventQueue& ) = delete;

	bool enqueue( const TPayload& payload ) noexcept
	{
		if ( m_nCount == derived().capacity() ) {
			return false;
		}
		derived().slots()[m_nTail] = payload;
		m_nTail = m_nTail + 1 == derived().capacity() ? 0 : m_nTail + 1;
		++m_nCount;
		return true;
	}

	uint32_t enqueueBatch( const TPayload *pData, uint32_t nCount ) noexcept
	{
		if ( pData == nullptr ) {
			return 0;
		}
		const uint32_t nRoom = derived().capacity() - m_nCount;
		const uint32_t nWritten = nCount < nRoom ? nCount : nRoom;
		if ( nWritten == 0 ) {
			return 0;
		}
		const uint32_t nFirst = nWritten < derived().capacity() - m_nTail ? nWritten : derived().capacity() - m_nTail;
		memcpy( derived().slots() + m_nTail, pData, nFirst * sizeof( TPayload ) );
		if ( nFirst != nWritten ) {
			memcpy( derived().slots(), pData + nFirst, ( nWritten - nFirst ) * sizeof( TPayload ) );
		}
		m_nTail = nWritten < derived().capacity() - m_nTail ? m_nTail + nWritten : nWritten - ( derived().capacity() - m_nTail );
		m_nCount += nWritten;
		return nWritten;
	}

	uint32_t pump( uint32_t nBudget = UINT32_MAX ) noexcept
	{
		if ( m_pCallback == nullptr || m_bPumping || nBudget == 0 ) {
			return 0;
		}
		m_bPumping = true;
		m_bClearDuringPump = false;
		const uint32_t nLimit = m_nCount < nBudget ? m_nCount : nBudget;
		uint32_t nDelivered = 0;
		while ( nDelivered < nLimit ) {
			const TPayload payload = derived().slots()[m_nHead];
			m_nHead = m_nHead + 1 == derived().capacity() ? 0 : m_nHead + 1;
			--m_nCount;
			m_pCallback( m_pContext, payload );
			++nDelivered;
			if ( m_nCount == 0 || m_bClearDuringPump ) {
				break;
			}
		}
		m_bPumping = false;
		return nDelivered;
	}

	void clear( void ) noexcept
	{
		if ( m_bPumping ) {
			m_bClearDuringPump = true;
		}
		m_nHead = m_nTail;
		m_nCount = 0;
	}

	uint32_t pendingCount( void ) const noexcept
	{
		return m_nCount;
	}

protected:
	void *m_pContext = nullptr;
	callback_t m_pCallback = nullptr;
	uint32_t m_nHead = 0, m_nTail = 0, m_nCount = 0;
	bool m_bPumping = false, m_bClearDuringPump = false;

private:
	friend Owner;
	SIRSingleOwnerEventQueue() noexcept = default;
	~SIRSingleOwnerEventQueue() = default;

	Owner& derived() noexcept
	{
		return static_cast<Owner&>( *this );
	}
};

#endif // __SIR_SINGLEOWNEREVENTQUEUE_H__
