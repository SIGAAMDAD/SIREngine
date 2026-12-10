/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include <Core/Platform/Shared/Threading/SIRSyncAdvanced.h>
#include <atomic>
#include <Core/Platform/Shared/Memory/SIRVirtualMemory.h>
#include <Core/Platform/Shared/Diagnostics/SIRPlatformTime.h>
#include <Core/Platform/Shared/Diagnostics/SIRCPUInfo.h>
#include <Core/Platform/Shared/Threading/SIRThread.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Core/Platform/Shared/Threading/SIRThread.h>

#include <stdio.h>
#include <stdlib.h>

#define SIR_TEST( condition )                                                                                                              \
	do {                                                                                                                                   \
		if ( !( condition ) ) {                                                                                                            \
			fprintf( stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition );                                                         \
			abort();                                                                                                                       \
		}                                                                                                                                  \
	} while ( false )

struct SIRTicketTest
{
	SIRTicketLock *pLock;
	uint32_t *pCount;
	uint32_t nIterations;
};
static void ticketWorker( void *pUserData )
{
	SIRTicketTest *pTest = ( SIRTicketTest * )pUserData;
	for ( uint32_t iIteration = 0; iIteration < pTest->nIterations; ++iIteration ) {
		SIRScopedLock<SIRTicketLock> guard( *pTest->pLock );
		++*pTest->pCount;
	}
}

static void testTicketLock( void )
{
	constexpr uint32_t N_THREADS = 6;
	constexpr uint32_t N_ITERATIONS = 5000;
	SIRTicketLock lock;
	SIRThread workers[N_THREADS];
	uint32_t nCount = 0;
	SIRTicketTest context = { &lock, &nCount, N_ITERATIONS };

	SIR_TEST( lock.tryLock() );
	SIR_TEST( !lock.tryLock() );
	lock.unlock();

	for ( uint32_t iThread = 0; iThread < N_THREADS; ++iThread ) {
		SIR_TEST( workers[iThread].start( ticketWorker, &context ) );
	}
	for ( uint32_t iThread = 0; iThread < N_THREADS; ++iThread ) {
		SIR_TEST( workers[iThread].join() );
	}
	SIR_TEST( nCount == N_THREADS * N_ITERATIONS );
}

struct SIRMCSTest
{
	SIRMCSLock *pLock;
	uint32_t *pCount;
	uint32_t nIterations;
};
static void mcsWorker( void *pUserData )
{
	SIRMCSTest *pTest = ( SIRMCSTest * )pUserData;
	SIRMCSNode node;
	for ( uint32_t iIteration = 0; iIteration < pTest->nIterations; ++iIteration ) {
		pTest->pLock->lock( node );
		++*pTest->pCount;
		pTest->pLock->unlock( node );
	}
}

static void testMCSLock( void )
{
	constexpr uint32_t N_THREADS = 6;
	constexpr uint32_t N_ITERATIONS = 5000;
	SIRMCSLock lock;
	SIRThread workers[N_THREADS];
	SIRMCSNode owner;
	SIRMCSNode contender;
	uint32_t nCount = 0;
	SIRMCSTest context = { &lock, &nCount, N_ITERATIONS };

	SIR_TEST( lock.tryLock( owner ) );
	SIR_TEST( !lock.tryLock( contender ) );
	lock.unlock( owner );

	for ( uint32_t iThread = 0; iThread < N_THREADS; ++iThread ) {
		SIR_TEST( workers[iThread].start( mcsWorker, &context ) );
	}
	for ( uint32_t iThread = 0; iThread < N_THREADS; ++iThread ) {
		SIR_TEST( workers[iThread].join() );
	}
	SIR_TEST( nCount == N_THREADS * N_ITERATIONS );
	SIR_TEST( lock.tryLock( contender ) );
	lock.unlock( contender );
}

struct SIRMCSOrderTest
{
	SIRMCSLock *pLock;
	SIRMCSNode node;
	std::atomic<uint32_t> *pNextOutput;
	uint32_t *pOutput;
	uint32_t nIdentity;
};
static void orderedMCSWorker( void *pUserData )
{
	SIRMCSOrderTest *pTest = ( SIRMCSOrderTest * )pUserData;
	pTest->pLock->lock( pTest->node );
	const uint32_t iOutput = pTest->pNextOutput->fetch_add( 1 );
	pTest->pOutput[iOutput] = pTest->nIdentity;
	pTest->pLock->unlock( pTest->node );
}

