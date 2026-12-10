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

#ifndef __SIR_CONCURRENT_LOCK_OPS_H__
#define __SIR_CONCURRENT_LOCK_OPS_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Platform/Shared/Threading/SIRThread.h>
#include <atomic>

// Opt-in spin reader/writer policy for short, runnable critical sections.
// A successful writer announces intent before waiting for readers to drain.
// No fairness guarantee among writers, and no native parking on contention.
class SIRConcurrentCompactRWLock
{
public:
	SIRConcurrentCompactRWLock( void ) noexcept = default;
	SIRConcurrentCompactRWLock( const SIRConcurrentCompactRWLock& ) = delete;
	SIRConcurrentCompactRWLock& operator=( const SIRConcurrentCompactRWLock& ) = delete;

	void lockRead( void ) noexcept
	{
		uint32_t nSpins = 0;
		uint32_t nState = m_nState.load( std::memory_order_relaxed );
		for ( ;; ) {
			if ( nState < READER_MASK ) {
				if ( m_nState.compare_exchange_weak( nState, nState + 1, std::memory_order_acquire, std::memory_order_relaxed ) ) {
					return;
				}
			} else {
				wait( nSpins );
				nState = m_nState.load( std::memory_order_relaxed );
			}
		}
	}

	void unlockRead( void ) noexcept
	{
		m_nState.fetch_sub( 1, std::memory_order_release );
	}

	void lock( void ) noexcept
	{
		uint32_t nSpins = 0;
		uint32_t nState = m_nState.load( std::memory_order_relaxed );
		for ( ;; ) {
			if ( ( nState & WRITER ) == 0 ) {
				if ( m_nState.compare_exchange_weak( nState, nState | WRITER, std::memory_order_acq_rel, std::memory_order_relaxed ) ) {
					break;
				}
			} else {
				wait( nSpins );
				nState = m_nState.load( std::memory_order_relaxed );
			}
		}
		while ( m_nState.load( std::memory_order_acquire ) != WRITER ) {
			wait( nSpins );
		}
	}

	void unlock( void ) noexcept
	{
		m_nState.store( 0, std::memory_order_release );
	}

private:
	static constexpr uint32_t WRITER = UINT32_C( 0x80000000 );
	static constexpr uint32_t READER_MASK = WRITER - 1;

	static void wait( uint32_t& nSpins ) noexcept
	{
		SIRThread::cpuRelax();
		if ( ++nSpins == 64 ) {
			SIRThread::yieldThread();
			nSpins = 0;
		}
	}

	std::atomic<uint32_t> m_nState{ 0 };
};

template <typename Lock>
class SIRConcurrentReadGuard
{
public:
	explicit SIRConcurrentReadGuard( Lock& rLock ) noexcept
		: m_Lock( rLock )
	{
		m_Lock.lockRead();
	}

	SIRConcurrentReadGuard( const SIRConcurrentReadGuard& ) = delete;
	SIRConcurrentReadGuard& operator=( const SIRConcurrentReadGuard& ) = delete;

	~SIRConcurrentReadGuard() noexcept
	{
		m_Lock.unlockRead();
	}

private:
	Lock& m_Lock;
};

#endif // __SIR_CONCURRENT_LOCK_OPS_H__
