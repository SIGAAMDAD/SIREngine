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

#include <Core/Diagnostics/Logging/SIRLoggerSystem.h>
#include <Core/Diagnostics/SIREmergencyDiagnostics.h>
#include <Core/Diagnostics/Crash/SIRCrashHandler.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Core/Platform/Shared/Diagnostics/SIRPlatformDebug.h>

// Lifecycle mutex is used only on thread registration/retirement and startup/shutdown.
static SIRMutex g_RegistrationMutex;
static SIRLoggerSystem *g_pLogger{};
static thread_local bool g_bSinkCallback{};

struct SIRLogThreadBinding
{
	SIRLoggerSystem *pLogger{};
	uint32_t iSlot{};
	bool bWriting{};

	~SIRLogThreadBinding() noexcept
	{
		SIRLoggerSystem::unregisterCurrentThread();
	}
};

static thread_local SIRLogThreadBinding g_Binding;

SIRLoggerSystem::SIRLoggerSystem( const SIRLoggerSystemConfig& config ) noexcept
	: m_Config( config ),
	  m_Producers( config.pMetadataAllocator ),
	  m_Sinks( config.pMetadataAllocator ),
	  m_Categories( config.pMetadataAllocator ),
	  m_Backlog( config.pMetadataAllocator ),
	  m_BacklogBytes( config.pMetadataAllocator )
{
}

SIRLoggerSystem::~SIRLoggerSystem() noexcept
{
	if ( shutdown() != SIRSystemResult::SystemOk ) {
		SIRPlatformDebug::terminateImmediately();
	}
}

bool SIRLoggerSystem::isInitialized() const noexcept
{
	return m_bAccepting.load( std::memory_order_acquire );
}

void SIRLoggerSystem::releaseStorage() noexcept
{
	m_Categories.clear();
	m_Backlog.clear();
	m_BacklogBytes.clear();
	m_iBacklog = 0;
	m_nBacklog = 0;
	m_bBacklogEnabled = false;
	m_Sinks.clear();
	m_Producers.clear();
	m_File.close();
}