static void testMCSOrderedHandoff( void )
{
	SIRMCSLock lock;
	SIRMCSNode owner;
	std::atomic<uint32_t> nextOutput( 0 );
	uint32_t output[2] = {};
	SIRMCSOrderTest first;
	SIRMCSOrderTest second;
	SIRThread firstThread;
	SIRThread secondThread;

	first.pLock = &lock;
	first.pNextOutput = &nextOutput;
	first.pOutput = output;
	first.nIdentity = 1;
	second.pLock = &lock;
	second.pNextOutput = &nextOutput;
	second.pOutput = output;
	second.nIdentity = 2;

	lock.lock( owner );
	SIR_TEST( firstThread.start( orderedMCSWorker, &first ) );
	while ( owner.pNext.load( std::memory_order_acquire ) == nullptr ) {
		SIRThread::yieldThread();
	}
	SIR_TEST( secondThread.start( orderedMCSWorker, &second ) );
	while ( first.node.pNext.load( std::memory_order_acquire ) == nullptr ) {
		SIRThread::yieldThread();
	}
	lock.unlock( owner );

	SIR_TEST( firstThread.join() );
	SIR_TEST( secondThread.join() );
	SIR_TEST( nextOutput.load() == 2 );
	SIR_TEST( output[0] == 1 );
	SIR_TEST( output[1] == 2 );
}

struct SIRAdaptiveTest
{
	SIRAdaptiveMutex *pMutex;
	std::atomic<uint32_t> *pStarted;
	uint32_t *pCount;
	uint32_t nIterations;
};
static void adaptiveWorker( void *pUserData )
{
	SIRAdaptiveTest *pTest = ( SIRAdaptiveTest * )pUserData;
	pTest->pStarted->fetch_add( 1, std::memory_order_release );

	for ( uint32_t iIteration = 0; iIteration < pTest->nIterations; ++iIteration ) {
		SIRScopedLock<SIRAdaptiveMutex> guard( *pTest->pMutex );
		++*pTest->pCount;
	}
}

static void testAdaptiveMutex( void )
{
	constexpr uint32_t N_THREADS = 6;
	constexpr uint32_t N_ITERATIONS = 5000;
	SIRAdaptiveMutex mutex;
	std::atomic<uint32_t> started( 0 );
	SIRThread workers[N_THREADS];
	uint32_t nCount = 0;
	SIRAdaptiveTest context = { &mutex, &started, &nCount, N_ITERATIONS };

	mutex.lock();
	SIR_TEST( !mutex.tryLock() );
	for ( uint32_t iThread = 0; iThread < N_THREADS; ++iThread ) {
		SIR_TEST( workers[iThread].start( adaptiveWorker, &context ) );
	}
	while ( started.load( std::memory_order_acquire ) != N_THREADS ) {
		SIRThread::yieldThread();
	}
	SIRThread::sleepThread( 3 );
	mutex.unlock();

	for ( uint32_t iThread = 0; iThread < N_THREADS; ++iThread ) {
		SIR_TEST( workers[iThread].join() );
	}
	SIR_TEST( nCount == N_THREADS * N_ITERATIONS );
	SIR_TEST( mutex.tryLock() );
	mutex.unlock();
}

struct SIRReadWriteTest
{
	SIRReadWriteMutex lock;
	std::atomic<uint32_t> activeReaders;
	std::atomic<uint32_t> activeWriters;
	std::atomic<uint32_t> errors;
	uint32_t nValue = 0;
};
static void readerWorker( void *pUserData )
{
	SIRReadWriteTest *pTest = ( SIRReadWriteTest * )pUserData;
	for ( uint32_t iIteration = 0; iIteration < 4000; ++iIteration ) {
		SIRReadScopedLock guard( pTest->lock );
		pTest->activeReaders.fetch_add( 1, std::memory_order_seq_cst );
		if ( pTest->activeWriters.load() != 0 || pTest->nValue > 8000 ) {
			pTest->errors.fetch_add( 1 );
		}
		pTest->activeReaders.fetch_sub( 1, std::memory_order_seq_cst );
	}
}

