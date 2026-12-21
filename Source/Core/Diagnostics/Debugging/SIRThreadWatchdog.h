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

#ifndef __SIR_THREADWATCHDOG_H__
#define __SIR_THREADWATCHDOG_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <Core/Platform/Shared/Threading/SIRThread.h>
#include <Core/Containers/Detail/SIRConcurrentStorage.h>

struct SIRThreadWatchdogConfig
{
	const SIRContainerAllocator *pAllocator{};
	uint32_t nThreadCapacity{};
	uint32_t nPollMilliseconds{};
};

struct SIRWatchdogHandle
{
	uint32_t iSlot{ UINT32_MAX };
	uint64_t nGeneration{};
};

class SIRThreadWatchdog final
{
public:
	explicit SIRThreadWatchdog( const SIRThreadWatchdogConfig& config ) noexcept;
	SIRThreadWatchdog( const SIRThreadWatchdog& ) noexcept = delete;
	SIRThreadWatchdog( SIRThreadWatchdog&& ) noexcept = delete;
	~SIRThreadWatchdog() noexcept;

	SIRThreadWatchdog& operator=( const SIRThreadWatchdog& ) noexcept = delete;
	SIRThreadWatchdog& operator=( SIRThreadWatchdog&& ) noexcept = delete;

	bool initialize( void ) noexcept;
	bool shutdown( void ) noexcept;
	SIRWatchdogHandle registerCurrentThread( uint32_t nTimeoutMilliseconds ) noexcept;
	bool heartbeat( SIRWatchdogHandle handle ) noexcept;
	bool unregisterCurrentThread( SIRWatchdogHandle handle ) noexcept;

private:
	struct SIRSlot
	{
		uint64_t nGeneration{};
		uint64_t nThreadId{};
		uint64_t nLastBeat{};
		uint64_t nTimeout{};
		bool bReported{};
	};

	static uint64_t now( void ) noexcept;
	static void worker( void *pContext ) noexcept;
	void run( void ) noexcept;

	SIRThreadWatchdogConfig m_Config;
	SIRConcurrentStorage<SIRSlot> m_Slots;
	SIRMutex m_Mutex;
	SIRThread m_Thread;
	std::atomic<bool> m_bRunning{};
};
#endif // __SIR_THREADWATCHDOG_H__