SIRSystemResult SIRLoggerSystem::initialize() noexcept
{
	const SIRScopedLock<SIRMutex> guard( g_RegistrationMutex );
	if ( m_bWorkerStarted || g_pLogger != nullptr ) {
		return SIRSystemResult::SystemBusy;
	}
	const uint64_t nStride = uint64_t( m_Config.nMessageBytes ) + m_Config.nSourceBytes + m_Config.nFunctionBytes;
	if ( nStride > UINT32_MAX || m_Config.nSourceBytes == 0 || m_Config.nFunctionBytes == 0 ) {
		return SIRSystemResult::SystemError;
	}
	m_nSlotStride = static_cast<uint32_t>( nStride );
	const uint64_t nMessageTotal = uint64_t( m_Config.nRingCapacity ) * m_nSlotStride;
	if ( !SIRRawStorage::isValidAllocator( m_Config.pMetadataAllocator ) || m_Config.nProducerLanes == 0 ||
		 !SIRConcurrentRingOps::valid_capacity( m_Config.nRingCapacity ) ) {
		return SIRSystemResult::SystemError;
	}
	if ( m_Config.nMessageBytes < 2 || nMessageTotal > UINT32_MAX || m_Config.nHighSeverityReserve >= m_Config.nRingCapacity ) {
		return SIRSystemResult::SystemError;
	}
	if ( m_Config.nSinkCapacity == 0 ||
		 m_Config.nSinkCapacity < uint32_t( m_Config.bEnableFile ) + uint32_t( m_Config.bEnableConsole ) + uint32_t( m_Config.bEnableDebugger ) ) {
		return SIRSystemResult::SystemError;
	}
	if ( m_Producers.initialize( m_Config.nProducerLanes, m_Config.pMetadataAllocator ) != true || m_Sinks.initialize( m_Config.nSinkCapacity ) != true ||
		 !m_Categories.initialize( m_Config.nCategoryCapacity ) ) {
		releaseStorage();
		return SIRSystemResult::SystemError;
	}
	for ( uint32_t i = 0; i < m_Producers.size(); ++i ) {
		SIRProducer& r = m_Producers[i];
		if ( r.queue.initialize( m_Config.nRingCapacity ) != true || r.messages.initialize( static_cast<uint32_t>( nMessageTotal ) ) != true ) {
			releaseStorage();
			return SIRSystemResult::SystemError;
		}
	}
	if ( m_Config.nBacklogCapacity != 0 ) {
		const uint64_t nBacklogBytes = uint64_t( m_Config.nBacklogCapacity ) * m_nSlotStride;
		if ( nBacklogBytes > UINT32_MAX || !m_Backlog.initialize( m_Config.nBacklogCapacity ) ||
			 !m_BacklogBytes.initialize( static_cast<uint32_t>( nBacklogBytes ) ) ) {
			releaseStorage();
			return SIRSystemResult::SystemError;
		}
	}
	if ( ( !m_Config.BootIni.empty() && !m_Categories.applyIni( m_Config.BootIni ) ) ||
		 ( !m_Config.BootCommands.isEmpty() && !m_Categories.applyCommands( m_Config.BootCommands, true ) ) ) {
		releaseStorage();
		return SIRSystemResult::SystemError;
	}
	m_bBacklogEnabled = m_Backlog.size() != 0;
	m_bReplayPending.store( false, std::memory_order_relaxed );
	m_nFlushRequested.store( 0, std::memory_order_relaxed );
	m_nFlushCompleted.store( 0, std::memory_order_relaxed );
	m_eFlushResult.store( SIRLogSinkResult::LogSinkOk, std::memory_order_relaxed );
	if ( m_Config.bEnableFile && !m_File.initialize( m_Config.FilePath ) ) {
		releaseStorage();
		return SIRSystemResult::SystemError;
	}
	uint32_t iSink = 0;
	if ( m_Config.bEnableFile ) {
		m_Sinks[iSink++].pSink = &m_File;
	}
	if ( m_Config.bEnableConsole ) {
		m_Sinks[iSink++].pSink = &m_Console;
	}
	if ( m_Config.bEnableDebugger ) {
		m_Sinks[iSink].pSink = &m_Debugger;
	}
	m_nDeliverySequence = 0;
	m_nStartNs = static_cast<uint64_t>( std::chrono::duration_cast<std::chrono::nanoseconds>( std::chrono::steady_clock::now().time_since_epoch() ).count() );
	m_bRunning.store( true, std::memory_order_release );
	if ( !m_Thread.start( &SIRLoggerSystem::worker, this ) ) {
		m_bRunning.store( false, std::memory_order_release );
		releaseStorage();
		return SIRSystemResult::SystemError;
	}
	m_bWorkerStarted = true;
	m_bAccepting.store( true, std::memory_order_release );
	g_pLogger = this;
	SIREmergencyDiagnostics::setPanicSink( &SIRLoggerSystem::panic );
	return SIRSystemResult::SystemOk;
}

SIRLogResult SIRLoggerSystem::registerCurrentThread() noexcept
{
	if ( g_bSinkCallback ) {
		return SIRLogResult::LogReentrant;
	}
	if ( g_Binding.pLogger != nullptr ) {
		return SIRLogResult::LogOk;
	}
	const SIRScopedLock<SIRMutex> guard( g_RegistrationMutex );
	SIRLoggerSystem *pLogger = g_pLogger;
	if ( pLogger == nullptr || !pLogger->isInitialized() ) {
		return SIRLogResult::LogUnregistered;
	}
	for ( uint32_t i = 0; i < pLogger->m_Producers.size(); ++i ) {
		SIRProducer& r = pLogger->m_Producers[i];
		if ( r.bAssigned || r.nPublished.load() != r.nDelivered.load() ) {
			continue;
		}
		r.bAssigned = true;
		++r.nGeneration;
		r.nThreadId = SIRThread::currentThreadId().nValue;
		g_Binding.pLogger = pLogger;
		g_Binding.iSlot = i;
		return SIRLogResult::LogOk;
	}
	pLogger->m_Stats.nRejectedRegistration.fetch_add( 1, std::memory_order_relaxed );
	pLogger->m_Stats.nUnregistered.fetch_add( 1, std::memory_order_relaxed );
	return SIRLogResult::LogLimit;
}