static void writerWorker( void *pUserData )
{
	SIRReadWriteTest *pTest = ( SIRReadWriteTest * )pUserData;
	for ( uint32_t iIteration = 0; iIteration < 4000; ++iIteration ) {
		SIRScopedLock<SIRReadWriteMutex> guard( pTest->lock );
		pTest->activeWriters.fetch_add( 1, std::memory_order_seq_cst );
		if ( pTest->activeReaders.load() != 0 || pTest->activeWriters.load() != 1 ) {
			pTest->errors.fetch_add( 1 );
		}
		++pTest->nValue;
		pTest->activeWriters.fetch_sub( 1, std::memory_order_seq_cst );
	}
}

static void testReadWriteMutex( void )
{
	constexpr uint32_t N_READERS = 4;
	constexpr uint32_t N_WRITERS = 2;
	SIRReadWriteTest context;
	SIRThread readers[N_READERS];
	SIRThread writers[N_WRITERS];

	SIR_TEST( context.lock.tryLockRead() );
	SIR_TEST( context.lock.tryLockRead() );
	SIR_TEST( !context.lock.tryLock() );
	context.lock.unlockRead();
	context.lock.unlockRead();
	SIR_TEST( context.lock.tryLock() );
	SIR_TEST( !context.lock.tryLockRead() );
	context.lock.unlock();

	for ( uint32_t iReader = 0; iReader < N_READERS; ++iReader ) {
		SIR_TEST( readers[iReader].start( readerWorker, &context ) );
	}
	for ( uint32_t iWriter = 0; iWriter < N_WRITERS; ++iWriter ) {
		SIR_TEST( writers[iWriter].start( writerWorker, &context ) );
	}
	for ( uint32_t iReader = 0; iReader < N_READERS; ++iReader ) {
		SIR_TEST( readers[iReader].join() );
	}
	for ( uint32_t iWriter = 0; iWriter < N_WRITERS; ++iWriter ) {
		SIR_TEST( writers[iWriter].join() );
	}
	SIR_TEST( context.errors.load() == 0 );
	SIR_TEST( context.nValue == 8000 );
}

// Regression: a writer must wake readers already asleep in lockRead().
// A previous fast-unlock experiment omitted this wakeup and deadlocked.
struct SIRBlockedReaderTest
{
	SIRReadWriteMutex *pLock;
	std::atomic<uint32_t> *pStarted;
	std::atomic<uint32_t> *pCompleted;
};
static void blockedReaderWorker( void *pUserData )
{
	SIRBlockedReaderTest *pTest = ( SIRBlockedReaderTest * )pUserData;
	pTest->pStarted->fetch_add( 1, std::memory_order_release );
	pTest->pLock->lockRead();
	pTest->pCompleted->fetch_add( 1, std::memory_order_release );
	pTest->pLock->unlockRead();
}

static void testReadWriteSleepingReaders( void )
{
	constexpr uint32_t N_ROUNDS = 20;
	constexpr uint32_t N_READERS = 3;

	for ( uint32_t iRound = 0; iRound < N_ROUNDS; ++iRound ) {
		SIRReadWriteMutex lock;
		std::atomic<uint32_t> started( 0 );
		std::atomic<uint32_t> completed( 0 );
		SIRThread readers[N_READERS];
		SIRBlockedReaderTest test = { &lock, &started, &completed };

		lock.lock();
		for ( uint32_t iReader = 0; iReader < N_READERS; ++iReader ) {
			SIR_TEST( readers[iReader].start( blockedReaderWorker, &test ) );
		}
		while ( started.load( std::memory_order_acquire ) != N_READERS ) {
			SIRThread::yieldThread();
		}
		SIRThread::sleepThread( 1 );
		SIR_TEST( completed.load() == 0 );
		lock.unlock();

		for ( uint32_t iReader = 0; iReader < N_READERS; ++iReader ) {
			SIR_TEST( readers[iReader].join() );
		}
		SIR_TEST( completed.load() == N_READERS );
	}
}

