/* SIREngine MPLv2 - GRDG vector view integration and publication tests. */
#include <Resources/SIRGRDGVectorViews.h>
#include <Resources/SIRGRDGPackedIntegerView.h>
#include <Core/Containers/Sequences/SIRPackedIntegerVectorBuilder.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK( e )                                                                                                                         \
	do {                                                                                                                                   \
		if ( !( e ) ) {                                                                                                                    \
			fprintf( stderr, "FAIL line %d %s\n", __LINE__, #e );                                                                          \
			abort();                                                                                                                       \
		}                                                                                                                                  \
	} while ( 0 )

struct SIRGRDGTestAllocator
{
	uint64_t nLiveBytes = 0;
};
static void *allocate( void *pContext, uint64_t nBytes, uint32_t nAlign, uint32_t ) noexcept
{
	if ( nAlign < sizeof( void * ) ) {
		nAlign = sizeof( void * );
	}
	void *pMemory = nullptr;
	if ( posix_memalign( &pMemory, nAlign, nBytes ) != 0 ) {
		return nullptr;
	}
	( ( SIRGRDGTestAllocator * )pContext )->nLiveBytes += nBytes;
	return pMemory;
}
static void deallocate( void *pContext, void *pMemory, uint64_t nBytes, uint32_t, uint32_t ) noexcept
{
	( ( SIRGRDGTestAllocator * )pContext )->nLiveBytes -= nBytes;
	free( pMemory );
}
static SIRResourceGraphConfig config( SIRGRDGTestAllocator *pState ) noexcept
{
	SIRResourceGraphConfig result = {};
	result.m_Allocator = { pState, allocate, deallocate };
	result.m_nMetadataDomain = 2;
	result.m_nMaxResources = 16;
	result.m_nMaxStaging = 16;
	result.m_nMaxProviderPins = 8;
	result.m_nMaxCommittedBytes = 1024 * 1024;
	return result;
}
static SIRGRDGVectorLayout layout( uint64_t nCount ) noexcept
{
	return { sizeof( uint32_t ),
	         alignof( uint32_t ),
	         sizeof( uint32_t ),
	         9,
	         SIR_GRDG_VECTOR_ENCODING_RAW_NATIVE,
	         1,
	         SIRGRDGVectorLayoutChecks::hostByteOrder(),
	         nCount,
	         0 };
}
int main( void )
{
	SIRGRDGTestAllocator alloc = {};
	{
		SIRResourceGraph graph( config( &alloc ) );
		CHECK( graph.isReady() );
		SIRResourceGraphWriter *pWriter = graph.getWriter();
		CHECK( pWriter != nullptr );
		SIRGRDGVectorStagingTransaction txn;
		SIRGRDGVectorStagingRequest request = { { 700, 12, 0 }, layout( 8 ), 0, 6 };
		CHECK( txn.tryBegin( *pWriter, request ) == ResourceResultSuccess );
		CHECK( txn.trySealCompleted() == ResourceResultBusy );
		SIRGRDGWriteOnlyVectorView<uint32_t> first;
		SIRGRDGWriteOnlyVectorView<uint32_t> second;
		CHECK( txn.tryLeaseRange<uint32_t>( { 0, 4 }, &first ) == ResourceResultSuccess );
		CHECK( txn.trySealCompleted() == ResourceResultBusy );
		CHECK( txn.tryLeaseRange<uint32_t>( { 2, 4 }, &second ) == ResourceResultBusy );
		CHECK( txn.tryLeaseRange<uint32_t>( { 4, 4 }, &second ) == ResourceResultSuccess );
		CHECK( txn.trySealCompleted() == ResourceResultBusy );
		for ( uint32_t i = 0; i < 4; ++i ) {
			CHECK( first.tryWriteAt( i, i + 10 ) == ResourceResultSuccess );
			CHECK( second.tryWriteAt( i, i + 14 ) == ResourceResultSuccess );
		}
		CHECK( first.completeRange() == ResourceResultSuccess );
		CHECK( second.completeRange() == ResourceResultSuccess );
		CHECK( txn.trySealCompleted() == ResourceResultSuccess );
		SIRResourceChunkPublication chunk = { { 0 }, { 991, 992, 9, 0 }, txn.getStagingHandle(), false };
		SIRResourcePublication publication = { request.keyResource, ResourceKindBlob, 1, 9, &chunk, 1, nullptr, 0 };
		SIRResourceHandle published = {};
		CHECK( txn.tryPublish( publication, nullptr, 0, &published ) == ResourceResultSuccess );
		CHECK( first.tryWriteAt( 0, 55 ) == ResourceResultInvalidHandle );
		{
			SIRResourceReadScope scope( graph );
			SIRResourceView resource;
			CHECK( graph.resolve( scope, published, &resource ) == ResourceResultSuccess );
			SIRGRDGReadOnlyVectorView<uint32_t> view;
			SIRGRDGVectorReadRequest read = { { 0 }, layout( 8 ), 1 };
			CHECK( SIRGRDGVectorViewFactory::tryResolveRead<uint32_t>( scope, resource, read, &view ) == ResourceResultSuccess );
			CHECK( view.isValid() && view.getSize() == 8 );
			for ( uint32_t i = 0; i < 8; ++i ) {
				uint32_t nValue = 0;
				CHECK( view.tryReadAt( i, &nValue ) == ResourceResultSuccess );
				CHECK( nValue == i + 10 );
			}
			CHECK( view.tryReadAt( 8, nullptr ) != ResourceResultSuccess );
			read.nExpectedRevision = 999;
			CHECK( SIRGRDGVectorViewFactory::tryResolveRead<uint32_t>( scope, resource, read, &view ) ==
			       ResourceResultStaleRevision );
			read.nExpectedRevision = 1;
			read.layout.nEncodingId = 1;
			CHECK( SIRGRDGVectorViewFactory::tryResolveRead<uint32_t>( scope, resource, read, &view ) ==
			       ResourceResultInvalidFormat );
		}
		// Packed format is published as encoded bytes, not an array of uint64_t.
		struct SIRPackAllocState
		{
			uint64_t nLive = 0;
		} packState;
		auto packAlloc = []( void *pContext, size_t nBytes, size_t nAlignment ) -> void * {
			if ( nAlignment < sizeof( void * ) ) {
				nAlignment = sizeof( void * );
			}
			void *pMemory = nullptr;
			if ( posix_memalign( &pMemory, nAlignment, nBytes ) != 0 ) {
				return nullptr;
			}
			( ( SIRPackAllocState * )pContext )->nLive += nBytes;
			return pMemory;
		};
		auto packFree = []( void *pContext, void *pMemory, size_t nBytes, size_t ) -> void {
			( ( SIRPackAllocState * )pContext )->nLive -= nBytes;
			free( pMemory );
		};
		SIRContainerAllocator packAllocator = { &packState, packAlloc, packFree, 0, 22 };
		{
			SIRPackedIntegerVectorBuilder builder( &packAllocator );
			for ( uint32_t i = 0; i < 128; ++i ) {
				CHECK( builder.tryAppend( i * 3 ) == ContainerOk );
			}
			SIRPackedIntegerVector packed( &packAllocator );
			CHECK( builder.tryBuild( 10, &packed ) == ContainerOk );
			const uint64_t nEncoded = packed.getEncodedBytes();
			SIRGRDGVectorStagingTransaction packTxn;
			SIRGRDGVectorStagingRequest packRequest = {
			    { 701, 12, 0 },
			    { 1, 1, 1, 13, SIR_GRDG_VECTOR_ENCODING_RAW_NATIVE, 2, SIRGRDGVectorLayoutChecks::hostByteOrder(), nEncoded, 0 },
			    0,
			    6 };
			CHECK( packTxn.tryBegin( *pWriter, packRequest ) == ResourceResultSuccess );
			SIRGRDGWriteOnlyVectorView<uint8_t> packWrite;
			CHECK( packTxn.tryLeaseRange<uint8_t>( { 0, nEncoded }, &packWrite ) == ResourceResultSuccess );
			uint8_t buffer[1024] = {};
			CHECK( nEncoded < sizeof( buffer ) );
			CHECK( packed.tryEncode( buffer, nEncoded ) == ContainerOk );
			CHECK( packWrite.tryWriteRange( 0, buffer, nEncoded ) == ResourceResultSuccess );
			CHECK( packWrite.completeRange() == ResourceResultSuccess );
			CHECK( packTxn.trySealCompleted() == ResourceResultSuccess );
			SIRResourceChunkPublication packChunk = { { 0 }, { 997, 992, 13, 0 }, packTxn.getStagingHandle(), false };
			SIRResourcePublication packPub = { packRequest.keyResource, ResourceKindBlob, 2, 13, &packChunk, 1, nullptr, 0 };
			SIRResourceHandle packHandle = {};
			CHECK( packTxn.tryPublish( packPub, nullptr, 0, &packHandle ) == ResourceResultSuccess );
			{
				SIRResourceReadScope packScope( graph );
				SIRResourceView resource;
				CHECK( graph.resolve( packScope, packHandle, &resource ) == ResourceResultSuccess );
				SIRGRDGVectorReadRequest packRead = {
				    { 0 }, { 8, 8, 8, 13, SIR_GRDG_VECTOR_ENCODING_FIXED_BITS, 2, SIRGRDGVectorLayoutChecks::hostByteOrder(), 128, 0 }, 1 };
				SIRGRDGPackedIntegerView packedView;
				CHECK( SIRGRDGPackedIntegerView::tryResolve( packScope, resource, packRead, &packedView ) == ResourceResultSuccess );
				for ( uint32_t i = 0; i < 128; ++i ) {
					uint64_t nValue = UINT64_MAX;
					CHECK( packedView.tryReadAt( i, &nValue ) == ResourceResultSuccess );
					CHECK( nValue == ( uint64_t )i * 3 );
				}
				packRead.layout.nElementCount = 129;
				CHECK( SIRGRDGPackedIntegerView::tryResolve( packScope, resource, packRead, &packedView ) ==
				       ResourceResultInvalidFormat );
			}
		}
		CHECK( packState.nLive == 0 );
	}
	CHECK( alloc.nLiveBytes == 0 );
	puts( "SIRGRDGVectorViewTests PASS" );
	return 0;
}