void SIRLoggerSystem::unregisterCurrentThread() noexcept
{
	if ( g_Binding.pLogger == nullptr || g_Binding.bWriting ) {
		return;
	}
	const SIRScopedLock<SIRMutex> guard( g_RegistrationMutex );
	g_Binding.pLogger->m_Producers[g_Binding.iSlot].bAssigned = false;
	g_Binding.pLogger = nullptr;
}

void SIRLoggerSystem::countFiltered() noexcept
{
	if ( g_Binding.pLogger != nullptr ) {
		g_Binding.pLogger->m_Stats.nFiltered.fetch_add( 1, std::memory_order_relaxed );
	}
}

SIRLogResult SIRLoggerSystem::begin( const SIRLogCategoryBase& category, const SIRLogSite& rSite, SIRLogWriteSlot& rSlot ) noexcept
{
	rSlot = {};
	const SIRLogSeverity eSeverity = rSite.eSeverity;
	const SIRDiagnosticSourceLocation& source = rSite.source;
	if ( g_bSinkCallback || g_Binding.bWriting ) {
		if ( g_Binding.pLogger != nullptr ) {
			g_Binding.pLogger->m_Stats.nReentrant.fetch_add( 1, std::memory_order_relaxed );
		}
		return SIRLogResult::LogReentrant;
	}
	const SIRLogResult eRegistered = registerCurrentThread();
	if ( eRegistered != SIRLogResult::LogOk ) {
		return eRegistered;
	}
	SIRLoggerSystem& rLogger = *g_Binding.pLogger;
	if ( !rLogger.isInitialized() ) {
		return SIRLogResult::LogClosing;
	}
	if ( category.getId() == 0 ) {
		return SIRLogResult::LogInvalid;
	}
	SIRProducer& rProducer = rLogger.m_Producers[g_Binding.iSlot];
	SIRSpan<SIRLogRecord> slot{};
	const uint32_t nReserve = eSeverity < SIRLogSeverity::LogWarning ? rLogger.m_Config.nHighSeverityReserve : 0;
	if ( rProducer.queue.try_acquire_write( 1, slot, nReserve ) != true ) {
		rLogger.m_Stats.nDroppedFull.fetch_add( 1, std::memory_order_relaxed );
		return SIRLogResult::LogDroppedFull;
	}
	g_Binding.bWriting = true;
	const uint64_t nPosition = rProducer.nPublished.load( std::memory_order_relaxed );
	const size_t iMessage = size_t( nPosition & ( rLogger.m_Config.nRingCapacity - 1 ) ) * rLogger.m_nSlotStride;
	SIRLogRecord& rRecord = slot[0];
	rRecord = {};
	rRecord.nTimestampNs =
		static_cast<uint64_t>( std::chrono::duration_cast<std::chrono::nanoseconds>( std::chrono::steady_clock::now().time_since_epoch() ).count() ) -
		rLogger.m_nStartNs;
	rRecord.nThreadId = rProducer.nThreadId;
	rRecord.nProducerGeneration = rProducer.nGeneration;
	rRecord.nProducerSequence = nPosition + 1;
	rRecord.iProducer = g_Binding.iSlot;
	rRecord.nCategory = category.getId();
	rRecord.Category = category.getName();
	rRecord.eSeverity = eSeverity;
	char *pMessage = rProducer.messages.data() + iMessage;
	char *pSource = pMessage + rLogger.m_Config.nMessageBytes;
	char *pFunction = pSource + rLogger.m_Config.nSourceBytes;
	const uint32_t nSourceBytes = std::min( source.File.getSize(), rLogger.m_Config.nSourceBytes );
	const uint32_t nFunctionBytes = std::min( source.Function.getSize(), rLogger.m_Config.nFunctionBytes );
	if ( nSourceBytes != 0 ) {
		memcpy( pSource, source.File.getData(), nSourceBytes );
	}
	if ( nFunctionBytes != 0 ) {
		memcpy( pFunction, source.Function.getData(), nFunctionBytes );
	}
	rRecord.Source = { pSource, nSourceBytes };
	rRecord.Function = { pFunction, nFunctionBytes };
	rRecord.nSourceId = rSite.nSourceId;
	rRecord.nSourceLine = source.nLine;
	rRecord.Message = { pMessage, 0 };
	rSlot.pRecord = &rRecord;
	rSlot.message = SIRSpan<char, uint32_t>( pMessage, rLogger.m_Config.nMessageBytes );
	return SIRLogResult::LogOk;
}