struct SIRWriterPreferenceTest
{
	SIRReadWriteMutex *pLock;
	std::atomic<bool> *pStarted;
	std::atomic<bool> *pAcquired;
};
static void writerPreferenceWorker( void *pUserData )
{
	SIRWriterPreferenceTest *pTest = ( SIRWriterPreferenceTest * )pUserData;
	pTest->pStarted->store( true, std::memory_order_release );
	pTest->pLock->lock();
	pTest->pAcquired->store( true, std::memory_order_release );
	pTest->pLock->unlock();
}

static void testReadWriteWriterPreference( void )
{
	SIRReadWriteMutex lock;
	std::atomic<bool> started( false );
	std::atomic<bool> acquired( false );
	SIRThread writer;
	SIRWriterPreferenceTest context = { &lock, &started, &acquired };
	lock.lockRead();
	SIR_TEST( writer.start( writerPreferenceWorker, &context ) );
	while ( !started.load( std::memory_order_acquire ) ) {
		SIRThread::yieldThread();
	}

	// Hold the first reader while the writer queues. New readers must then
	// be rejected, so the queued writer cannot be starved indefinitely.
	const uint64_t nDeadline = SIRPlatformTime::getMonotonicNanoseconds() + 3000000000ULL;
	bool bRejected = false;
	while ( SIRPlatformTime::getMonotonicNanoseconds() < nDeadline ) {
		if ( !lock.tryLockRead() ) {
			bRejected = true;
			break;
		}
		lock.unlockRead();
		SIRThread::yieldThread();
	}

	lock.unlockRead();
	SIR_TEST( writer.join() );
	SIR_TEST( bRejected );
	SIR_TEST( acquired.load( std::memory_order_acquire ) );
}

struct SIRReadMostlyTest
{
	SIRReadMostlyMutex lock;
	std::atomic<uint32_t> activeReaders;
	std::atomic<uint32_t> activeWriters;
	std::atomic<uint32_t> errors;
	uint32_t nValue = 0;
};
static void readMostlyReaderWorker( void *pUserData )
{
	SIRReadMostlyTest *pTest = ( SIRReadMostlyTest * )pUserData;
	for ( uint32_t iIteration = 0; iIteration < 5000; ++iIteration ) {
		SIRReadMostlyScopedLock guard( pTest->lock );
		pTest->activeReaders.fetch_add( 1 );
		if ( pTest->activeWriters.load() != 0 || pTest->nValue > 10000 ) {
			pTest->errors.fetch_add( 1 );
		}
		pTest->activeReaders.fetch_sub( 1 );
	}
}

static void readMostlyWriterWorker( void *pUserData )
{
	SIRReadMostlyTest *pTest = ( SIRReadMostlyTest * )pUserData;
	for ( uint32_t iIteration = 0; iIteration < 5000; ++iIteration ) {
		SIRScopedLock<SIRReadMostlyMutex> guard( pTest->lock );
		pTest->activeWriters.fetch_add( 1 );
		if ( pTest->activeReaders.load() != 0 || pTest->activeWriters.load() != 1 ) {
			pTest->errors.fetch_add( 1 );
		}
		++pTest->nValue;
		pTest->activeWriters.fetch_sub( 1 );
	}
}

static void testReadMostlyMutex( void )
{
	constexpr uint32_t N_READERS = 4;
	constexpr uint32_t N_WRITERS = 2;
	SIRReadMostlyTest context;
	SIRThread readers[N_READERS];
	SIRThread writers[N_WRITERS];

	SIR_TEST( context.lock.tryLockRead() );
	SIR_TEST( context.lock.tryLockRead() );
	SIR_TEST( !context.lock.tryLock() );
	context.lock.unlockRead();
	context.lock.unlockRead();
	SIR_TEST( context.lock.tryLock() );
	SIR_TEST( !context.lock.tryLockRead() );
	context.lock.unlock();

	for ( uint32_t iReader = 0; iReader < N_READERS; ++iReader ) {
		SIR_TEST( readers[iReader].start( readMostlyReaderWorker, &context ) );
	}
	for ( uint32_t iWriter = 0; iWriter < N_WRITERS; ++iWriter ) {
		SIR_TEST( writers[iWriter].start( readMostlyWriterWorker, &context ) );
	}
	for ( uint32_t iReader = 0; iReader < N_READERS; ++iReader ) {
		SIR_TEST( readers[iReader].join() );
	}
	for ( uint32_t iWriter = 0; iWriter < N_WRITERS; ++iWriter ) {
		SIR_TEST( writers[iWriter].join() );
	}
	SIR_TEST( context.errors.load() == 0 );
	SIR_TEST( context.nValue == 10000 );
}

