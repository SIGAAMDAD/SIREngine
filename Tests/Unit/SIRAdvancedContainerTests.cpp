/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til
This Source Code Form is subject to the terms of the Mozilla Public License, v2.
===========================================================================
*/
#include <Core/Containers/Associative/Ordered/SIRPackedMemoryMap.h>
#include <Core/Containers/Associative/Hashed/SIRFrozenHashIndex.h>
#include <Core/Containers/Associative/Ordered/SIRFrozenSortedIndex.h>
#include <Core/Containers/Sequences/SIRColony.h>
#include <Core/Containers/Associative/Hashed/SIRAdaptiveSmallMap.h>
#include <Core/Containers/Graphs/SIRCSRBuilder.h>
#include <Core/Containers/Bitwise/SIRRankSelectBitVector.h>
#include <Core/Containers/Bitwise/SIREliasFanoSet.h>
#include <Core/Containers/Bitwise/SIRBinaryFuseFilter.h>
#include <Core/Containers/Sequences/SIRAoSoABlockVector.h>
#include <Core/Containers/Associative/Hashed/SIRReadMostlyMap.h>
#include <Core/Containers/Bitwise/SIRAdaptiveRoaringDirectory.h>
#include <Core/Containers/Concurrent/SIRS3FIFOIndex.h>
#include <Core/Containers/Concurrent/SIRTinyLFUAdmissionIndex.h>
#include <Core/Containers/Graphs/SIRCellCSRIndex.h>
#include <Core/Containers/Graphs/SIRPackedCSRGraph.h>
#include <Core/Containers/Concurrent/SIRBatchMpmcQueue.h>
#include <Core/Containers/Concurrent/SIRHierarchicalTimingWheel.h>
#include <Core/Containers/Associative/Ordered/SIRCompactSparseMultimap.h>
#include <Core/Containers/Bitwise/SIRSuccinctWaveletMatrix.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <map>
#include <set>
#include <algorithm>
#include <random>
#include <vector>
#include <Core/Platform/Shared/Threading/SIRThread.h>
#include <atomic>
#include <stdexcept>