void SIRLoggerSystem::finish( SIRLogRecord& record, SIRStringFormatResult result ) noexcept
{
	SIRLoggerSystem& rLogger = *g_Binding.pLogger;
	SIRProducer& rProducer = rLogger.m_Producers[g_Binding.iSlot];
	if ( result.bFailed ) {
		rLogger.m_Stats.nFormatErrors.fetch_add( 1, std::memory_order_relaxed );
		static_cast<void>( rProducer.queue.commit_write( 0 ) );
		g_Binding.bWriting = false;
		return;
	}
	if ( result.bTruncated ) {
		record.nFlags |= static_cast<uint8_t>( SIRLogRecordFlag::LogTruncated );
		rLogger.m_Stats.nTruncated.fetch_add( 1, std::memory_order_relaxed );
	}
	record.Message = { record.Message.getData(), result.nBytes };
	SIRCrashHandler::recordLog( record );
	static_cast<void>( rProducer.queue.commit_write( 1 ) );
	rProducer.nPublished.fetch_add( 1, std::memory_order_seq_cst );
	rLogger.m_Stats.nAccepted.fetch_add( 1, std::memory_order_relaxed );
	g_Binding.bWriting = false;
	rLogger.wakeWorker();
}

void SIRLoggerSystem::wakeWorker() noexcept
{
	if ( m_bSleeping.load( std::memory_order_seq_cst ) ) {
		const SIRScopedLock<SIRMutex> guard( m_WakeMutex );
		m_WakeCondition.notifyOne();
	}
}

bool SIRLoggerSystem::hasPending() const noexcept
{
	if ( m_bReplayPending.load( std::memory_order_seq_cst ) ||
		 m_nFlushRequested.load( std::memory_order_seq_cst ) != m_nFlushCompleted.load( std::memory_order_acquire ) ) {
		return true;
	}
	for ( uint32_t i = 0; i < m_Producers.size(); ++i ) {
		if ( m_Producers[i].nPublished.load( std::memory_order_seq_cst ) != m_Producers[i].nDelivered.load( std::memory_order_acquire ) ) {
			return true;
		}
	}
	return false;
}