struct SIRReadMostlyBlockTest
{
	SIRReadMostlyMutex *pLock;
	std::atomic<uint32_t> *pStarted;
	std::atomic<uint32_t> *pCompleted;
};
static void readMostlyBlockedWorker( void *pUserData )
{
	SIRReadMostlyBlockTest *pTest = ( SIRReadMostlyBlockTest * )pUserData;
	pTest->pStarted->fetch_add( 1, std::memory_order_release );
	pTest->pLock->lockRead();
	pTest->pCompleted->fetch_add( 1 );
	pTest->pLock->unlockRead();
}

static void testReadMostlyBlockedWakeup( void )
{
	constexpr uint32_t N_ROUNDS = 15;
	constexpr uint32_t N_READERS = 3;

	for ( uint32_t iRound = 0; iRound < N_ROUNDS; ++iRound ) {
		SIRReadMostlyMutex lock;
		std::atomic<uint32_t> started( 0 );
		std::atomic<uint32_t> completed( 0 );
		SIRThread readers[N_READERS];
		SIRReadMostlyBlockTest context = { &lock, &started, &completed };

		lock.lock();
		for ( uint32_t iReader = 0; iReader < N_READERS; ++iReader ) {
			SIR_TEST( readers[iReader].start( readMostlyBlockedWorker, &context ) );
		}
		while ( started.load( std::memory_order_acquire ) != N_READERS ) {
			SIRThread::yieldThread();
		}
		SIRThread::sleepThread( 1 );
		SIR_TEST( completed.load() == 0 );
		lock.unlock();

		for ( uint32_t iReader = 0; iReader < N_READERS; ++iReader ) {
			SIR_TEST( readers[iReader].join() );
		}
		SIR_TEST( completed.load() == N_READERS );
	}
}

struct SIRReadMostlyWriterPreference
{
	SIRReadMostlyMutex *pLock;
	std::atomic<bool> *pStarted;
	std::atomic<bool> *pAcquired;
};
static void readMostlyPreferenceWorker( void *pUserData )
{
	SIRReadMostlyWriterPreference *pTest = ( SIRReadMostlyWriterPreference * )pUserData;
	pTest->pStarted->store( true, std::memory_order_release );
	pTest->pLock->lock();
	pTest->pAcquired->store( true, std::memory_order_release );
	pTest->pLock->unlock();
}

static void testReadMostlyWriterPreference( void )
{
	SIRReadMostlyMutex lock;
	std::atomic<bool> started( false );
	std::atomic<bool> acquired( false );
	SIRThread writer;
	SIRReadMostlyWriterPreference context = { &lock, &started, &acquired };
	lock.lockRead();
	SIR_TEST( writer.start( readMostlyPreferenceWorker, &context ) );
	while ( !started.load( std::memory_order_acquire ) ) {
		SIRThread::yieldThread();
	}

	const uint64_t nDeadline = SIRPlatformTime::getMonotonicNanoseconds() + 3000000000ULL;
	bool bRejected = false;
	while ( SIRPlatformTime::getMonotonicNanoseconds() < nDeadline ) {
		if ( !lock.tryLockRead() ) {
			bRejected = true;
			break;
		}
		lock.unlockRead();
		SIRThread::yieldThread();
	}
	lock.unlockRead();
	SIR_TEST( writer.join() );
	SIR_TEST( bRejected );
	SIR_TEST( acquired.load( std::memory_order_acquire ) );
}

struct SIREventTest
{
	SIRCountDownEvent *pEvent;
	std::atomic<bool> *pStart;
	std::atomic<uint32_t> *pAwakened;
};
static void eventProducer( void *pUserData )
{
	SIREventTest *pTest = ( SIREventTest * )pUserData;
	while ( !pTest->pStart->load( std::memory_order_acquire ) ) {
		SIRThread::cpuRelax();
	}
	pTest->pEvent->countDown();
}

static void eventWaiter( void *pUserData )
{
	SIREventTest *pTest = ( SIREventTest * )pUserData;
	pTest->pEvent->wait();
	pTest->pAwakened->fetch_add( 1 );
}