#define SIR_ASSERT( b )                                                                                                                    \
	do {                                                                                                                                   \
		if ( !( b ) ) {                                                                                                                    \
			fprintf( stderr, "Advanced container failure line %d: %s\n", __LINE__, #b );                                                   \
			abort();                                                                                                                       \
		}                                                                                                                                  \
	} while ( 0 )

struct SIRAdvancedTestAllocator
{
	size_t nLiveBytes = 0;
	size_t nPeakBytes = 0;
	uint32_t nAllocations = 0;
	uint32_t nFailAt = 0;
};

static void *allocateTracked( void *pContext, size_t nBytes, size_t nAlignment )
{
	SIRAdvancedTestAllocator *pState = ( SIRAdvancedTestAllocator * )pContext;
	++pState->nAllocations;
	if ( pState->nFailAt == pState->nAllocations ) {
		return nullptr;
	}
	void *pMemory = nullptr;
	if ( nAlignment < sizeof( void * ) ) {
		nAlignment = sizeof( void * );
	}
#if defined( _MSC_VER )
	pMemory = _aligned_malloc( nBytes, nAlignment );
#else
	if ( posix_memalign( &pMemory, nAlignment, nBytes ) != 0 ) {
		pMemory = nullptr;
	}
#endif
	if ( pMemory != nullptr ) {
		pState->nLiveBytes += nBytes;
		if ( pState->nLiveBytes > pState->nPeakBytes ) {
			pState->nPeakBytes = pState->nLiveBytes;
		}
	}
	return pMemory;
}

static void deallocateTracked( void *pContext, void *pMemory, size_t nBytes, size_t )
{
	SIRAdvancedTestAllocator *pState = ( SIRAdvancedTestAllocator * )pContext;
	SIR_ASSERT( pState->nLiveBytes >= nBytes );
	pState->nLiveBytes -= nBytes;
#if defined( _MSC_VER )
	_aligned_free( pMemory );
#else
	free( pMemory );
#endif
}

static SIRContainerAllocator allocator( SIRAdvancedTestAllocator *pState ) noexcept
{
	return { pState, allocateTracked, deallocateTracked, 771, 17 };
}

static void testFrozen( const SIRContainerAllocator *pAllocator, SIRAdvancedTestAllocator *pState )
{
	SIRFrozenSortedIndex<int, int> sorted( pAllocator );
	SIRFrozenSortedIndex<int, int>::SIREntry values[] = { { 1, 11 }, { 5, 15 }, { 6, 16 }, { 20, 30 } };
	SIR_ASSERT( sorted.tryBuildSorted( values, 4 ) == ContainerOk );
	SIR_ASSERT( sorted.getSize() == 4 && *sorted.find( 5 ) == 15 && sorted.find( 7 ) == nullptr );
	SIR_ASSERT( sorted.tryBuildSorted( values, 0 ) == ContainerOk && sorted.getSize() == 0 );
	SIR_ASSERT( sorted.tryBuildSorted( values, 4 ) == ContainerOk );
	values[1].key = 1;
	SIR_ASSERT( sorted.tryBuildSorted( values, 4 ) == ContainerInvalidArgument );
	SIR_ASSERT( sorted.getSize() == 4 && *sorted.find( 5 ) == 15 );
	values[1].key = 5;
	pState->nFailAt = pState->nAllocations + 1;
	SIR_ASSERT( sorted.tryBuildSorted( values, 4 ) == ContainerOutOfMemory );
	pState->nFailAt = 0;
	SIR_ASSERT( *sorted.find( 5 ) == 15 );
	SIRFrozenHashIndex<uint32_t, uint32_t> frozen( pAllocator );
	SIRFrozenHashIndex<uint32_t, uint32_t>::SIREntry hashValues[400];
	for ( uint32_t iIndex = 0; iIndex < 400; ++iIndex ) {
		hashValues[iIndex] = { iIndex * 2654435761u, iIndex + 3 };
	}
	SIR_ASSERT( frozen.tryBuild( hashValues, 400 ) == ContainerOk );
	for ( uint32_t iIndex = 0; iIndex < 400; ++iIndex ) {
		SIR_ASSERT( frozen.find( hashValues[iIndex].key ) != nullptr );
		SIR_ASSERT( *frozen.find( hashValues[iIndex].key ) == iIndex + 3 );
	}
	SIR_ASSERT( frozen.find( 99993 ) == nullptr );
	hashValues[4].key = hashValues[3].key;
	SIR_ASSERT( frozen.tryBuild( hashValues, 400 ) == ContainerInvalidArgument );
	SIR_ASSERT( *frozen.find( hashValues[5].key ) == 8 );
}

struct alignas( 128 ) SIRStableObject
{
	static uint32_t s_nLive;
	uint64_t nData[16]{};
	explicit SIRStableObject( uint64_t nValue ) noexcept
	{
		nData[0] = nValue;
		++s_nLive;
	}
	~SIRStableObject( void ) noexcept
	{
		--s_nLive;
	}
};
uint32_t SIRStableObject::s_nLive = 0;

static void testColonyAndSmall( const SIRContainerAllocator *pAllocator, SIRAdvancedTestAllocator *pState )
{
	{
		SIRColony<SIRStableObject, 16> colony( pAllocator );
		SIRStableObject *szPointers[300]{};
		for ( uint32_t iIndex = 0; iIndex < 300; ++iIndex ) {
			SIR_ASSERT( colony.tryEmplace( &szPointers[iIndex], iIndex * 7 ) == ContainerOk );
			SIR_ASSERT( ( ( uintptr_t )szPointers[iIndex] & 127 ) == 0 );
		}
		for ( uint32_t iIndex = 0; iIndex < 300; iIndex += 2 ) {
			SIR_ASSERT( colony.erase( szPointers[iIndex] ) );
		}
		for ( uint32_t iIndex = 1; iIndex < 300; iIndex += 2 ) {
			SIR_ASSERT( szPointers[iIndex]->nData[0] == iIndex * 7 );
		}
		for ( uint32_t iIndex = 0; iIndex < 150; ++iIndex ) {
			SIRStableObject *pValue = nullptr;
			SIR_ASSERT( colony.tryEmplace( &pValue, uint64_t( 900 + iIndex ) ) == ContainerOk );
		}
		uint32_t nVisited = 0;
		colony.forEach( [&]( const SIRStableObject& ) { ++nVisited; } );
		SIR_ASSERT( nVisited == 300 && colony.getSize() == 300 );
		colony.clear();
		SIR_ASSERT( SIRStableObject::s_nLive == 0 );
	}
	{
		SIRAdaptiveSmallMap<uint32_t, uint32_t, 4> small( pAllocator );
		for ( uint32_t iIndex = 0; iIndex < 4; ++iIndex ) {
			SIR_ASSERT( small.tryInsert( iIndex, iIndex + 7 ) == ContainerOk );
		}
		SIR_ASSERT( !small.isHashed() && small.getSize() == 4 );
		pState->nFailAt = pState->nAllocations + 1;
		SIR_ASSERT( small.tryInsert( 99, 12 ) == ContainerOutOfMemory );
		pState->nFailAt = 0;
		SIR_ASSERT( !small.isHashed() && small.getSize() == 4 );
		SIR_ASSERT( small.tryInsert( 99, 12 ) == ContainerOk && small.isHashed() );
		SIR_ASSERT( small.erase( 99 ) && !small.erase( 99 ) );
		for ( uint32_t iIndex = 0; iIndex < 4; ++iIndex ) {
			SIR_ASSERT( *small.find( iIndex ) == iIndex + 7 );
		}
	}
}

static void testBitIndexes( const SIRContainerAllocator *pAllocator )
{
	std::mt19937 rng( 778 );
	for ( uint32_t nSize : { 0u, 1u, 63u, 64u, 65u, 129u, 3000u } ) {
		const uint32_t nWords = ( nSize + 63 ) / 64;
		std::vector<uint64_t> bits( nWords, 0 );
		for ( uint32_t iIndex = 0; iIndex < nSize; ++iIndex ) {
			if ( ( rng() % 5 ) == 0 ) {
				bits[iIndex / 64] |= uint64_t( 1 ) << ( iIndex % 64 );
			}
		}
		SIRRankSelectBitVector index( pAllocator );
		SIR_ASSERT( index.tryBuild( bits.empty() ? nullptr : bits.data(), nSize ) == ContainerOk );
		uint32_t nOnes = 0;
		for ( uint32_t iIndex = 0; iIndex < nSize; ++iIndex ) {
			SIR_ASSERT( index.rank1( iIndex ) == nOnes );
			if ( ( bits[iIndex / 64] >> ( iIndex % 64 ) ) & 1 ) {
				SIR_ASSERT( index.select1( nOnes ) == iIndex );
				++nOnes;
			}
		}
		SIR_ASSERT( index.rank1( nSize ) == nOnes && index.getOnes() == nOnes );
		SIR_ASSERT( index.select1( nOnes ) == UINT32_MAX );
	}
	const uint64_t szValues[] = { 0, 1, 3, 7, 8, 1025, 65536, ( uint64_t( 1 ) << 50 ) + 11 };
	SIREliasFanoSet ef( pAllocator );
	SIR_ASSERT( ef.tryBuildSorted( szValues, 8 ) == ContainerOk );
	for ( uint32_t iIndex = 0; iIndex < 8; ++iIndex ) {
		SIR_ASSERT( ef.select( iIndex ) == szValues[iIndex] && ef.contains( szValues[iIndex] ) );
	}
	SIR_ASSERT( !ef.contains( 9 ) && ef.select( 8 ) == UINT64_MAX );
	const uint64_t szInvalid[] = { 1, 1 };
	SIR_ASSERT( ef.tryBuildSorted( szInvalid, 2 ) == ContainerInvalidArgument );
	SIRBinaryFuseFilter filter( pAllocator );
	std::vector<uint64_t> positives;
	for ( uint32_t iIndex = 0; iIndex < 1024; ++iIndex ) {
		positives.push_back( ( uint64_t )iIndex * 0x9e3779b97f4a7c15ull );
	}
	SIR_ASSERT( filter.tryBuild( positives.data(), ( uint32_t )positives.size() ) == ContainerOk );
	for ( uint64_t nKey : positives ) {
		SIR_ASSERT( filter.mayContain( nKey ) );
	}
	SIR_ASSERT( filter.tryBuild( szInvalid, 2 ) == ContainerInvalidArgument );
	SIRBinaryFuseFilter empty( pAllocator );
	SIR_ASSERT( empty.tryBuild( nullptr, 0 ) == ContainerOk );
	SIR_ASSERT( !empty.mayContain( 7 ) );
	for ( uint32_t nItems : { 1u, 2u, 7u, 64u, 512u, 8192u } ) {
		SIRBinaryFuseFilter target( pAllocator );
		std::vector<uint64_t> keys;
		for ( uint32_t iIndex = 0; iIndex < nItems; ++iIndex ) {
			keys.push_back( ( uint64_t )rng() * 0xa0761d6478bd642full + iIndex );
		}
		SIR_ASSERT( target.tryBuild( keys.data(), nItems ) == ContainerOk );
		for ( uint64_t nKey : keys ) {
			SIR_ASSERT( target.mayContain( nKey ) );
		}
	}
	SIRSuccinctWaveletMatrix wavelet( pAllocator );
	std::vector<uint32_t> symbols( 2000 );
	for ( uint32_t& nValue : symbols ) {
		nValue = rng() % 29;
	}
	SIR_ASSERT( wavelet.tryBuild( symbols.data(), ( uint32_t )symbols.size(), 5 ) == ContainerOk );
	for ( uint32_t iIndex = 0; iIndex < symbols.size(); ++iIndex ) {
		SIR_ASSERT( wavelet.access( iIndex ) == symbols[iIndex] );
	}
	for ( uint32_t nKey = 0; nKey < 30; ++nKey ) {
		uint32_t nExpected = 0;
		for ( uint32_t iIndex = 0; iIndex < symbols.size(); ++iIndex ) {
			SIR_ASSERT( wavelet.rank( nKey, iIndex ) == nExpected );
			if ( symbols[iIndex] == nKey ) {
				SIR_ASSERT( wavelet.select( nKey, nExpected ) == iIndex );
				++nExpected;
			}
		}
		SIR_ASSERT( wavelet.rank( nKey, ( uint32_t )symbols.size() ) == nExpected );
		SIR_ASSERT( wavelet.select( nKey, nExpected ) == UINT32_MAX );
	}
}

struct SIRAoSoAAliasingValue
{
	static bool s_bThrowCopy;
	uint32_t nValue = 0;
	SIRAoSoAAliasingValue( void ) noexcept = default;
	explicit SIRAoSoAAliasingValue( uint32_t nInput ) noexcept : nValue( nInput )
	{
	}
	SIRAoSoAAliasingValue( const SIRAoSoAAliasingValue& other ) : nValue( other.nValue )
	{
		if ( s_bThrowCopy ) {
			throw std::runtime_error( "deliberate AoSoA copy failure" );
		}
	}
	SIRAoSoAAliasingValue& operator=( const SIRAoSoAAliasingValue& other ) noexcept
	{
		nValue = other.nValue;
		return *this;
	}
};
bool SIRAoSoAAliasingValue::s_bThrowCopy = false;

static void testAliasingAndRollback( const SIRContainerAllocator *pAllocator )
{
	SIRAoSoABlockVector<SIRAoSoAAliasingValue, SIRAoSoAAliasingValue, 2> blocked( pAllocator );
	SIRAoSoAAliasingValue first( 10 );
	SIRAoSoAAliasingValue second( 20 );
	SIR_ASSERT( blocked.tryEmplaceBack( first, second ) == ContainerOk );
	SIR_ASSERT( blocked.tryEmplaceBack( first, second ) == ContainerOk );
	const SIRAoSoAAliasingValue *pOriginal = blocked.tryGetFirst( 0 );
	const SIRAoSoAAliasingValue *pOther = blocked.tryGetSecond( 1 );
	SIR_ASSERT( blocked.tryEmplaceBack( *pOriginal, *pOther ) == ContainerOk );
	SIR_ASSERT( blocked.getSize() == 3 );
	SIR_ASSERT( blocked.tryGetFirst( 2 )->nValue == 10 && blocked.tryGetSecond( 2 )->nValue == 20 );
	const uint32_t nBefore = blocked.getSize();
	SIRAoSoAAliasingValue::s_bThrowCopy = true;
	bool bThrown = false;
	try {
		blocked.tryEmplaceBack( first, second );
	} catch ( const std::runtime_error& ) {
		bThrown = true;
	}
	SIRAoSoAAliasingValue::s_bThrowCopy = false;
	SIR_ASSERT( bThrown && blocked.getSize() == nBefore );
	SIR_ASSERT( blocked.tryGetFirst( 2 )->nValue == 10 );

	SIRPackedCSRGraph<uint64_t> graph( pAllocator );
	SIR_ASSERT( graph.tryInitialize( 4, 1 ) == ContainerOk );
	SIR_ASSERT( graph.tryAddEdge( 0, 1, uint64_t( 1234 ) ) == ContainerOk );
	const uint64_t *pAliased = nullptr;
	graph.forEachEdge( 0, [&]( uint32_t, const uint64_t& nValue ) { pAliased = &nValue; } );
	SIR_ASSERT( pAliased != nullptr );
	SIR_ASSERT( graph.tryAddEdge( 0, 2, *pAliased ) == ContainerOk );
	uint32_t nCopied = 0;
	graph.forEachEdge( 0, [&]( uint32_t, const uint64_t& nValue ) {
		SIR_ASSERT( nValue == 1234 );
		++nCopied;
	} );
	SIR_ASSERT( nCopied == 2 );
}

static void testPackedAndGraphs( const SIRContainerAllocator *pAllocator )
{
	SIRPackedMemoryMap<uint32_t, uint32_t> map( pAllocator );
	std::map<uint32_t, uint32_t> oracle;
	std::mt19937 rng( 149 );
	for ( uint32_t iIndex = 0; iIndex < 3000; ++iIndex ) {
		uint32_t nKey = rng() % 500;
		if ( ( rng() & 3 ) == 0 ) {
			SIR_ASSERT( map.erase( nKey ) == ( oracle.erase( nKey ) != 0 ) );
		} else if ( oracle.count( nKey ) == 0 ) {
			SIR_ASSERT( map.tryInsert( nKey, iIndex ) == ContainerOk );
			oracle[nKey] = iIndex;
		}
		if ( iIndex % 100 == 0 ) {
			std::vector<std::pair<uint32_t, uint32_t>> seen;
			map.forEach( [&]( uint32_t nFound, uint32_t nValue ) { seen.emplace_back( nFound, nValue ); } );
			SIR_ASSERT( seen.size() == oracle.size() );
			uint32_t iSeen = 0;
			for ( const auto& pair : oracle ) {
				SIR_ASSERT( seen[iSeen].first == pair.first && seen[iSeen].second == pair.second );
				++iSeen;
			}
		}
	}
	SIRAoSoABlockVector<int, float, 8> aosoa( pAllocator );
	for ( uint32_t iIndex = 0; iIndex < 1000; ++iIndex ) {
		SIR_ASSERT( aosoa.tryEmplaceBack( iIndex * 3, iIndex * 0.25f ) == ContainerOk );
	}
	for ( uint32_t iIndex = 0; iIndex < 1000; ++iIndex ) {
		SIR_ASSERT( *aosoa.tryGetFirst( iIndex ) == ( int )( iIndex * 3 ) );
		SIR_ASSERT( *aosoa.tryGetSecond( iIndex ) == iIndex * 0.25f );
	}
	SIRCSRBuilder<uint32_t> builder( pAllocator, 64 );
	SIRPackedCSRGraph<uint32_t> dynamic( pAllocator );
	SIR_ASSERT( dynamic.tryInitialize( 64, 2 ) == ContainerOk );
	for ( uint32_t iIndex = 0; iIndex < 1000; ++iIndex ) {
		const uint32_t iSource = iIndex % 64;
		const uint32_t iDestination = ( iIndex * 17 ) % 64;
		SIR_ASSERT( builder.tryAddEdge( iSource, iDestination, iIndex ) == ContainerOk );
		SIR_ASSERT( dynamic.tryAddEdge( iSource, iDestination, iIndex ) == ContainerOk );
	}
	SIRCSRGraph<uint32_t> frozen( pAllocator );
	SIR_ASSERT( builder.tryFreeze( frozen ) == ContainerOk && frozen.getEdgeCount() == 1000 );
	uint32_t nDynamic = 0;
	for ( uint32_t iSource = 0; iSource < 64; ++iSource ) {
		dynamic.forEachEdge( iSource, [&]( uint32_t, uint32_t ) { ++nDynamic; } );
	}
	SIR_ASSERT( nDynamic == 1000 && dynamic.getEdgeCount() == 1000 );
	SIR_ASSERT( dynamic.eraseEdge( 0, 0 ) && dynamic.getEdgeCount() == 999 );
	SIRCellCSRIndex<uint32_t, uint32_t> cell( pAllocator );
	SIRCellCSRIndex<uint32_t, uint32_t>::SIREntry entries[100];
	for ( uint32_t iIndex = 0; iIndex < 100; ++iIndex ) {
		entries[iIndex] = { iIndex % 7, iIndex };
	}
	SIR_ASSERT( cell.tryBuild( entries, 100 ) == ContainerOk );
	const uint32_t *pRange = nullptr;
	uint32_t nRange = 0;
	SIR_ASSERT( cell.find( 3, &pRange, &nRange ) && nRange == 14 );
	SIRCompactSparseMultimap<uint32_t, uint32_t> multi( pAllocator );
	SIRCompactSparseMultimap<uint32_t, uint32_t>::SIREntry mapEntries[100];
	for ( uint32_t iIndex = 0; iIndex < 100; ++iIndex ) {
		mapEntries[iIndex] = { iIndex % 7, iIndex };
	}
	SIR_ASSERT( multi.tryBuild( mapEntries, 100 ) == ContainerOk );
	SIR_ASSERT( multi.find( 3, &pRange, &nRange ) && nRange == 14 );
}

static void testRoaringAndCache( const SIRContainerAllocator *pAllocator )
{
	SIRAdaptiveRoaringDirectory bitmap( pAllocator );
	std::set<uint32_t> oracle;
	std::mt19937 rng( 993 );
	for ( uint32_t iIndex = 0; iIndex < 14000; ++iIndex ) {
		const uint32_t nValue = ( rng() & 1 ) ? rng() % 65536 : rng();
		if ( ( rng() & 3 ) == 0 ) {
			SIR_ASSERT( bitmap.erase( nValue ) == ( oracle.erase( nValue ) != 0 ) );
		} else {
			SIR_ASSERT( bitmap.tryAdd( nValue ) == ContainerOk );
			oracle.insert( nValue );
		}
		if ( iIndex % 1000 == 0 ) {
			std::vector<uint32_t> actual;
			bitmap.forEach( [&]( uint32_t nFound ) { actual.push_back( nFound ); } );
			SIR_ASSERT( actual.size() == oracle.size() );
			auto iterator = oracle.begin();
			for ( uint32_t iIndex = 0; iIndex < actual.size(); ++iIndex ) {
				SIR_ASSERT( actual[iIndex] == *iterator );
				++iterator;
			}
		}
	}
	SIRAdaptiveRoaringDirectory other( pAllocator );
	for ( uint32_t iIndex = 0; iIndex < 65536; ++iIndex ) {
		SIR_ASSERT( other.tryAdd( iIndex ) == ContainerOk );
	}
	SIR_ASSERT( bitmap.tryUnionWith( other ) == ContainerOk );
	for ( uint32_t iIndex = 0; iIndex < 65536; ++iIndex ) {
		SIR_ASSERT( bitmap.contains( iIndex ) );
	}
	SIRAdaptiveRoaringDirectory intersection( pAllocator );
	for ( uint32_t iIndex = 0; iIndex < 65536; ++iIndex ) {
		SIR_ASSERT( intersection.tryAdd( iIndex ) == ContainerOk );
	}
	SIRAdaptiveRoaringDirectory even( pAllocator );
	for ( uint32_t iIndex = 0; iIndex < 65536; iIndex += 2 ) {
		SIR_ASSERT( even.tryAdd( iIndex ) == ContainerOk );
	}
	SIR_ASSERT( intersection.tryIntersectWith( even ) == ContainerOk );
	SIR_ASSERT( intersection.getSize() == 32768 );
	for ( uint32_t iIndex = 0; iIndex < 65536; ++iIndex ) {
		SIR_ASSERT( intersection.contains( iIndex ) == ( iIndex % 2 == 0 ) );
	}
	SIR_ASSERT( intersection.tryIntersectWith( intersection ) == ContainerOk );
	SIR_ASSERT( intersection.getSize() == 32768 );
	SIR_ASSERT( intersection.tryIntersectWith( bitmap ) == ContainerOk );
	SIR_ASSERT( intersection.getSize() == 32768 );
	SIRS3FIFOIndex fifo( pAllocator );
	SIR_ASSERT( fifo.tryInitialize( 64, 16 ) == ContainerOk );
	for ( uint32_t iIndex = 0; iIndex < 1000; ++iIndex ) {
		bool bHit = false;
		SIR_ASSERT( fifo.tryAccess( iIndex % 200, &bHit ) == ContainerOk );
		SIR_ASSERT( fifo.getResidentCount() <= 64 && fifo.getGhostCount() <= 16 );
	}
	SIRTinyLFUAdmissionIndex tlfu( pAllocator );
	SIR_ASSERT( tlfu.tryInitialize( 256, 4096 ) == ContainerOk );
	for ( uint32_t iIndex = 0; iIndex < 1000; ++iIndex ) {
		tlfu.record( 7 );
	}
	SIR_ASSERT( tlfu.estimate( 7 ) >= tlfu.estimate( 12345678 ) );
}

static void testTiming( const SIRContainerAllocator *pAllocator )
{
	SIRHierarchicalTimingWheel wheel( pAllocator );
	SIRHierarchicalTimingWheel::SIRHandle handle{};
	SIR_ASSERT( wheel.trySchedule( 256, 18, &handle ) == ContainerOk );
	SIR_ASSERT( wheel.cancel( handle ) && !wheel.cancel( handle ) );
	for ( uint32_t iIndex = 0; iIndex < 1500; ++iIndex ) {
		SIR_ASSERT( wheel.trySchedule( iIndex % 1024, iIndex, &handle ) == ContainerOk );
	}
	std::vector<uint64_t> hits;
	wheel.advanceTo( 1030, [&]( uint64_t nPayload ) { hits.push_back( nPayload ); } );
	SIR_ASSERT( hits.size() == 1500 && wheel.getActiveCount() == 0 );
	for ( uint32_t iIndex = 0; iIndex < 1500; ++iIndex ) {
		bool bFound = false;
		for ( uint64_t nPayload : hits ) {
			if ( nPayload == iIndex ) {
				bFound = true;
				break;
			}
		}
		SIR_ASSERT( bFound );
	}
	SIR_ASSERT( wheel.trySchedule( 70000, 42, &handle ) == ContainerOk );
	wheel.advanceTo( 70000, [&]( uint64_t nPayload ) { SIR_ASSERT( nPayload == 42 ); } );
	SIR_ASSERT( wheel.getActiveCount() == 0 );
	// Callback-created same-tick entries must be processed before advancing.
	SIR_ASSERT( wheel.trySchedule( 70001, 31, &handle ) == ContainerOk );
	uint32_t nCallbacks = 0;
	wheel.advanceTo( 70001, [&]( uint64_t nPayload ) {
		++nCallbacks;
		if ( nPayload == 31 ) {
			SIRHierarchicalTimingWheel::SIRHandle nested{};
			SIR_ASSERT( wheel.trySchedule( 70001, 32, &nested ) == ContainerOk );
		}
	} );
	SIR_ASSERT( nCallbacks == 2 && wheel.getActiveCount() == 0 );
	SIRHierarchicalTimingWheel::SIRHandle selfHandle{};
	SIR_ASSERT( wheel.trySchedule( 70002, 76, &selfHandle ) == ContainerOk );
	wheel.advanceTo( 70002, [&]( uint64_t nPayload ) {
		SIR_ASSERT( nPayload == 76 );
		SIR_ASSERT( !wheel.cancel( selfHandle ) );
	} );
	SIR_ASSERT( wheel.getActiveCount() == 0 );
	SIR_ASSERT( wheel.trySchedule( 70003, 77, &handle ) == ContainerOk );
	bool bThrew = false;
	try {
		wheel.advanceTo( 70003, [&]( uint64_t ) { throw std::runtime_error( "timer callback failure" ); } );
	} catch ( const std::runtime_error& ) {
		bThrew = true;
	}
	SIR_ASSERT( bThrew && wheel.getActiveCount() == 1 );
	wheel.advanceTo( 70003, [&]( uint64_t nPayload ) { SIR_ASSERT( nPayload == 77 ); } );
	SIR_ASSERT( wheel.getActiveCount() == 0 );
}

struct SIRQueueThreadContext
{
	SIRBatchMpmcQueue<uint32_t> *pQueue;
	std::atomic<uint32_t> *pCounter;
	std::atomic<uint32_t> *pDuplicates;
	std::atomic<uint32_t> *pszSeen;
	uint32_t iWorker;
	uint32_t nItems;
};

static void queueProducer( void *pContext )
{
	SIRQueueThreadContext *pWorker = ( SIRQueueThreadContext * )pContext;
	for ( uint32_t iIndex = pWorker->iWorker; iIndex < pWorker->nItems; iIndex += 4 ) {
		while ( pWorker->pQueue->tryEnqueue( iIndex ) != ContainerOk ) {
		}
		pWorker->pCounter->fetch_add( 1 );
	}
}

static void queueConsumer( void *pContext )
{
	SIRQueueThreadContext *pWorker = ( SIRQueueThreadContext * )pContext;
	while ( pWorker->pCounter->load() < pWorker->nItems ) {
		uint32_t nValue = 0;
		if ( pWorker->pQueue->tryDequeue( &nValue ) != ContainerOk ) {
			continue;
		}
		if ( nValue >= pWorker->nItems ) {
			pWorker->pDuplicates->fetch_add( 1 );
		} else if ( pWorker->pszSeen[nValue].fetch_add( 1 ) != 0 ) {
			pWorker->pDuplicates->fetch_add( 1 );
		}
		pWorker->pCounter->fetch_add( 1 );
	}
}

struct SIRReadThreadContext
{
	SIRReadMostlyMap<uint32_t, uint32_t> *pSnapshots;
	std::atomic<bool> *pStop;
	std::atomic<uint32_t> *pErrors;
};

static void snapshotReader( void *pContext )
{
	SIRReadThreadContext *pWorker = ( SIRReadThreadContext * )pContext;
	while ( !pWorker->pStop->load() ) {
		auto guard = pWorker->pSnapshots->read();
		for ( uint32_t iIndex = 0; iIndex < 20; ++iIndex ) {
			const uint32_t *pValue = guard.find( iIndex );
			if ( pValue == nullptr ) {
				pWorker->pErrors->fetch_add( 1 );
			} else if ( *pValue != iIndex + 10 && *pValue != iIndex + 20 ) {
				pWorker->pErrors->fetch_add( 1 );
			}
		}
	}
}

struct SIRBatchThreadContext
{
	SIRBatchMpmcQueue<uint32_t> *pQueue;
	std::atomic<uint32_t> *pCounter;
	std::atomic<uint32_t> *pDuplicates;
	std::atomic<uint32_t> *pszSeen;
	uint32_t nItems;
};

static void batchProducer( void *pContext )
{
	SIRBatchThreadContext *pWorker = ( SIRBatchThreadContext * )pContext;
	constexpr uint32_t BATCH_SIZE = 8;
	for ( ;; ) {
		const uint32_t iFirst = pWorker->pCounter->fetch_add( BATCH_SIZE );
		if ( iFirst >= pWorker->nItems ) {
			break;
		}
		uint32_t szValues[BATCH_SIZE]{};
		for ( uint32_t iIndex = 0; iIndex < BATCH_SIZE; ++iIndex ) {
			szValues[iIndex] = iFirst + iIndex;
		}
		while ( pWorker->pQueue->tryEnqueueBatch( szValues, BATCH_SIZE ) != ContainerOk ) {
		}
	}
}

static void batchConsumer( void *pContext )
{
	SIRBatchThreadContext *pWorker = ( SIRBatchThreadContext * )pContext;
	constexpr uint32_t BATCH_SIZE = 8;
	while ( pWorker->pCounter->load() < pWorker->nItems ) {
		uint32_t szValues[BATCH_SIZE]{};
		if ( pWorker->pQueue->tryDequeueBatch( szValues, BATCH_SIZE ) != ContainerOk ) {
			continue;
		}
		for ( uint32_t iIndex = 0; iIndex < BATCH_SIZE; ++iIndex ) {
			const uint32_t nValue = szValues[iIndex];
			if ( nValue >= pWorker->nItems ) {
				pWorker->pDuplicates->fetch_add( 1 );
			} else if ( pWorker->pszSeen[nValue].fetch_add( 1 ) != 0 ) {
				pWorker->pDuplicates->fetch_add( 1 );
			}
		}
		pWorker->pCounter->fetch_add( BATCH_SIZE );
	}
}

static void testConcurrent( const SIRContainerAllocator *pAllocator )
{
	constexpr uint32_t PRODUCERS = 4;
	constexpr uint32_t CONSUMERS = 4;
	constexpr uint32_t COUNT = 30000;
	constexpr uint32_t BATCH_COUNT = 32768;
	SIRThread szThreads[PRODUCERS + CONSUMERS];

	SIRBatchMpmcQueue<uint32_t> queue( pAllocator );
	SIR_ASSERT( queue.tryInitialize( 256 ) == ContainerOk );
	uint32_t szInput[4] = { 11, 13, 17, 19 };
	uint32_t szOutput[4]{};
	SIR_ASSERT( queue.tryEnqueueBatch( szInput, 4 ) == ContainerOk );
	SIR_ASSERT( queue.tryDequeueBatch( szOutput, 4 ) == ContainerOk );
	SIR_ASSERT( szOutput[0] == 11 && szOutput[3] == 19 );

	std::atomic<uint32_t> nProduced( 0 );
	std::atomic<uint32_t> nConsumed( 0 );
	std::atomic<uint32_t> nDuplicates( 0 );
	std::atomic<uint32_t> szSeen[COUNT];
	for ( uint32_t iIndex = 0; iIndex < COUNT; ++iIndex ) {
		szSeen[iIndex].store( 0 );
	}
	SIRQueueThreadContext szProducers[PRODUCERS]{};
	SIRQueueThreadContext szConsumers[CONSUMERS]{};
	for ( uint32_t iWorker = 0; iWorker < PRODUCERS; ++iWorker ) {
		szProducers[iWorker] = { &queue, &nProduced, &nDuplicates, szSeen, iWorker, COUNT };
		SIR_ASSERT( szThreads[iWorker].start( queueProducer, &szProducers[iWorker] ) );
	}
	for ( uint32_t iWorker = 0; iWorker < CONSUMERS; ++iWorker ) {
		szConsumers[iWorker] = { &queue, &nConsumed, &nDuplicates, szSeen, iWorker, COUNT };
		SIR_ASSERT( szThreads[PRODUCERS + iWorker].start( queueConsumer, &szConsumers[iWorker] ) );
	}
	for ( uint32_t iWorker = 0; iWorker < PRODUCERS + CONSUMERS; ++iWorker ) {
		SIR_ASSERT( szThreads[iWorker].join() );
	}
	SIR_ASSERT( nProduced.load() == COUNT && nConsumed.load() == COUNT && nDuplicates.load() == 0 );
	for ( uint32_t iIndex = 0; iIndex < COUNT; ++iIndex ) {
		SIR_ASSERT( szSeen[iIndex].load() == 1 );
	}

	SIRReadMostlyMap<uint32_t, uint32_t> snapshots( pAllocator );
	SIRReadMostlyMap<uint32_t, uint32_t>::SIREntry szEntries[20];
	for ( uint32_t iIndex = 0; iIndex < 20; ++iIndex ) {
		szEntries[iIndex] = { iIndex, iIndex + 10 };
	}
	SIR_ASSERT( snapshots.tryPublish( szEntries, 20 ) == ContainerOk );
	std::atomic<bool> bStop( false );
	std::atomic<uint32_t> nErrors( 0 );
	SIRReadThreadContext szReaders[4]{};
	for ( uint32_t iWorker = 0; iWorker < 4; ++iWorker ) {
		szReaders[iWorker] = { &snapshots, &bStop, &nErrors };
		SIR_ASSERT( szThreads[iWorker].start( snapshotReader, &szReaders[iWorker] ) );
	}
	for ( uint32_t iIndex = 0; iIndex < 20; ++iIndex ) {
		szEntries[iIndex].value = iIndex + 20;
	}
	SIR_ASSERT( snapshots.tryPublish( szEntries, 20 ) == ContainerOk );
	bStop.store( true );
	for ( uint32_t iWorker = 0; iWorker < 4; ++iWorker ) {
		SIR_ASSERT( szThreads[iWorker].join() );
	}
	SIR_ASSERT( nErrors.load() == 0 );

	SIRBatchMpmcQueue<uint32_t> batched( pAllocator );
	SIR_ASSERT( batched.tryInitialize( 64 ) == ContainerOk );
	std::atomic<uint32_t> nNextProduce( 0 );
	std::atomic<uint32_t> nNextConsumed( 0 );
	std::atomic<uint32_t> nDuplicateBatch( 0 );
	std::atomic<uint32_t> szBatchSeen[BATCH_COUNT];
	for ( uint32_t iIndex = 0; iIndex < BATCH_COUNT; ++iIndex ) {
		szBatchSeen[iIndex].store( 0 );
	}
	SIRBatchThreadContext producer = { &batched, &nNextProduce, &nDuplicateBatch, szBatchSeen, BATCH_COUNT };
	SIRBatchThreadContext consumer = { &batched, &nNextConsumed, &nDuplicateBatch, szBatchSeen, BATCH_COUNT };
	for ( uint32_t iWorker = 0; iWorker < 4; ++iWorker ) {
		SIR_ASSERT( szThreads[iWorker].start( batchProducer, &producer ) );
	}
	for ( uint32_t iWorker = 0; iWorker < 4; ++iWorker ) {
		SIR_ASSERT( szThreads[4 + iWorker].start( batchConsumer, &consumer ) );
	}
	for ( uint32_t iWorker = 0; iWorker < 8; ++iWorker ) {
		SIR_ASSERT( szThreads[iWorker].join() );
	}
	SIR_ASSERT( nNextConsumed.load() == BATCH_COUNT && nDuplicateBatch.load() == 0 );
	for ( uint32_t iIndex = 0; iIndex < BATCH_COUNT; ++iIndex ) {
		SIR_ASSERT( szBatchSeen[iIndex].load() == 1 );
	}
}

int main( void )
{
	SIRAdvancedTestAllocator state;
	const SIRContainerAllocator alloc = allocator( &state );
	testFrozen( &alloc, &state );
	SIR_ASSERT( state.nLiveBytes == 0 );
	testColonyAndSmall( &alloc, &state );
	SIR_ASSERT( state.nLiveBytes == 0 );
	testBitIndexes( &alloc );
	SIR_ASSERT( state.nLiveBytes == 0 );
	testPackedAndGraphs( &alloc );
	testAliasingAndRollback( &alloc );
	SIR_ASSERT( state.nLiveBytes == 0 );
	testRoaringAndCache( &alloc );
	SIR_ASSERT( state.nLiveBytes == 0 );
	testTiming( &alloc );
	SIR_ASSERT( state.nLiveBytes == 0 );
	testConcurrent( &alloc );
	SIR_ASSERT( state.nLiveBytes == 0 );
	puts( "SIREngine advanced containers: 20 type smoke/differential suites passed" );
	return 0;
}