SIRLogSinkResult SIRLoggerSystem::attachSink( SIRLoggerSink& sink ) noexcept
{
	if ( g_bSinkCallback || !isInitialized() ) {
		return SIRLogSinkResult::LogSinkBusy;
	}
	const bool bPanicSafe = sink.canBeUsedOnPanicThread();
	{
		const SIRScopedLock<SIRMutex> delivery( m_DeliveryMutex );
		const SIRScopedLock<SIRMutex> guard( m_SinkMutex );
		if ( !isInitialized() ) {
			return SIRLogSinkResult::LogSinkBusy;
		}
		for ( uint32_t i = 0; i < m_Sinks.size(); ++i ) {
			if ( m_Sinks[i].pSink == &sink ) {
				return SIRLogSinkResult::LogSinkInvalid;
			}
		}
		uint32_t iFree = m_Sinks.size();
		for ( uint32_t i = 0; i < m_Sinks.size(); ++i ) {
			if ( m_Sinks[i].pSink == nullptr ) {
				iFree = i;
				break;
			}
		}
		if ( iFree == m_Sinks.size() ) {
			return SIRLogSinkResult::LogSinkFull;
		}
		SIRSinkSlot& rSlot = m_Sinks[iFree];
		rSlot.pSink = &sink;
		rSlot.bReplayPending = m_nBacklog != 0;
		rSlot.bPanicSafe = bPanicSafe;
		if ( rSlot.bReplayPending ) {
			m_bReplayPending.store( true, std::memory_order_seq_cst );
		}
	}
	wakeWorker();
	return SIRLogSinkResult::LogSinkOk;
}

SIRLogSinkResult SIRLoggerSystem::detachSink( SIRLoggerSink& sink ) noexcept
{
	if ( g_bSinkCallback ) {
		return SIRLogSinkResult::LogSinkBusy;
	}
	const SIRScopedLock<SIRMutex> guard( m_SinkMutex );
	if ( !isInitialized() || g_bSinkCallback ) {
		return SIRLogSinkResult::LogSinkBusy;
	}
	for ( uint32_t i = 0; i < m_Sinks.size(); ++i ) {
		SIRSinkSlot& r = m_Sinks[i];
		if ( r.pSink != &sink ) {
			continue;
		}
		if ( r.nInFlight != 0 ) {
			return SIRLogSinkResult::LogSinkBusy;
		}
		r = {};
		return SIRLogSinkResult::LogSinkOk;
	}
	return SIRLogSinkResult::LogSinkInvalid;
}

bool SIRLoggerSystem::isRedirectingTo( const SIRLoggerSink& rSink ) noexcept
{
	if ( g_bSinkCallback || !isInitialized() ) {
		return false;
	}
	const SIRScopedLock<SIRMutex> guard( m_SinkMutex );
	if ( !isInitialized() ) {
		return false;
	}
	for ( uint32_t i = 0; i < m_Sinks.size(); ++i ) {
		if ( m_Sinks[i].pSink == &rSink ) {
			return true;
		}
	}
	return false;
}

bool SIRLoggerSystem::enableBacklog( bool bEnable ) noexcept
{
	if ( g_bSinkCallback || !isInitialized() ) {
		return false;
	}
	const SIRScopedLock<SIRMutex> delivery( m_DeliveryMutex );
	if ( !isInitialized() || ( bEnable && m_Backlog.size() == 0 ) ) {
		return false;
	}
	m_bBacklogEnabled = bEnable;
	if ( !bEnable ) {
		m_iBacklog = 0;
		m_nBacklog = 0;
		const SIRScopedLock<SIRMutex> guard( m_SinkMutex );
		for ( uint32_t i = 0; i < m_Sinks.size(); ++i ) {
			m_Sinks[i].bReplayPending = false;
		}
		m_bReplayPending.store( false, std::memory_order_seq_cst );
	}
	return true;
}

SIRLoggerSink *SIRLoggerSystem::pinSink( uint32_t iSlot ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_SinkMutex );
	SIRSinkSlot& r = m_Sinks[iSlot];
	if ( r.pSink != nullptr ) {
		++r.nInFlight;
	}
	return r.pSink;
}

void SIRLoggerSystem::unpinSink( uint32_t iSlot ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_SinkMutex );
	--m_Sinks[iSlot].nInFlight;
}

void SIRLoggerSystem::writeSink( SIRLoggerSink& rSink, const SIRLogRecord& rRecord ) noexcept
{
	const SIRLogSinkResult e = rSink.write( rRecord );
	if ( e == SIRLogSinkResult::LogSinkFull || e == SIRLogSinkResult::LogSinkBusy ) {
		m_Stats.nSinkLost.fetch_add( 1, std::memory_order_relaxed );
	} else if ( e != SIRLogSinkResult::LogSinkOk ) {
		m_Stats.nSinkErrors.fetch_add( 1, std::memory_order_relaxed );
	}
}