static void testCountDownEvent( void )
{
	constexpr uint32_t N_PRODUCERS = 6;
	SIRCountDownEvent event( N_PRODUCERS );
	std::atomic<bool> start( false );
	std::atomic<uint32_t> awakened( 0 );
	SIRThread producers[N_PRODUCERS];
	SIRThread waiters[3];
	SIREventTest context = { &event, &start, &awakened };

	SIR_TEST( !event.isComplete() );
	for ( uint32_t iWaiter = 0; iWaiter < 3; ++iWaiter ) {
		SIR_TEST( waiters[iWaiter].start( eventWaiter, &context ) );
	}
	for ( uint32_t iProducer = 0; iProducer < N_PRODUCERS; ++iProducer ) {
		SIR_TEST( producers[iProducer].start( eventProducer, &context ) );
	}
	SIR_TEST( awakened.load() == 0 );
	start.store( true, std::memory_order_release );
	event.wait();
	for ( uint32_t iProducer = 0; iProducer < N_PRODUCERS; ++iProducer ) {
		SIR_TEST( producers[iProducer].join() );
	}
	for ( uint32_t iWaiter = 0; iWaiter < 3; ++iWaiter ) {
		SIR_TEST( waiters[iWaiter].join() );
	}
	SIR_TEST( event.isComplete() );
	SIR_TEST( awakened.load() == 3 );
	event.countDown( UINT32_MAX );
	SIR_TEST( event.isComplete() );
	SIRCountDownEvent complete( 0 );
	complete.wait();
	SIR_TEST( complete.isComplete() );
}

// Multiple producers must publish their writes before any waiter observes
// completion. Repeated rounds exercise final-decrement / sleep races.
struct SIREventPublicationTest
{
	SIRCountDownEvent *pEvent;
	uint32_t *pValues;
	std::atomic<uint32_t> *pErrors;
	uint32_t iProducer;
};
static void eventPublicationProducer( void *pUserData )
{
	SIREventPublicationTest *pTest = ( SIREventPublicationTest * )pUserData;
	pTest->pValues[pTest->iProducer] = pTest->iProducer + 100;
	pTest->pEvent->countDown();
}

static void eventPublicationWaiter( void *pUserData )
{
	SIREventPublicationTest *pTest = ( SIREventPublicationTest * )pUserData;
	pTest->pEvent->wait();
	if ( !pTest->pEvent->isComplete() ) {
		pTest->pErrors->fetch_add( 1 );
	}
	for ( uint32_t iProducer = 0; iProducer < 4; ++iProducer ) {
		if ( pTest->pValues[iProducer] != iProducer + 100 ) {
			pTest->pErrors->fetch_add( 1 );
		}
	}
}

static void testCountDownEventPublication( void )
{
	constexpr uint32_t N_ROUNDS = 64;
	constexpr uint32_t N_PRODUCERS = 4;
	constexpr uint32_t N_WAITERS = 3;

	for ( uint32_t iRound = 0; iRound < N_ROUNDS; ++iRound ) {
		SIRCountDownEvent event( N_PRODUCERS );
		std::atomic<uint32_t> errors( 0 );
		uint32_t values[N_PRODUCERS] = {};
		SIRThread producers[N_PRODUCERS];
		SIRThread waiters[N_WAITERS];
		SIREventPublicationTest contexts[N_PRODUCERS];
		for ( uint32_t iProducer = 0; iProducer < N_PRODUCERS; ++iProducer ) {
			contexts[iProducer] = { &event, values, &errors, iProducer };
		}
		for ( uint32_t iWaiter = 0; iWaiter < N_WAITERS; ++iWaiter ) {
			SIR_TEST( waiters[iWaiter].start( eventPublicationWaiter, &contexts[0] ) );
		}
		for ( uint32_t iProducer = 0; iProducer < N_PRODUCERS; ++iProducer ) {
			SIR_TEST( producers[iProducer].start( eventPublicationProducer, &contexts[iProducer] ) );
		}
		for ( uint32_t iProducer = 0; iProducer < N_PRODUCERS; ++iProducer ) {
			SIR_TEST( producers[iProducer].join() );
		}
		for ( uint32_t iWaiter = 0; iWaiter < N_WAITERS; ++iWaiter ) {
			SIR_TEST( waiters[iWaiter].join() );
		}
		SIR_TEST( errors.load() == 0 );
		SIR_TEST( event.isComplete() );
		event.countDown( UINT32_MAX );
		SIR_TEST( event.isComplete() );
	}

	SIRCountDownEvent saturated( 5 );
	saturated.countDown( 0 );
	SIR_TEST( !saturated.isComplete() );
	saturated.countDown( 2 );
	SIR_TEST( !saturated.isComplete() );
	saturated.countDown( UINT32_MAX );
	SIR_TEST( saturated.isComplete() );
	saturated.wait();
	saturated.countDown();
}

