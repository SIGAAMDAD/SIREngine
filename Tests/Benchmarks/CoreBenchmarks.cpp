#include <Core/Scheduling/SIRPublishedState.h>
#include <benchmark/benchmark.h>

struct SIRBenchmarkSnapshot
{
	uint64_t nFrame;
};

static void SIRBenchmarkPublishedStateWrite( benchmark::State& benchmarkState )
{
	SIRPublishedState<SIRBenchmarkSnapshot, 3> publishedState;
	for ( auto _ : benchmarkState ) {
		static_cast<void>( _ );
		SIRBenchmarkSnapshot *pSnapshot = nullptr;
		if ( !publishedState.beginWrite( &pSnapshot ) ) {
			benchmarkState.SkipWithError( "SIRPublishedState write reservation failed" );
			return;
		}
		++pSnapshot->nFrame;
		benchmark::DoNotOptimize( publishedState.commitWrite() );
	}
	benchmark::DoNotOptimize( publishedState.getRevision() );
}

BENCHMARK( SIRBenchmarkPublishedStateWrite );