static SIRStringView sirCopyLogView( char *pDst, SIRStringView source ) noexcept
{
	if ( !source.isEmpty() ) {
		memcpy( pDst, source.getData(), source.getSize() );
	}
	return { pDst, source.getSize() };
}

void SIRLoggerSystem::remember( const SIRLogRecord& record ) noexcept
{
	if ( !m_bBacklogEnabled ) {
		return;
	}
	SIRLogRecord& rSaved = m_Backlog[m_iBacklog];
	rSaved = record;
	char *pBytes = m_BacklogBytes.data() + size_t( m_iBacklog ) * m_nSlotStride;
	rSaved.Message = sirCopyLogView( pBytes, record.Message );
	rSaved.Source = sirCopyLogView( pBytes + m_Config.nMessageBytes, record.Source );
	rSaved.Function = sirCopyLogView( pBytes + m_Config.nMessageBytes + m_Config.nSourceBytes, record.Function );
	// Category names have static lifetime, including for duplicate category names.
	m_iBacklog = ( m_iBacklog + 1 ) % m_Backlog.size();
	if ( m_nBacklog < m_Backlog.size() ) {
		++m_nBacklog;
	}
}

void SIRLoggerSystem::replayPendingLocked( void ) noexcept
{
	if ( !m_bReplayPending.exchange( false, std::memory_order_seq_cst ) ) {
		return;
	}
	for ( uint32_t i = 0; i < m_Sinks.size(); ++i ) {
		SIRLoggerSink *p = nullptr;
		{
			const SIRScopedLock<SIRMutex> guard( m_SinkMutex );
			SIRSinkSlot& rSlot = m_Sinks[i];
			if ( !rSlot.bReplayPending || rSlot.pSink == nullptr ) {
				continue;
			}
			rSlot.bReplayPending = false;
			++rSlot.nInFlight;
			p = rSlot.pSink;
		}
		g_bSinkCallback = true;
		uint32_t iRecord = static_cast<uint32_t>( ( uint64_t( m_iBacklog ) + m_Backlog.size() - m_nBacklog ) % m_Backlog.size() );
		for ( uint32_t j = 0; j < m_nBacklog; ++j ) {
			writeSink( *p, m_Backlog[iRecord] );
			iRecord = ( iRecord + 1 ) % m_Backlog.size();
		}
		g_bSinkCallback = false;
		unpinSink( i );
	}
}

void SIRLoggerSystem::replayPending( void ) noexcept
{
	if ( !m_bReplayPending.load( std::memory_order_acquire ) ) {
		return;
	}
	const SIRScopedLock<SIRMutex> guard( m_DeliveryMutex );
	replayPendingLocked();
}

void SIRLoggerSystem::deliver( const SIRLogRecord& record ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_DeliveryMutex );
	replayPendingLocked();
	g_bSinkCallback = true;
	for ( uint32_t i = 0; i < m_Sinks.size(); ++i ) {
		SIRLoggerSink *p = pinSink( i );
		if ( p == nullptr ) {
			continue;
		}
		writeSink( *p, record );
		unpinSink( i );
	}
	g_bSinkCallback = false;
	remember( record );
}

void SIRLoggerSystem::worker( void *pContext ) noexcept
{
	static_cast<SIRLoggerSystem *>( pContext )->runWorker();
}