struct SIRBarrierTest
{
	SIRBarrier *pBarrier;
	std::atomic<uint32_t> *pCounts;
	std::atomic<uint32_t> *pLeaders;
	std::atomic<uint32_t> *pErrors;
	uint32_t nThreads;
	uint32_t nRounds;
};
static void barrierWorker( void *pUserData )
{
	SIRBarrierTest *pTest = ( SIRBarrierTest * )pUserData;
	for ( uint32_t iRound = 0; iRound < pTest->nRounds; ++iRound ) {
		pTest->pCounts[iRound].fetch_add( 1, std::memory_order_seq_cst );
		if ( pTest->pBarrier->arriveAndWait() ) {
			pTest->pLeaders->fetch_add( 1 );
		}
		if ( pTest->pCounts[iRound].load( std::memory_order_acquire ) != pTest->nThreads ) {
			pTest->pErrors->fetch_add( 1 );
		}
		if ( pTest->pBarrier->arriveAndWait() ) {
			pTest->pLeaders->fetch_add( 1 );
		}
	}
}

static void testBarrier( void )
{
	constexpr uint32_t N_THREADS = 5;
	constexpr uint32_t N_ROUNDS = 200;
	SIRBarrier barrier( N_THREADS );
	std::atomic<uint32_t> counts[N_ROUNDS];
	std::atomic<uint32_t> leaders( 0 );
	std::atomic<uint32_t> errors( 0 );
	SIRThread workers[N_THREADS];
	SIRBarrierTest context = { &barrier, counts, &leaders, &errors, N_THREADS, N_ROUNDS };

	for ( uint32_t iThread = 0; iThread < N_THREADS; ++iThread ) {
		SIR_TEST( workers[iThread].start( barrierWorker, &context ) );
	}
	for ( uint32_t iThread = 0; iThread < N_THREADS; ++iThread ) {
		SIR_TEST( workers[iThread].join() );
	}
	SIR_TEST( errors.load() == 0 );
	SIR_TEST( leaders.load() == 2 * N_ROUNDS );
	for ( uint32_t iRound = 0; iRound < N_ROUNDS; ++iRound ) {
		SIR_TEST( counts[iRound].load() == N_THREADS );
	}
	SIRBarrier single( 1 );
	SIR_TEST( single.arriveAndWait() );
	SIR_TEST( single.arriveAndWait() );
}

struct SIRShortMetadataTest
{
	SIRShortMetadataMutex *pMutex;
	uint32_t *pValue;
	uint32_t nIterations;
};
static void shortMetadataWorker( void *pUserData )
{
	SIRShortMetadataTest *pTest = ( SIRShortMetadataTest * )pUserData;
	for ( uint32_t iIteration = 0; iIteration < pTest->nIterations; ++iIteration ) {
		SIRScopedLock<SIRShortMetadataMutex> guard( *pTest->pMutex );
		++*pTest->pValue;
	}
}

static void testShortMetadataMutex( void )
{
	constexpr uint32_t N_THREADS = 4;
	constexpr uint32_t N_ITERATIONS = 7000;
	SIRShortMetadataMutex mutex;
	SIRThread workers[N_THREADS];
	uint32_t nValue = 0;
	SIRShortMetadataTest context = { &mutex, &nValue, N_ITERATIONS };
	SIR_TEST( mutex.tryLock() );
	SIR_TEST( !mutex.tryLock() );
	mutex.unlock();
	for ( uint32_t iThread = 0; iThread < N_THREADS; ++iThread ) {
		SIR_TEST( workers[iThread].start( shortMetadataWorker, &context ) );
	}
	for ( uint32_t iThread = 0; iThread < N_THREADS; ++iThread ) {
		SIR_TEST( workers[iThread].join() );
	}
	SIR_TEST( nValue == N_THREADS * N_ITERATIONS );
}

