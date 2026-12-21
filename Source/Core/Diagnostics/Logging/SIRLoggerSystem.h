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

#ifndef __SIR_LOGGERSYSTEM_H__
#define __SIR_LOGGERSYSTEM_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Logging/SIRLoggerSink.h>
#include <Core/Diagnostics/Logging/SIRLogCategoryRegistry.h>
#include <Core/Diagnostics/SIRDiagnosticSourceLocation.h>
#include <Core/Strings/Formatting/SIRStringFormatter.h>
#include <Core/Containers/Concurrent/SIRSPSCQueue.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <Core/Platform/Shared/Threading/SIRThread.h>
#include <Core/Systems/SIREngineSystem.h>
#include <Core/Platform/Shared/Diagnostics/SIRPlatformLogFileSink.h>
#include <Core/Platform/Shared/Diagnostics/SIRPlatformLogConsoleSink.h>
#include <Core/Platform/Shared/Diagnostics/SIRDebuggerLogSink.h>

class SIRLoggerSystem final : public SIREngineSystem
{
public:
	explicit SIRLoggerSystem( const SIRLoggerSystemConfig& config ) noexcept;
	~SIRLoggerSystem() noexcept override;
	SIRLoggerSystem( const SIRLoggerSystem& ) = delete;
	SIRLoggerSystem& operator=( const SIRLoggerSystem& ) = delete;
	SIRSystemResult initialize() noexcept override;
	void update( float fDeltaSeconds ) noexcept override;
	SIRSystemResult shutdown() noexcept override;
	bool isInitialized() const noexcept;
	SIRLogSinkResult attachSink( SIRLoggerSink& sink ) noexcept;
	SIRLogSinkResult detachSink( SIRLoggerSink& sink ) noexcept;
	bool isRedirectingTo( const SIRLoggerSink& rSink ) noexcept;
	// Enable only if startup reserved history storage. Disabling discards history.
	bool enableBacklog( bool bEnable ) noexcept;
	SIRLogSinkResult flush() noexcept;
	// Asynchronous request, processed exclusively by the output worker.
	uint64_t flushThreadedLogs( void ) noexcept;
	// Tickets belong to the current initialized logger lifetime; zero is invalid.
	bool isFlushComplete( uint64_t nTicket ) const noexcept;
	static void flushRegisteredThread( void ) noexcept;
	// Normal-thread fatal path only, never called from an asynchronous signal.
	static void panic( const SIREmergencyRecord& rRecord ) noexcept;

	SIRLogCategoryRegistry& getCategories() noexcept
	{
		return m_Categories;
	}

	SIRLogStats getStats() const noexcept;
	static SIRLogResult registerCurrentThread() noexcept;
	static void unregisterCurrentThread() noexcept;
	static void countFiltered() noexcept;
	static SIRLogResult begin( const SIRLogCategoryBase& category, const SIRLogSite& rSite, SIRLogWriteSlot& rSlot ) noexcept;
	static void finish( SIRLogRecord& record, SIRStringFormatResult result ) noexcept;

private:
	struct SIRProducer
	{
		explicit SIRProducer( const SIRContainerAllocator *const& pAllocator ) noexcept
			: queue( pAllocator ),
			  messages( pAllocator )
		{
		}

		SIRSPSCQueue<SIRLogRecord> queue;
		SIRConcurrentStorage<char> messages;
		std::atomic<uint64_t> nPublished{ 0 };
		std::atomic<uint64_t> nDelivered{ 0 };
		std::atomic<uint64_t> nFlushTarget{ 0 };
		uint64_t nGeneration{};
		uint64_t nThreadId{};
		bool bAssigned{};
	};

	struct SIRSinkSlot
	{
		SIRLoggerSink *pSink{};
		uint32_t nInFlight{};
		bool bReplayPending{};
		bool bPanicSafe{};
	};

	struct SIRAtomicStats
	{
		std::atomic<uint64_t> nAccepted{}, nFiltered{}, nDroppedFull{}, nUnregistered{}, nRejectedRegistration{}, nTruncated{}, nFormatErrors{}, nReentrant{},
			nSinkLost{}, nSinkErrors{};
	};

	static void worker( void *pContext ) noexcept;
	void runWorker() noexcept;
	bool hasPending() const noexcept;
	void wakeWorker() noexcept;
	void deliver( const SIRLogRecord& record ) noexcept;
	void remember( const SIRLogRecord& record ) noexcept;
	void replayPending( void ) noexcept;
	void replayPendingLocked( void ) noexcept;
	void writeSink( SIRLoggerSink& rSink, const SIRLogRecord& rRecord ) noexcept;
	SIRLogSinkResult flushSinks( void ) noexcept;
	void serviceFlush( void ) noexcept;
	SIRLoggerSink *pinSink( uint32_t iSlot ) noexcept;
	void unpinSink( uint32_t iSlot ) noexcept;
	void releaseStorage() noexcept;
	SIRLoggerSystemConfig m_Config;
	SIRThread m_Thread;
	SIRConcurrentStorage<SIRProducer> m_Producers;
	SIRConcurrentStorage<SIRSinkSlot> m_Sinks;
	SIRLogCategoryRegistry m_Categories;
	SIRConcurrentStorage<SIRLogRecord> m_Backlog;
	SIRConcurrentStorage<char> m_BacklogBytes;
	uint32_t m_iBacklog{};
	uint32_t m_nBacklog{};
	bool m_bBacklogEnabled{};
	std::atomic<bool> m_bReplayPending{ false };
	std::atomic<uint64_t> m_nFlushRequested{ 0 };
	std::atomic<uint64_t> m_nFlushCompleted{ 0 };
	std::atomic<SIRLogSinkResult> m_eFlushResult{ SIRLogSinkResult::LogSinkOk };
	SIRAtomicStats m_Stats;
	SIRMutex m_SinkMutex;
	SIRMutex m_DeliveryMutex;
	SIRMutex m_FlushMutex;
	SIRMutex m_WakeMutex;
	SIRConditionVariable m_WakeCondition;
	std::atomic<bool> m_bSleeping{ false };
	std::atomic<bool> m_bRunning{ false };
	std::atomic<bool> m_bAccepting{ false };
	bool m_bWorkerStarted{};
	uint64_t m_nDeliverySequence{};
	uint32_t m_nSlotStride{};
	uint64_t m_nStartNs{};
	SIRPlatformLogFileSink m_File;
	SIRPlatformLogConsoleSink m_Console;
	SIRDebuggerLogSink m_Debugger;
};
#endif // __SIR_LOGGERSYSTEM_H__