void SIRLoggerSystem::runWorker() noexcept
{
	while ( m_bRunning.load( std::memory_order_acquire ) || hasPending() ) {
		replayPending();
		for ( uint32_t i = 0; i < m_Producers.size(); ++i ) {
			SIRProducer& r = m_Producers[i];
			SIRSpan<const SIRLogRecord> records{};
			if ( r.queue.try_acquire_read( 32, records ) != true ) {
				continue;
			}
			for ( uint32_t j = 0; j < records.size(); ++j ) {
				SIRLogRecord record = records[j]; // Metadata only; message remains borrowed in-place.
				record.nDeliverySequence = ++m_nDeliverySequence;
				deliver( record );
			}
			static_cast<void>( r.queue.commit_read( static_cast<uint32_t>( records.size() ) ) );
			r.nDelivered.fetch_add( records.size(), std::memory_order_release );
		}
		serviceFlush();
		const SIRScopedLock<SIRMutex> guard( m_WakeMutex );
		m_bSleeping.store( true, std::memory_order_seq_cst );
		while ( m_bRunning.load( std::memory_order_acquire ) && !hasPending() ) {
			m_WakeCondition.wait( m_WakeMutex );
		}
		m_bSleeping.store( false, std::memory_order_seq_cst );
	}
	static_cast<void>( flushSinks() );
}

SIRLogSinkResult SIRLoggerSystem::flush() noexcept
{
	if ( g_bSinkCallback || g_Binding.bWriting || !isInitialized() ) {
		return SIRLogSinkResult::LogSinkBusy;
	}
	const std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( m_Config.nFlushTimeoutMilliseconds );
	const uint64_t nTicket = flushThreadedLogs();
	if ( nTicket == 0 ) {
		return SIRLogSinkResult::LogSinkBusy;
	}
	while ( !isFlushComplete( nTicket ) ) {
		if ( std::chrono::steady_clock::now() >= deadline ) {
			return SIRLogSinkResult::LogSinkBusy;
		}
		SIRThread::sleepThread( 1 );
	}
	return m_eFlushResult.load( std::memory_order_acquire );
}

uint64_t SIRLoggerSystem::flushThreadedLogs( void ) noexcept
{
	if ( g_bSinkCallback || g_Binding.bWriting ) {
		return 0;
	}
	const SIRScopedLock<SIRMutex> guard( m_FlushMutex );
	if ( !isInitialized() ) {
		return 0;
	}
	for ( uint32_t i = 0; i < m_Producers.size(); ++i ) {
		SIRProducer& rProducer = m_Producers[i];
		rProducer.nFlushTarget.store( rProducer.nPublished.load( std::memory_order_acquire ), std::memory_order_release );
	}
	const uint64_t nTicket = m_nFlushRequested.fetch_add( 1, std::memory_order_seq_cst ) + 1;
	wakeWorker();
	return nTicket;
}

bool SIRLoggerSystem::isFlushComplete( uint64_t nTicket ) const noexcept
{
	return nTicket != 0 && !SIRConcurrentRingOps::before( m_nFlushCompleted.load( std::memory_order_acquire ), nTicket );
}

void SIRLoggerSystem::flushRegisteredThread( void ) noexcept
{
	if ( g_Binding.pLogger != nullptr ) {
		static_cast<void>( g_Binding.pLogger->flush() );
	}
}

void SIRLoggerSystem::serviceFlush( void ) noexcept
{
	const uint64_t nRequest = m_nFlushRequested.load( std::memory_order_acquire );
	if ( nRequest == m_nFlushCompleted.load( std::memory_order_relaxed ) ) {
		return;
	}
	for ( uint32_t i = 0; i < m_Producers.size(); ++i ) {
		const SIRProducer& rProducer = m_Producers[i];
		if ( SIRConcurrentRingOps::before(
				 rProducer.nDelivered.load( std::memory_order_acquire ), rProducer.nFlushTarget.load( std::memory_order_acquire ) ) ) {
			return;
		}
	}
	m_eFlushResult.store( flushSinks(), std::memory_order_release );
	m_nFlushCompleted.store( nRequest, std::memory_order_release );
}