struct SIRSingleWriterTest
{
	SIRSingleWriterReadMostlyMutex *pMutex;
	std::atomic<uint32_t> *pActiveReaders;
	std::atomic<uint32_t> *pWriterActive;
	std::atomic<uint32_t> *pErrors;
	uint32_t nIterations;
};
static void singleWriterReadWorker( void *pUserData )
{
	SIRSingleWriterTest *pTest = ( SIRSingleWriterTest * )pUserData;
	for ( uint32_t iIteration = 0; iIteration < pTest->nIterations; ++iIteration ) {
		pTest->pMutex->lockRead();
		pTest->pActiveReaders->fetch_add( 1, std::memory_order_seq_cst );
		if ( pTest->pWriterActive->load( std::memory_order_seq_cst ) != 0 ) {
			pTest->pErrors->fetch_add( 1 );
		}
		SIRThread::cpuRelax();
		pTest->pActiveReaders->fetch_sub( 1, std::memory_order_seq_cst );
		pTest->pMutex->unlockRead();
	}
}

static void singleWriterWriteWorker( void *pUserData )
{
	SIRSingleWriterTest *pTest = ( SIRSingleWriterTest * )pUserData;
	for ( uint32_t iIteration = 0; iIteration < pTest->nIterations; ++iIteration ) {
		pTest->pMutex->lock();
		pTest->pWriterActive->store( 1, std::memory_order_seq_cst );
		if ( pTest->pActiveReaders->load( std::memory_order_seq_cst ) != 0 ) {
			pTest->pErrors->fetch_add( 1 );
		}
		SIRThread::cpuRelax();
		pTest->pWriterActive->store( 0, std::memory_order_seq_cst );
		pTest->pMutex->unlock();
	}
}

static void testSingleWriterReadMostlyMutex( void )
{
	constexpr uint32_t N_READERS = 4;
	constexpr uint32_t N_ROUNDS = 6000;
	SIRSingleWriterReadMostlyMutex mutex;
	std::atomic<uint32_t> nReaders( 0 );
	std::atomic<uint32_t> nWriterActive( 0 );
	std::atomic<uint32_t> nErrors( 0 );
	SIRSingleWriterTest context = { &mutex, &nReaders, &nWriterActive, &nErrors, N_ROUNDS };
	SIRThread readers[N_READERS];
	SIRThread writer;

	SIR_TEST( mutex.tryLockRead() );
	SIR_TEST( mutex.tryLockRead() );
	SIR_TEST( !mutex.tryLock() );
	mutex.unlockRead();
	mutex.unlockRead();
	SIR_TEST( mutex.tryLock() );
	SIR_TEST( !mutex.tryLockRead() );
	mutex.unlock();
	SIR_TEST( mutex.tryLockRead() );
	mutex.unlockRead();

	for ( uint32_t iReader = 0; iReader < N_READERS; ++iReader ) {
		SIR_TEST( readers[iReader].start( singleWriterReadWorker, &context ) );
	}
	SIR_TEST( writer.start( singleWriterWriteWorker, &context ) );
	for ( uint32_t iReader = 0; iReader < N_READERS; ++iReader ) {
		SIR_TEST( readers[iReader].join() );
	}
	SIR_TEST( writer.join() );
	SIR_TEST( nErrors.load() == 0 );
	SIR_TEST( nReaders.load() == 0 );
	SIR_TEST( nWriterActive.load() == 0 );
}

int main( void )
{
	testSingleWriterReadMostlyMutex();
	testShortMetadataMutex();
	testTicketLock();
	testMCSLock();
	testMCSOrderedHandoff();
	testAdaptiveMutex();
	testReadWriteMutex();
	testReadWriteSleepingReaders();
	testReadWriteWriterPreference();
	testReadMostlyMutex();
	testReadMostlyBlockedWakeup();
	testReadMostlyWriterPreference();
	testCountDownEvent();
	testCountDownEventPublication();
	testBarrier();
	return 0;
}
