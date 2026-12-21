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

#ifndef __SIR_THREAD_H__
#define __SIR_THREAD_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <atomic>

#if SIR_PLATFORM_WIN32
#elif PlatformLinux
	#include <pthread.h>
#else
	#error "SIRThread currently supports Windows and Linux only"
#endif

struct SIRThreadId
{
	uint64_t nValue;
};

// Thread object must outlive its callback. Destruction joins the worker.
class SIRThread
{
public:
	typedef void ( *threadFunction_t )( void *pUserData );

	explicit SIRThread( void ) noexcept;
	explicit SIRThread( const SIRThread& ) = delete;
	explicit SIRThread( SIRThread&& ) = delete;
	~SIRThread();

	SIRThread& operator=( const SIRThread& ) = delete;
	SIRThread& operator=( SIRThread&& ) = delete;

	bool start( threadFunction_t pFunction, void *pUserData, size_t nStackBytes = 0 ) noexcept;
	bool join( void ) noexcept;
	bool isJoinable( void ) const noexcept;
	bool isAlive( void ) const noexcept;
	bool cancelSynchronousIo( void ) noexcept;
	static void cpuRelax( void ) noexcept;
	static void yieldThread( void ) noexcept;
	static void sleepThread( uint32_t nMilliseconds ) noexcept;
	static SIRThreadId currentThreadId( void ) noexcept;
	static bool isCurrentThread( SIRThreadId hThread ) noexcept;

private:
	friend class SIRCrashHandler;

	struct LifecycleHooks
	{
		bool ( *pfnEnter )( void ) noexcept;
		void ( *pfnExit )( void ) noexcept;
	};

	// A hook table has process lifetime; each worker snapshots one coherent pair.
	static inline std::atomic<const LifecycleHooks *> s_pLifecycleHooks{ nullptr };

#if SIR_PLATFORM_WIN32
	static DWORD WINAPI threadEntry( LPVOID pUserData );
	HANDLE m_hThread;
	DWORD m_nThreadId;
#elif PlatformLinux
	static void *threadEntry( void *pUserData );
	pthread_t m_hThread;
#else
	#error "SIRThread currently supports Windows and Linux only"
#endif
	threadFunction_t m_pFunction;
	void *m_pUserData;
	std::atomic<bool> m_bAlive;
	bool m_bJoinable;
};

#endif // __SIR_THREAD_H__
