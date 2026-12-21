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

#ifndef __SIR_CONCURRENTSNAPSHOT_H__
#define __SIR_CONCURRENTSNAPSHOT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRAssertCore.h>


#include <Core/Memory/Storage/SIRStorageTypes.h>
#include <Core/Platform/Shared/Threading/SIRSyncAdvanced.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>

// T is an allocator-constructed owner with a noexcept ADL swap. Readers
// hold a guard until all borrowed data is released. The designated writer
// constructs a replacement privately and swaps under the exclusive lock.
// Publish can block; the publisher must not hold a read guard on this owner.
template <typename T, typename Lock = SIRReadMostlyMutex>
class SIRConcurrentSnapshot
{
	static_assert( std::is_nothrow_constructible<T, const SIRContainerAllocator *>::value, "Allocator-constructed noexcept owner required" );
	static_assert( std::is_nothrow_swappable<T>::value, "Snapshot owner requires noexcept swap" );

public:
	class ReadGuard
	{
	public:
		ReadGuard( const ReadGuard& ) = delete;
		ReadGuard& operator=( const ReadGuard& ) = delete;

		ReadGuard( ReadGuard&& rOther ) noexcept
			: m_pMutex( rOther.m_pMutex ),
			  m_pValue( rOther.m_pValue )
		{
			rOther.m_pMutex = nullptr;
			rOther.m_pValue = nullptr;
		}

		ReadGuard& operator=( ReadGuard&& ) = delete;

		~ReadGuard() noexcept
		{
			if ( m_pMutex != nullptr ) {
				m_pMutex->unlockRead();
			}
		}

		const T& get( void ) const
		{
			SIR_ASSERT( ( m_pValue != nullptr ) && "SIRConcurrentSnapshot::get: m_pValue != nullptr" );
			return *m_pValue;
		}

		const T *operator->( void ) const noexcept
		{
			return &get();
		}

		const T& operator*( void ) const noexcept
		{
			return get();
		}

	private:
		friend class SIRConcurrentSnapshot;

		ReadGuard( Lock& rMutex, const T& rValue ) noexcept
			: m_pMutex( &rMutex ),
			  m_pValue( &rValue )
		{
			m_pMutex->lockRead();
		}

		Lock *m_pMutex;
		const T *m_pValue;
	};

	explicit SIRConcurrentSnapshot( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Value( pAllocator )
	{
	}

	SIRConcurrentSnapshot( const SIRConcurrentSnapshot& ) = delete;
	SIRConcurrentSnapshot& operator=( const SIRConcurrentSnapshot& ) = delete;
	SIRConcurrentSnapshot( SIRConcurrentSnapshot&& ) = delete;
	SIRConcurrentSnapshot& operator=( SIRConcurrentSnapshot&& ) = delete;
	~SIRConcurrentSnapshot( void ) = default;

	ReadGuard acquire_read( void ) const noexcept
	{
		return ReadGuard( m_Mutex, m_Value );
	}

	bool try_publish( T& rReplacement ) noexcept
	{
		SIRScopedLock<Lock> lock( m_Mutex );
		using std::swap;
		swap( m_Value, rReplacement );
		return true;
	}

	// Explicit externally synchronized phase access: no reader guard.
	// All publishers must be excluded for the entire borrowed lifetime.
	constexpr const T& view_quiescent( void ) const noexcept
	{
		return m_Value;
	}

	// External barrier must exclude all readers and other publishers.
	bool try_publish_quiescent( T& rReplacement ) noexcept
	{
		using std::swap;
		swap( m_Value, rReplacement );
		return true;
	}

private:
	mutable Lock m_Mutex;
	T m_Value;
};

#endif // __SIR_CONCURRENTSNAPSHOT_H__
