#include <Streaming/Pack/SIRCompressionRegistry.h>
#include <Core/Compression/SIRZstdCodec.h>
#include <Core/Compression/SIRLZ4Codec.h>
#include <Core/IO/SIRIOBufferPool.h>
#include <Core/IO/SIRIORequestPlanner.h>
#include <Streaming/SIRStreamingUnitResolver.h>
#include <Streaming/SIRPredictionSystem.h>
#include <string.h>

static bool check( bool b ) { return b; }

int main( void )
{
	uint8_t sourceBytes[4] = { 1, 2, 3, 4 }, decodedBytes[4] = {};
	SIRCompressionRegistry codecs;
	SIRCompressionDesc compression { { sourceBytes, 4 }, { decodedBytes, 4 }, {}, 1, 0 };
	if ( !check( codecs.decompress( SIR_PACK_CODEC_NONE, compression ) == SIRPackResult::PackOk ) || !check( memcmp( sourceBytes, decodedBytes, 4 ) == 0 ) ) return 1;
	SIRZstdCodec zstd;
	SIRLZ4Codec lz4;
	uint8_t encoded[128] = {};
	SIRSpan<uint8_t> input( sourceBytes, sizeof( sourceBytes ) );
	SIRSpan<uint8_t> encodedSpan( encoded, sizeof( encoded ) );
	SIRSpan<uint8_t> scratch{};
	size_t nEncoded = 0;
	if ( !check( zstd.encode( input, encodedSpan, scratch, nEncoded ) == SIRCompressionResult::CompressionSuccess ) ||
	     !check( codecs.registerCodec( zstd ) == SIRPackResult::PackOk ) ) return 1;
	memset( decodedBytes, 0, sizeof( decodedBytes ) );
	SIRCompressionDesc compressed { { encoded, nEncoded }, { decodedBytes, sizeof( decodedBytes ) }, {}, 1, 0 };
	if ( !check( codecs.decompress( SIR_PACK_CODEC_ZSTD, compressed ) == SIRPackResult::PackOk ) || !check( memcmp( sourceBytes, decodedBytes, 4 ) == 0 ) ) return 1;
	if ( !check( codecs.registerCodec( lz4 ) == SIRPackResult::PackOk ) ) return 1;

	uint8_t poolStorage[64] = {};
	SIRIOBufferLease poolLeases[2] = {};
	SIRIOBufferPool pool;
	if ( pool.initialize( { poolStorage, sizeof( poolStorage ), poolLeases, 2, 8 } ) != SIRIOResult::Ok ) return 2;
	SIRIOBufferLease lease {};
	if ( pool.acquire( 16, 8, &lease ) != SIRIOResult::Ok || pool.release( lease.handle ) != SIRIOResult::Ok || pool.shutdown() != SIRIOResult::Ok ) return 3;

	SIRStreamingChunkDemand chunk {};
	SIRStreamingUnitKey key { 1, 2, 3, 4, SIRStreamingUnitKind::StreamingUnitWorldCell, 0 };
	SIRStreamingUnitRecord record { key, &chunk, 1 };
	SIRStreamingUnitRecord records[1] = {};
	SIRStreamingUnitResolver resolver;
	if ( resolver.initialize( { records, 1 } ) != SIRStreamingResult::StreamingOk || resolver.replaceManifest( { 1, &record, 1 } ) != SIRStreamingResult::StreamingOk ) return 4;
	SIRStreamingChunkDemand output[1] = {};
	SIRStreamingUnitPlan plan { output, 1, 0 };
	if ( resolver.resolve( key, &plan ) != SIRStreamingResult::StreamingOk || plan.nRequired != 1 ) return 5;
	return 0;
}