SIRLogSinkResult SIRLoggerSystem::flushSinks( void ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_DeliveryMutex );
	replayPendingLocked();
	SIRLogSinkResult eResult = SIRLogSinkResult::LogSinkOk;
	g_bSinkCallback = true;
	for ( uint32_t i = 0; i < m_Sinks.size(); ++i ) {
		SIRLoggerSink *p = pinSink( i );
		if ( p == nullptr ) {
			continue;
		}
		if ( p->flush() != SIRLogSinkResult::LogSinkOk ) {
			eResult = SIRLogSinkResult::LogSinkError;
			m_Stats.nSinkErrors.fetch_add( 1, std::memory_order_relaxed );
		}
		unpinSink( i );
	}
	g_bSinkCallback = false;
	return eResult;
}

void SIRLoggerSystem::update( float ) noexcept
{
}

SIRSystemResult SIRLoggerSystem::shutdown() noexcept
{
	if ( g_bSinkCallback || g_Binding.bWriting ) {
		return SIRSystemResult::SystemBusy;
	}
	if ( !m_bWorkerStarted ) {
		return SIRSystemResult::SystemOk;
	}
	if ( g_Binding.pLogger == this ) {
		unregisterCurrentThread();
	}
	{
		const SIRScopedLock<SIRMutex> guard( g_RegistrationMutex );
		for ( uint32_t i = 0; i < m_Producers.size(); ++i ) {
			if ( m_Producers[i].bAssigned ) {
				return SIRSystemResult::SystemBusy;
			}
		}
		const SIRScopedLock<SIRMutex> flushGuard( m_FlushMutex );
		m_bAccepting.store( false, std::memory_order_release );
	}
	{
		const SIRScopedLock<SIRMutex> guard( m_WakeMutex );
		m_bRunning.store( false, std::memory_order_release );
		m_WakeCondition.notifyAll();
	}
	if ( !m_Thread.join() ) {
		return SIRSystemResult::SystemBusy;
	}
	m_bWorkerStarted = false;
	const SIRScopedLock<SIRMutex> registration( g_RegistrationMutex );
	const SIRScopedLock<SIRMutex> delivery( m_DeliveryMutex );
	const SIRScopedLock<SIRMutex> guard( m_SinkMutex );
	SIREmergencyDiagnostics::setPanicSink( nullptr );
	releaseStorage();
	g_pLogger = nullptr;
	return SIRSystemResult::SystemOk;
}

void SIRLoggerSystem::panic( const SIREmergencyRecord& rRecord ) noexcept
{
	// Normal fatal path: never wait for a mutex or steal the SPSC consumer.
	if ( g_bSinkCallback || !g_RegistrationMutex.tryLock() ) {
		return;
	}
	SIRLoggerSystem *p = g_pLogger;
	if ( p == nullptr || !p->m_DeliveryMutex.tryLock() ) {
		g_RegistrationMutex.unlock();
		return;
	}
	if ( p->m_SinkMutex.tryLock() ) {
		g_bSinkCallback = true;
		for ( uint32_t i = 0; i < p->m_Sinks.size(); ++i ) {
			const SIRSinkSlot& rSlot = p->m_Sinks[i];
			if ( rSlot.pSink != nullptr && rSlot.bPanicSafe ) {
				rSlot.pSink->panicWrite( rRecord );
			}
		}
		g_bSinkCallback = false;
		p->m_SinkMutex.unlock();
	}
	p->m_DeliveryMutex.unlock();
	g_RegistrationMutex.unlock();
}

SIRLogStats SIRLoggerSystem::getStats() const noexcept
{
	return { m_Stats.nAccepted.load(),
		m_Stats.nFiltered.load(),
		m_Stats.nDroppedFull.load(),
		m_Stats.nUnregistered.load(),
		m_Stats.nRejectedRegistration.load(),
		m_Stats.nTruncated.load(),
		m_Stats.nFormatErrors.load(),
		m_Stats.nReentrant.load(),
		m_Stats.nSinkLost.load(),
		m_Stats.nSinkErrors.load() };
}
