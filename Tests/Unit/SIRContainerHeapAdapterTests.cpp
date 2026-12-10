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

#include <Core/Containers/SIRContainerHeapAdapter.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Containers/Sequences/SIRInlineVector.h>
#include <Core/Containers/Associative/Hashed/SIRFlatHashMap.h>
#include <Core/Containers/SIRString.h>
#include <Core/Containers/Sequences/SIRPagedArray.h>
#include <Core/Containers/Bitwise/SIRBitVector.h>
#include <Core/Containers/Adaptors/SIRRingBuffer.h>
#include <Core/Memory/Allocators/SIRCompactBucketAllocator.h>
#include <Core/Memory/Allocators/SIRFreeListAllocator.h>
#include <Core/Memory/Allocators/SIRBuddyAllocator.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Platform/Shared/Memory/SIRVirtualMemory.h>

#include <stdio.h>
#include <stdint.h>

#define SIR_TEST_CHECK( expression )                                                                                                       \
	do {                                                                                                                                   \
		if ( !( expression ) ) {                                                                                                           \
			fprintf( stderr, "Container heap adapter test failed at line %d: %s\n", __LINE__, #expression );                               \
			return false;                                                                                                                  \
		}                                                                                                                                  \
	} while ( 0 )

struct SIRTestAlignedValue
{
	uint64_t nValues[16];
};
class SIRContainerTestHeap
{
public:
	SIRMemoryManager m_Memory;
	SIRCompactBucketAllocator m_Small;
	SIRFreeListAllocator m_Medium;
	SIRBuddyAllocator m_Large;
	SIRGeneralHeap m_Heap;
	SIRContainerHeapAdapter m_Adapter;

	bool init( void )
	{
		const uint64_t nPage = SIRVirtualMemory::getPageSize();
		if ( nPage == 0 ) {
			return false;
		}
		const SIRMemoryConfig config = { nPage * 4096, nPage * 3072, nPage * 384, 12 };
		if ( !m_Memory.init( config ) ) {
			return false;
		}
		SIRMemorySegment *pSmall = m_Memory.createSegment( "container.small", nPage * 256, 0, MemoryDomainGameplay );
		SIRMemorySegment *pMedium = m_Memory.createSegment( "container.medium", nPage * 256, 0, MemoryDomainGameplay );
		SIRMemorySegment *pLarge = m_Memory.createSegment( "container.large", nPage * 1024, 0, MemoryDomainGameplay );
		if ( pSmall == nullptr || pMedium == nullptr || pLarge == nullptr ) {
			return false;
		}
		const SIRCompactBucketConfig bucketConfig = { 256, 16, 16384, 2, 0, 0 };
		if ( !m_Small.init( pSmall, bucketConfig ) || !m_Medium.init( pMedium ) || !m_Large.init( pLarge ) ) {
			return false;
		}
		const SIRGeneralHeapConfig heapConfig = { &m_Small, &m_Medium, nullptr, &m_Large, pSmall, pMedium, pLarge, 256, 4096, false };
		return m_Heap.init( heapConfig ) && m_Heap.attachThread() && m_Adapter.init( &m_Heap, MemoryDomainGameplay, 0x434F4E54u );
	}

	bool shutdown( void )
	{
		return m_Heap.detachThread() && m_Heap.shutdown() && m_Small.shutdown() && m_Medium.shutdown();
	}
};

static bool testBindingAndAllocations( SIRContainerTestHeap *pFixture )
{
	SIRContainerHeapAdapter wrongDomain;
	SIRContainerHeapAdapter unbound;
	SIR_TEST_CHECK( unbound.getAllocator() == nullptr );
	SIR_TEST_CHECK( !unbound.init( nullptr, MemoryDomainGameplay, 1 ) );
	SIR_TEST_CHECK( !wrongDomain.init( &pFixture->m_Heap, MemoryDomainAudio, 1 ) );
	SIR_TEST_CHECK( pFixture->m_Heap.isConfiguredForDomain( MemoryDomainGameplay ) );
	SIR_TEST_CHECK( !pFixture->m_Heap.isConfiguredForDomain( MemoryDomainCore ) );

	const SIRContainerAllocator *pAllocator = pFixture->m_Adapter.getAllocator();
	SIR_TEST_CHECK( pAllocator != nullptr && pAllocator->nDomainId == MemoryDomainGameplay );
	SIR_TEST_CHECK( pAllocator->nOwnerTag == 0x434F4E54u );

	const uint64_t nCoreBefore = pFixture->m_Memory.getDomainStats( MemoryDomainCore ).nCommittedBytes;
	const uint64_t nGameplayBefore = pFixture->m_Memory.getDomainStats( MemoryDomainGameplay ).nCommittedBytes;
	{
		SIRVector<uint8_t> small( pAllocator );
		SIRVector<uint8_t> medium( pAllocator );
		SIRVector<uint8_t> large( pAllocator );
		SIR_TEST_CHECK( small.tryResize( 64 ) == ContainerOk );
		SIR_TEST_CHECK( medium.tryResize( 1536 ) == ContainerOk );
		SIR_TEST_CHECK( large.tryResize( 32768 ) == ContainerOk );
		SIR_TEST_CHECK( pFixture->m_Heap.owns( small.data() ) && pFixture->m_Heap.owns( medium.data() ) &&
		                pFixture->m_Heap.owns( large.data() ) );
		SIR_TEST_CHECK( small.getSize() == 64 && medium.getSize() == 1536 && large.getSize() == 32768 );
		SIR_TEST_CHECK( small.getFootprint().nLiveDomainBytes >= 64 && large.getFootprint().nLiveDomainBytes >= 32768 );

		SIRVector<SIRTestAlignedValue> aligned( pAllocator );
		SIR_TEST_CHECK( aligned.tryResize( 16 ) == ContainerOk );
		SIR_TEST_CHECK( ( ( uintptr_t )aligned.data() % alignof( SIRTestAlignedValue ) ) == 0 );

		SIRInlineVector<uint32_t, 8> inlineValues( pAllocator );
		for ( uint32_t i = 0; i < 200; ++i ) {
			SIR_TEST_CHECK( inlineValues.tryPushBack( i ) == ContainerOk );
		}
		SIR_TEST_CHECK( inlineValues.getSize() == 200 );

		SIRFlatHashMap<uint32_t, uint32_t> hash( pAllocator );
		SIR_TEST_CHECK( hash.tryReserve( 512 ) == ContainerOk );
		for ( uint32_t i = 0; i < 256; ++i ) {
			SIR_TEST_CHECK( hash.tryInsert( i * 7, i ) == ContainerOk );
		}
		for ( uint32_t i = 0; i < 256; ++i ) {
			const uint32_t *pFound = hash.find( i * 7 );
			SIR_TEST_CHECK( pFound != nullptr && *pFound == i );
		}

		SIRString text( pAllocator );
		const char szPhrase[] = "A tracked container in the gameplay domain.";
		SIR_TEST_CHECK( text.tryAppendBytes( szPhrase, sizeof( szPhrase ) - 1 ) == ContainerOk );
		SIR_TEST_CHECK( text.getByteLength() == sizeof( szPhrase ) - 1 );

		SIRPagedArray<uint32_t, 64> pages( pAllocator );
		for ( uint32_t i = 0; i < 1024; ++i ) {
			SIR_TEST_CHECK( pages.tryEmplaceBack( i ) == ContainerOk );
		}
		SIR_TEST_CHECK( pages.tryGet( 1023 ) != nullptr && *pages.tryGet( 1023 ) == 1023 );

		SIRBitVector bits( pAllocator );
		SIR_TEST_CHECK( bits.tryResize( 16384 ) == ContainerOk );
		SIR_TEST_CHECK( bits.trySet( 16383, true ) == ContainerOk );

		SIRRingBuffer<uint32_t> ring( pAllocator );
		SIR_TEST_CHECK( ring.tryInitialize( 128 ) == ContainerOk );
		for ( uint32_t i = 0; i < 128; ++i ) {
			SIR_TEST_CHECK( ring.tryPushBack( i ) == ContainerOk );
		}
		SIR_TEST_CHECK( ring.tryPopFront() == ContainerOk );
	}
	const uint64_t nGameplayAfter = pFixture->m_Memory.getDomainStats( MemoryDomainGameplay ).nCommittedBytes;
	SIR_TEST_CHECK( nGameplayAfter >= nGameplayBefore );
	SIR_TEST_CHECK( pFixture->m_Memory.getDomainStats( MemoryDomainCore ).nCommittedBytes == nCoreBefore );
	SIR_TEST_CHECK( pFixture->m_Small.getLiveCount() == 0 );
	SIR_TEST_CHECK( pFixture->m_Medium.getAllocationCount() == 0 );
	SIR_TEST_CHECK( pFixture->m_Large.getAllocationCount() == 0 );
	return true;
}

static bool testDomainBudgetFailure( SIRContainerTestHeap *pFixture )
{
	const uint64_t nPage = SIRVirtualMemory::getPageSize();
	SIR_TEST_CHECK( pFixture->m_Large.trimUnusedPages() );
	const uint64_t nUsed = pFixture->m_Memory.getDomainStats( MemoryDomainGameplay ).nCommittedBytes;
	const uint64_t nLimit = nUsed == 0 ? nPage : nUsed;
	SIR_TEST_CHECK( pFixture->m_Memory.setDomainCommitLimit( MemoryDomainGameplay, nLimit ) );
	const SIRContainerAllocator *pAllocator = pFixture->m_Adapter.getAllocator();
	SIRVector<uint32_t> values( pAllocator );
	SIR_TEST_CHECK( values.tryResize( ( uint32_t )( nPage * 128 / sizeof( uint32_t ) ) ) == ContainerOutOfMemory );
	SIR_TEST_CHECK( values.getSize() == 0 && values.data() == nullptr );
	return true;
}

int main( void )
{
	SIRContainerTestHeap fixture;
	if ( !fixture.init() ) {
		fputs( "Unable to initialize real SIREngine container heap fixture\n", stderr );
		return 1;
	}
	if ( !testBindingAndAllocations( &fixture ) || !testDomainBudgetFailure( &fixture ) || !fixture.shutdown() ) {
		fputs( "Container allocator integration tests failed\n", stderr );
		return 1;
	}
	return 0;
}
