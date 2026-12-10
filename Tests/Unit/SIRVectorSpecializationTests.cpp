/* SIREngine MPLv2 - vector specialization regression tests. */
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Containers/Sequences/SIRVectorAppendWriter.h>
#include <Core/Containers/Sequences/SIRInlineVector.h>
#include <Core/Containers/Sequences/SIRInlineVectorAppendWriter.h>
#include <Core/Containers/Sequences/SIRStaticVector.h>
#include <Core/Containers/Sequences/SIRPagedArray.h>
#include <Core/Containers/Concurrent/SIRLockFreeVector.h>
#include <Core/Containers/Sequences/SIRVirtualVector.h>
#include <Core/Containers/Sequences/SIRPackedIntegerVectorBuilder.h>
#include <Core/Containers/Detail/SIRVectorAlgorithms.h>
#include <Core/Containers/SIRContainerArenaAdapter.h>
#include <Core/Containers/Sequences/SIRAoSoAMultiVector.h>
#include <Core/Containers/Sequences/SIRColony.h>
#include <vector>
#include <Core/Platform/Shared/Threading/SIRThread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdexcept>

#define CHECK( expr )                                                                                                                      \
	do {                                                                                                                                   \
		if ( !( expr ) ) {                                                                                                                 \
			fprintf( stderr, "FAIL line %d: %s\n", __LINE__, #expr );                                                                      \
			abort();                                                                                                                       \
		}                                                                                                                                  \
	} while ( 0 )

struct SIRTestAlloc
{
	uint64_t nLive = 0;
};

static void *alloc( void *pCtx, size_t nBytes, size_t nAlign )
{
	if ( nAlign < sizeof( void * ) ) {
		nAlign = sizeof( void * );
	}
	void *p = nullptr;
	if ( posix_memalign( &p, nAlign, nBytes ) != 0 ) {
		return nullptr;
	}
	( ( SIRTestAlloc * )pCtx )->nLive += nBytes;
	return p;
}

static void dealloc( void *pCtx, void *p, size_t nBytes, size_t )
{
	( ( SIRTestAlloc * )pCtx )->nLive -= nBytes;
	free( p );
}

struct SIRTestExpandableHeap
{
	alignas( 64 ) uint8_t szStorage[2048] = {};
	bool bAllocated = false;
	uint32_t nAllocations = 0;
};
static void *expandAllocate( void *pContext, size_t nBytes, size_t nAlignment )
{
	SIRTestExpandableHeap *pHeap = ( SIRTestExpandableHeap * )pContext;
	if ( pHeap->bAllocated || nBytes > sizeof( pHeap->szStorage ) || nAlignment > 64 ) {
		return nullptr;
	}
	pHeap->bAllocated = true;
	++pHeap->nAllocations;
	return pHeap->szStorage;
}
static void expandDeallocate( void *pContext, void *pPointer, size_t, size_t )
{
	SIRTestExpandableHeap *pHeap = ( SIRTestExpandableHeap * )pContext;
	CHECK( pHeap->bAllocated && pPointer == pHeap->szStorage );
	pHeap->bAllocated = false;
}
static bool tryExpandHeap( void *pContext, void *pPointer, size_t nOld, size_t nNew, size_t, size_t *pActual ) noexcept
{
	SIRTestExpandableHeap *pHeap = ( SIRTestExpandableHeap * )pContext;
	if ( !pHeap->bAllocated || pPointer != pHeap->szStorage || nOld > nNew || nNew > sizeof( pHeap->szStorage ) ) {
		return false;
	}
	*pActual = sizeof( pHeap->szStorage );
	return true;
}
static bool getUsableHeapSize( void *pContext, const void *pPointer, size_t, size_t, size_t *pActual ) noexcept
{
	SIRTestExpandableHeap *pHeap = ( SIRTestExpandableHeap * )pContext;
	if ( !pHeap->bAllocated || pPointer != pHeap->szStorage ) {
		return false;
	}
	*pActual = sizeof( pHeap->szStorage );
	return true;
}

struct SIRProducer
{
	SIRLockFreeVector<uint32_t> *pVector;
	uint32_t nStart;
	uint32_t nCount;
};

static void runProducer( void *p )
{
	SIRProducer *pTask = ( SIRProducer * )p;
	for ( uint32_t i = 0; i < pTask->nCount; ++i ) {
		uint32_t iIndex = UINT32_MAX;
		CHECK( pTask->pVector->tryEmplaceBack( &iIndex, pTask->nStart + i ) == ContainerOk );
		CHECK( iIndex < pTask->pVector->getCapacity() );
	}
}

struct SIRThrowCopy
{
	static int nLive;
	static int nCopiesUntilThrow;
	uint32_t nValue;
	explicit SIRThrowCopy( uint32_t n = 0 ) noexcept : nValue( n )
	{
		++nLive;
	}
	SIRThrowCopy( const SIRThrowCopy& other ) : nValue( other.nValue )
	{
		if ( nCopiesUntilThrow == 0 ) {
			throw std::runtime_error( "injected copy failure" );
		}
		if ( nCopiesUntilThrow > 0 ) {
			--nCopiesUntilThrow;
		}
		++nLive;
	}
	SIRThrowCopy( SIRThrowCopy&& other ) noexcept : nValue( other.nValue )
	{
		++nLive;
	}
	SIRThrowCopy& operator=( const SIRThrowCopy& ) = default;
	~SIRThrowCopy( void ) noexcept
	{
		--nLive;
	}
};
int SIRThrowCopy::nLive = 0;
int SIRThrowCopy::nCopiesUntilThrow = -1;

int main( void )
{
	SIRTestAlloc state;
	SIRContainerAllocator allocator = { &state, alloc, dealloc, 0, 100 };
	CHECK( SIRVectorStorage::calculateGrowth( UINT32_MAX - 2, UINT32_MAX - 1, nullptr ) == ContainerInvalidArgument );
	uint32_t nCapacity = 0;
	CHECK( SIRVectorStorage::calculateGrowth( UINT32_MAX - 2, UINT32_MAX - 1, &nCapacity ) == ContainerOk );
	CHECK( nCapacity == UINT32_MAX );
	CHECK( SIRVectorStorage::calculateGrowthForPolicy( 16, 17, ContainerGrowthDouble, &nCapacity ) == ContainerOk );
	CHECK( nCapacity == 32 );
	CHECK( SIRVectorStorage::calculateGrowthForPolicy( 16, 17, ContainerGrowthExact, &nCapacity ) == ContainerOk );
	CHECK( nCapacity == 17 );
	{
		SIRVector<uint32_t> vec( &allocator );
		uint32_t source[] = { 1, 2, 3, 4 };
		CHECK( vec.tryAppendRange( source, 4 ) == ContainerOk );
		CHECK( vec.getReadOnlyView().getSize() == 4 );
		CHECK( vec.getWriteOnlyView().tryWrite( 1, 17 ) == ContainerOk );
		CHECK( vec[1] == 17 );
		CHECK( vec.tryAppendRange( vec.data(), 2 ) == ContainerInvalidArgument );
		CHECK( vec.tryEraseRange( 1, 2 ) == ContainerOk );
		CHECK( vec.getSize() == 2 && vec[0] == 1 && vec[1] == 4 );
		{
			SIRVectorAppendWriter<uint32_t> writer( vec );
			CHECK( writer.tryBeginAppend( 3 ) == ContainerOk );
			CHECK( writer.tryEmplaceNext( 5 ) == ContainerOk );
			CHECK( writer.tryEmplaceNext( 6 ) == ContainerOk );
			CHECK( writer.commit() == ContainerBusy );
		}
		CHECK( vec.getSize() == 2 );
		{
			SIRVectorAppendWriter<uint32_t> writer( vec );
			CHECK( writer.tryBeginAppend( 2 ) == ContainerOk );
			CHECK( writer.tryEmplaceNext( 8 ) == ContainerOk );
			CHECK( writer.tryEmplaceNext( 9 ) == ContainerOk );
			CHECK( writer.commit() == ContainerOk );
		}
		CHECK( vec.getSize() == 4 && vec[2] == 8 && vec[3] == 9 );
	}
	{
		SIRVector<uint32_t> vec( &allocator );
		uint32_t values[] = { 1, 2, 3, 4 };
		CHECK( vec.tryAssignRange( values, 4 ) == ContainerOk );
		CHECK( vec.tryInsertRange( 2, vec.data(), 2 ) == ContainerOk );
		CHECK( vec.getSize() == 6 && vec[2] == 1 && vec[3] == 2 && vec[4] == 3 );
		CHECK( vec.tryAssignRange( vec.data() + 1, 3 ) == ContainerOk );
		CHECK( vec.getSize() == 3 && vec[0] == 2 && vec[1] == 1 && vec[2] == 2 );
		CHECK( vec.tryInsertRange( 4, values, 1 ) == ContainerInvalidArgument );
		CHECK( vec.tryInsertRange( 0, nullptr, 1 ) == ContainerInvalidArgument );
		CHECK( vec.tryAssignRange( nullptr, 0 ) == ContainerOk && vec.isEmpty() );
	}
	{
		SIRTestExpandableHeap heap;
		SIRContainerAllocator alloc = { &heap, expandAllocate, expandDeallocate, 0, 101 };
		SIRContainerAllocatorCapabilities capabilities = { &heap, tryExpandHeap, getUsableHeapSize };
		{
			SIRVector<uint64_t> values( &alloc );
			CHECK( values.tryReserve( 4 ) == ContainerOk );
			CHECK( values.tryEmplaceBack( 13 ) == ContainerOk );
			const uint64_t *pOriginal = values.data();
			CHECK( values.tryReserveExtended( 128, &capabilities ) == ContainerOk );
			CHECK( values.data() == pOriginal && values.getCapacity() == 128 );
			CHECK( values[0] == 13 && heap.nAllocations == 1 );
			CHECK( values.tryReserveExtended( 1024, &capabilities ) == ContainerOutOfMemory );
			CHECK( values.data() == pOriginal && values[0] == 13 );
		}
		CHECK( !heap.bAllocated );
	}
	{
		SIRVector<SIRThrowCopy> vec( &allocator );
		CHECK( vec.tryEmplaceBack( 31 ) == ContainerOk );
		CHECK( vec.tryEmplaceBack( 32 ) == ContainerOk );
		SIRThrowCopy value( 44 );
		const int nOldLive = SIRThrowCopy::nLive;
		SIRThrowCopy::nCopiesUntilThrow = 1;
		bool caught = false;
		try {
			vec.tryInsertRange( 1, &value, 1 );
		} catch ( const std::runtime_error& ) {
			caught = true;
		}
		CHECK( caught && SIRThrowCopy::nLive == nOldLive );
		CHECK( vec.getSize() == 2 && vec[0].nValue == 31 && vec[1].nValue == 32 );
		SIRThrowCopy::nCopiesUntilThrow = -1;
		CHECK( vec.tryInsertRange( 1, &value, 1 ) == ContainerOk );
		CHECK( vec.getSize() == 3 && vec[1].nValue == 44 );
	}
	CHECK( SIRThrowCopy::nLive == 0 );
	{
		SIRPagedArray<uint32_t, 3> pages( &allocator );
		for ( uint32_t i = 0; i < 11; ++i ) {
			CHECK( pages.tryEmplaceBack( i ) == ContainerOk );
		}
		CHECK( pages.getPageView( 3 ).getSize() == 2 );
		CHECK( pages.getPageView( 2 )[0] == 6 );
	}
	{
		SIRInlineVector<uint32_t, 4> inlineVec( &allocator );
		CHECK( inlineVec.getReadOnlyView().isEmpty() );
		CHECK( inlineVec.tryEmplaceBack( 11 ) == ContainerOk );
		CHECK( inlineVec.getWriteOnlyView().tryWrite( 0, 12 ) == ContainerOk );
		CHECK( inlineVec[0] == 12 );
		{
			SIRInlineVectorAppendWriter<uint32_t, 4> writer( inlineVec );
			CHECK( writer.tryBeginAppend( 5 ) == ContainerOk );
			CHECK( writer.tryEmplaceNext( 13 ) == ContainerOk );
			CHECK( writer.commit() == ContainerBusy );
		}
		CHECK( inlineVec.getSize() == 1 && inlineVec[0] == 12 );
		{
			SIRInlineVectorAppendWriter<uint32_t, 4> writer( inlineVec );
			CHECK( writer.tryBeginAppend( 2 ) == ContainerOk );
			CHECK( writer.tryEmplaceNext( 13 ) == ContainerOk );
			CHECK( writer.tryEmplaceNext( 14 ) == ContainerOk );
			CHECK( writer.commit() == ContainerOk );
		}
		CHECK( inlineVec.getSize() == 3 && inlineVec[2] == 14 );
		uint32_t nExtra[] = { 31, 32, 33 };
		CHECK( inlineVec.tryAppendRange( nExtra, 3 ) == ContainerOk );
		CHECK( inlineVec.getSize() == 6 && inlineVec[5] == 33 );
		CHECK( inlineVec.tryAppendRange( inlineVec.data(), 1 ) == ContainerInvalidArgument );
		CHECK( inlineVec.tryEraseRange( 1, 3 ) == ContainerOk );
		CHECK( inlineVec.getSize() == 3 && inlineVec[1] == 32 && inlineVec[2] == 33 );
	}
	{
		SIRGenerationColony<uint32_t, 4> colony( &allocator );
		SIRGenerationColony<uint32_t, 4>::SIRHandle oldHandle;
		CHECK( colony.tryEmplaceHandle( &oldHandle, 21 ) == ContainerOk );
		CHECK( *colony.tryResolveHandle( oldHandle ) == 21 );
		CHECK( colony.eraseHandle( oldHandle ) );
		CHECK( colony.tryResolveHandle( oldHandle ) == nullptr );
		SIRGenerationColony<uint32_t, 4>::SIRHandle freshHandle;
		CHECK( colony.tryEmplaceHandle( &freshHandle, 22 ) == ContainerOk );
		CHECK( freshHandle.pValue == oldHandle.pValue );
		CHECK( freshHandle.nGeneration != oldHandle.nGeneration );
		CHECK( !colony.eraseHandle( oldHandle ) );
		CHECK( colony.eraseHandle( freshHandle ) );
	}
	{
		SIRAoSoAMultiVector<8, uint32_t, float, uint64_t> blocks( &allocator );
		for ( uint32_t i = 0; i < 19; ++i ) {
			const uint32_t a = i;
			const float b = float( i ) + 0.5f;
			const uint64_t c = i * 10;
			CHECK( blocks.tryEmplaceBack( a, b, c ) == ContainerOk );
		}
		CHECK( blocks.getBlockCount() == 3 && blocks.getSize() == 19 );
		CHECK( *blocks.tryGet<0>( 18 ) == 18 && *blocks.tryGet<1>( 17 ) == 17.5f );
		CHECK( *blocks.tryGet<2>( 17 ) == 170 );
		CHECK( blocks.getBlockColumnView<0>( 2 ).getSize() == 3 );
		CHECK( blocks.getBlockColumnView<1>( 0 ).getSize() == 8 );
		CHECK( blocks.tryGet<0>( 19 ) == nullptr );
	}
	{
		SIRVirtualVector<uint32_t> v;
		CHECK( v.tryInitialize( 10000 ) == ContainerOk );
		uint32_t *pStart = v.data();
		for ( uint32_t i = 0; i < 8193; ++i ) {
			CHECK( v.tryEmplaceBack( i ) == ContainerOk );
		}
		CHECK( v.data() == pStart && v.getSize() == 8193 && v.data()[8192] == 8192 );
		for ( uint32_t i = 0; i < 8193; ++i ) {
			CHECK( v.tryPopBack() == ContainerOk );
		}
		CHECK( v.tryDecommitTail() );
		CHECK( v.getCommittedBytes() == 0 );
	}
	{
		SIRLockFreeVector<uint32_t> concurrent( &allocator );
		CHECK( concurrent.tryInitialize( 2048 ) == ContainerOk );
		SIRProducer tasks[4];
		SIRThread workers[4];
		for ( uint32_t i = 0; i < 4; ++i ) {
			tasks[i] = { &concurrent, i * 512, 512 };
			CHECK( workers[i].start( runProducer, &tasks[i] ) );
		}
		for ( uint32_t i = 0; i < 4; ++i ) {
			CHECK( workers[i].join() );
		}
		CHECK( concurrent.getClaimedCount() == 2048 && concurrent.getPublishedCount() == 2048 );
		CHECK( concurrent.trySeal() == ContainerOk );
		SIRReadOnlyVectorView<uint32_t> read;
		CHECK( concurrent.tryGetSealedView( &read ) == ContainerOk );
		CHECK( read.getSize() == 2048 );
		uint32_t count[2048] = {};
		for ( uint32_t i = 0; i < 2048; ++i ) {
			CHECK( read[i] < 2048 );
			++count[read[i]];
		}
		for ( uint32_t i = 0; i < 2048; ++i ) {
			CHECK( count[i] == 1 );
		}
		uint32_t iIndex = 0;
		CHECK( concurrent.tryEmplaceBack( &iIndex, uint32_t( 1 ) ) == ContainerClosed );
		concurrent.clearAfterQuiescence();
		CHECK( concurrent.getClaimedCount() == 0 );
	}
	{
		SIRPackedIntegerVectorBuilder builder( &allocator );
		for ( uint32_t i = 0; i < 1500; ++i ) {
			CHECK( builder.tryAppend( ( uint64_t )( i * 7 ) & 0x1fff ) == ContainerOk );
		}
		SIRPackedIntegerVector packed( &allocator );
		CHECK( builder.tryBuild( 13, &packed ) == ContainerOk );
		CHECK( packed.isSealed() );
		std::vector<uint8_t> bytes( ( size_t )packed.getEncodedBytes() );
		CHECK( packed.tryEncode( bytes.data(), bytes.size() ) == ContainerOk );
		SIRPackedIntegerReadView reader;
		CHECK( SIRPackedIntegerReadView::tryDecode( bytes.data(), bytes.size(), &reader ) == ContainerOk );
		CHECK( reader.getSize() == 1500 );
		for ( uint32_t i = 0; i < 1500; ++i ) {
			uint64_t original = UINT64_MAX, decoded = UINT64_MAX;
			CHECK( packed.tryGet( i, &original ) && reader.tryGet( i, &decoded ) );
			CHECK( original == decoded && decoded == ( ( i * 7 ) & 0x1fff ) );
		}
		bytes[4] = 7;
		CHECK( SIRPackedIntegerReadView::tryDecode( bytes.data(), bytes.size(), &reader ) == ContainerInvalidArgument );
	}
	{
		SIRVector<uint32_t> output( &allocator );
		uint32_t numbers[] = { 10, 20, 30, 40, 50, 60, 70, 80 };
		uint8_t flags[] = { 1, 0, 1, 0, 1, 1, 0, 1 };
		CHECK( SIRVectorAlgorithms::tryAppendFiltered<uint32_t>( { numbers, 8 }, flags, &output ) == ContainerOk );
		CHECK( output.getSize() == 5 && output[0] == 10 && output[4] == 80 );
		SIRReadOnlyVectorView<uint32_t> shards[] = { { numbers, 2 }, { numbers + 4, 4 } };
		CHECK( SIRVectorAlgorithms::tryMergeShards<uint32_t>( shards, 2, &output ) == ContainerOk );
		CHECK( output.getSize() == 11 && output[5] == 10 && output[7] == 50 );
	}
	CHECK( state.nLive == 0 );
	puts( "SIRVectorSpecializationTests PASS" );
	return 0;
}
