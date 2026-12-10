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
#include <Animation/Runtime/SIRAnimationSampler.h>
#include <atomic>
#include <Animation/Cooked/SIRAnimationCookedClipReader.h>
#include <Animation/Runtime/SIRAnimationSIMD.h>
#ifdef SIR_ANIM_WITH_JOBS
#include <Animation/Runtime/SIRAnimationSamplingJobs.h>
#include <Core/Jobs/SIRTaskScheduler.h>
#include <Core/Memory/SIRMemoryManager.h>
#endif
#include <SceneCooker/Animation/SIRAnimationCooker.h>

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

static SIRAnimationCookKey sirSamplingKey( uint32_t nTime, float fValue ) noexcept
{
	SIRAnimationCookKey key = {};
	key.nTime = nTime;
	key.fComponents[0] = fValue;
	key.fComponents[6] = 1.0f;
	key.fComponents[7] = key.fComponents[8] = key.fComponents[9] = 1.0f;
	return key;
}

static bool sirSamplingClose( float a, float b ) noexcept
{
	return std::fabs( a - b ) < 0.002f;
}

static void sirTestPlayback( void )
{
	assert( SIRAnimationSampler::normalizeTick( 55, 0, 100, AnimationPlayClamp ) == 55 );
	assert( SIRAnimationSampler::normalizeTick( 110, 0, 100, AnimationPlayClamp ) == 100 );
	assert( SIRAnimationSampler::normalizeTick( -10, 0, 100, AnimationPlayClamp ) == 0 );
	assert( SIRAnimationSampler::normalizeTick( 125, 0, 100, AnimationPlayLoop ) == 25 );
	assert( SIRAnimationSampler::normalizeTick( -1, 0, 100, AnimationPlayLoop ) == 99 );
	assert( SIRAnimationSampler::normalizeTick( 125, 0, 100, AnimationPlayPingpong ) == 75 );
	assert( SIRAnimationSampler::normalizeTick( -1, 0, 100, AnimationPlayPingpong ) == 1 );
	assert( SIRAnimationSampler::normalizeTick( 0, 0, 0, AnimationPlayLoop ) == 0 );
}

static void sirTestSampling( void )
{
	SIRAnimationCookKey rootKeys[3] = { sirSamplingKey( 0, 0 ), sirSamplingKey( 50, 10 ), sirSamplingKey( 100, 20 ) };
	SIRAnimationCookKey coarseKeys[2] = { sirSamplingKey( 0, 0 ), sirSamplingKey( 100, 20 ) };
	SIRAnimationCookKey constant[2] = { sirSamplingKey( 0, 5 ), sirSamplingKey( 100, 5 ) };
	SIRAnimationCookTrack tracks[3] = { { 0, rootKeys, 3, 0, 0, {} }, { 0, coarseKeys, 2, 1, 0, {} }, { 2, constant, 2, 0, 0, {} } };
	SIRAnimationCookClipInput clip = {};
	clip.pTracks = tracks;
	clip.nTrackCount = 3;
	clip.nDuration = 100;
	clip.nRevision = 1;
	clip.nRootBoneIndex = 0;
	clip.fMaximumQuantError = 0.001f;
	clip.fBoneRadius = 0.5f;
	uint8_t bytes[8192] = {};
	SIRAnimationCookOutput out = { bytes, sizeof( bytes ), 0 };
	assert( SIRAnimationCooker::cookClip( clip, &out ) == AnimCookOk );
	const SIRAnimationCookSpan span = { bytes, out.nWritten };
	SIRAnimationCookedClipReader verified;
	SIRAnimationCookAssetInfo verifiedInfo = {};
	assert( verified.getTrackCount( 0, true, nullptr ) == AnimCookInvalid );
	assert( verified.initialize( span, &verifiedInfo ) == AnimCookOk );
	assert( verifiedInfo.nItemCount == 3 && verifiedInfo.nDuration == 100 );
	uint32_t nVerifiedCount = 0;
	assert( verified.getTrackCount( 0, true, &nVerifiedCount ) == AnimCookOk && nVerifiedCount == 3 );
	assert( verified.getTrackCount( 0, false, &nVerifiedCount ) == AnimCookOk && nVerifiedCount == 2 );
	assert( verified.getTrackCount( 1, true, &nVerifiedCount ) == AnimCookMissing );
	SIRAnimationCookKey verifiedKeys[3] = {};
	SIRAnimationCookTrackOutput verifiedOutput = { verifiedKeys, 3, 0, false, 0 };
	assert( verified.readTrack( 0, false, &verifiedOutput ) == AnimCookOk );
	assert( verifiedOutput.bUsedCoarse && verifiedOutput.nWritten == 2 );
	assert( verified.readTrack( 0, true, &verifiedOutput ) == AnimCookOk );
	assert( !verifiedOutput.bUsedCoarse && verifiedOutput.nWritten == 3 );
	assert( verified.readTrack( 1, true, &verifiedOutput ) == AnimCookMissing );
	SIRAnimationCookKey scratchKeys[3] = {};
	uint32_t cursors[3] = {};
	SIRAnimationSampleScratch scratch = { scratchKeys, 3, cursors, 3, 0, false };
	SIRAnimationTransform transforms[3] = {};
	SIRAnimationMutablePose pose = { transforms, 3, 0 };
	SIRAnimationSampleOptions opts = { 25, 0, 3, AnimationPlayClamp, AnimationInterpolationLinear, false, true };
	assert( SIRAnimationSampler::sample( span, opts, &scratch, &pose ) == AnimCookOk );
	assert( pose.nTransformCount == 3 && sirSamplingClose( transforms[0].fTranslation[0], 5 ) );
	assert( sirSamplingClose( transforms[1].fTranslation[0], 0 ) );
	assert( sirSamplingClose( transforms[1].fScale[0], 1 ) );
	assert( sirSamplingClose( transforms[2].fTranslation[0], 5 ) );
	assert( cursors[0] == 0 && scratch.nLastSampleTime == 25 );
	SIRAnimationTransform defaults[3] = {};
	defaults[1].fTranslation[0] = 27.0f;
	defaults[1].fRotation[3] = 1.0f;
	defaults[1].fScale[0] = defaults[1].fScale[1] = defaults[1].fScale[2] = 1.0f;
	opts.pDefaultTransforms = defaults;
	assert( SIRAnimationSampler::sample( span, opts, &scratch, &pose ) == AnimCookOk );
	assert( sirSamplingClose( transforms[1].fTranslation[0], 27 ) );
	opts.iTick = 75;
	assert( SIRAnimationSampler::sample( span, opts, &scratch, &pose ) == AnimCookOk );
	assert( sirSamplingClose( transforms[0].fTranslation[0], 15 ) && cursors[0] == 1 );
	opts.iTick = 5;
	assert( SIRAnimationSampler::sample( span, opts, &scratch, &pose ) == AnimCookOk );
	assert( sirSamplingClose( transforms[0].fTranslation[0], 1 ) && cursors[0] == 0 );
	opts.iTick = 75;
	opts.eInterpolation = AnimationInterpolationStep;
	assert( SIRAnimationSampler::sample( span, opts, &scratch, &pose ) == AnimCookOk );
	assert( sirSamplingClose( transforms[0].fTranslation[0], 10 ) );
	opts.eInterpolation = AnimationInterpolationLinear;
	opts.bPreferFine = false;
	assert( SIRAnimationSampler::sample( span, opts, &scratch, &pose ) == AnimCookOk );
	assert( sirSamplingClose( transforms[0].fTranslation[0], 15 ) );
	opts.bPreferFine = true;
	opts.bReverse = true;
	opts.iTick = 25;
	assert( SIRAnimationSampler::sample( span, opts, &scratch, &pose ) == AnimCookOk );
	assert( sirSamplingClose( transforms[0].fTranslation[0], 15 ) );
	opts.bReverse = false;
	opts.ePlayback = AnimationPlayLoop;
	opts.iTick = 125;
	assert( SIRAnimationSampler::sample( span, opts, &scratch, &pose ) == AnimCookOk );
	assert( sirSamplingClose( transforms[0].fTranslation[0], 5 ) );
	opts.ePlayback = AnimationPlayPingpong;
	assert( SIRAnimationSampler::sample( span, opts, &scratch, &pose ) == AnimCookOk );
	assert( sirSamplingClose( transforms[0].fTranslation[0], 15 ) );
	SIRAnimationSampleScratch insufficient = scratch;
	insufficient.nKeyCapacity = 2;
	const float old = transforms[0].fTranslation[0];
	assert( SIRAnimationSampler::sample( span, opts, &insufficient, &pose ) == AnimCookCapacity );
	assert( transforms[0].fTranslation[0] == old );
	opts.ePlayback = AnimationPlayClamp;
	opts.eInterpolation = AnimationInterpolationStep;
	opts.iTick = 25;
	assert( SIRAnimationSampler::sample( span, opts, &scratch, &pose ) == AnimCookOk );
	assert( sirSamplingClose( transforms[0].fTranslation[0], 0 ) );
	bytes[out.nWritten - 1] ^= 0x91;
	assert( verified.initialize( span, &verifiedInfo ) == AnimCookCorrupt );
	assert( verified.readTrack( 0, true, &verifiedOutput ) == AnimCookInvalid );
	assert( SIRAnimationSampler::sample( span, opts, &scratch, &pose ) == AnimCookCorrupt );
}

static void sirTestBlendAndHierarchy( void )
{
	SIRAnimationTransform original[3] = {};
	SIRAnimationTransform source[3] = {};
	for ( uint32_t b = 0; b < 3; ++b ) {
		original[b].fRotation[3] = source[b].fRotation[3] = 1;
		original[b].fScale[0] = original[b].fScale[1] = original[b].fScale[2] = 1;
		source[b].fScale[0] = source[b].fScale[1] = source[b].fScale[2] = 1;
		source[b].fTranslation[0] = 4;
	}
	uint8_t mask[3] = { 1, 0, 1 };
	SIRAnimationMutablePose dest = { original, 3, 3 };
	SIRAnimationBlendOptions blend = { source, 0.5f, mask, 3, false };
	assert( SIRAnimationSampler::blend( &dest, blend ) == AnimCookOk );
	assert( sirSamplingClose( original[0].fTranslation[0], 2 ) );
	assert( sirSamplingClose( original[1].fTranslation[0], 0 ) );
	blend.bAdditive = true;
	assert( SIRAnimationSampler::blend( &dest, blend ) == AnimCookOk );
	assert( sirSamplingClose( original[0].fTranslation[0], 4 ) );
	blend.fWeight = 2;
	assert( SIRAnimationSampler::blend( &dest, blend ) == AnimCookInvalid );
	int32_t parents[3] = { -1, 0, 1 };
	original[1].fTranslation[1] = 3;
	original[2].fTranslation[2] = 4;
	SIRAnimationTransform model[3] = {};
	SIRAnimationHierarchyOptions hierarchy = { parents, original, model, 3 };
	assert( SIRAnimationSampler::evaluateHierarchy( hierarchy ) == AnimCookOk );
	assert( sirSamplingClose( model[2].fTranslation[0], 8 ) );
	assert( sirSamplingClose( model[2].fTranslation[1], 3 ) );
	assert( sirSamplingClose( model[2].fTranslation[2], 4 ) );
	parents[1] = 2;
	assert( SIRAnimationSampler::evaluateHierarchy( hierarchy ) == AnimCookInvalid );
	parents[1] = 0;
	original[0].fRotation[2] = 0.70710678118f;
	original[0].fRotation[3] = 0.70710678118f;
	original[0].fTranslation[0] = 0;
	original[1].fTranslation[0] = 1;
	original[1].fTranslation[1] = 0;
	original[2].fTranslation[0] = 0;
	original[2].fTranslation[1] = 0;
	original[2].fTranslation[2] = 0;
	assert( SIRAnimationSampler::evaluateHierarchy( { parents, original, model, 3 } ) == AnimCookOk );
	assert( sirSamplingClose( model[1].fTranslation[0], 0 ) );
	assert( sirSamplingClose( model[1].fTranslation[1], 1 ) );
	assert( SIRAnimationSampler::evaluateHierarchy( { parents, original, original, 3 } ) == AnimCookOk );
	assert( sirSamplingClose( original[1].fTranslation[0], 0 ) );
	assert( sirSamplingClose( original[1].fTranslation[1], 1 ) );
	const float fUntouched = model[0].fTranslation[0];
	original[1].fScale[0] = 0.0f;
	assert( SIRAnimationSampler::evaluateHierarchy( { parents, original, model, 3 } ) == AnimCookInvalid );
	assert( model[0].fTranslation[0] == fUntouched );
	original[1].fScale[0] = 1.0f;
	original[1].fRotation[1] = NAN;
	assert( SIRAnimationSampler::evaluateHierarchy( { parents, original, model, 3 } ) == AnimCookInvalid );
	assert( model[0].fTranslation[0] == fUntouched );
	original[1].fRotation[1] = 0.0f;
	original[1].fRotation[0] = original[1].fRotation[2] = original[1].fRotation[3] = 0.0f;
	assert( SIRAnimationSampler::evaluateHierarchy( { parents, original, model, 3 } ) == AnimCookInvalid );
}

static void sirTestSIMD( void )
{
	float source[67] = {};
	float scalar[67] = {};
	float simd[67] = {};
	for ( uint32_t i = 0; i < 67; ++i ) {
		source[i] = ( float )i * 0.125f + 1.0f;
		scalar[i] = simd[i] = ( float )i * 0.0625f - 2.0f;
	}
	for ( uint32_t i = 0; i < 67; ++i ) {
		scalar[i] += ( source[i] - scalar[i] ) * 0.375f;
	}
	const SIRAnimationSoaBlend options = { simd, source, 67, 0.375f };
	assert( SIRAnimationSIMD::blendChannels( options ) == AnimCookOk );
	for ( uint32_t i = 0; i < 67; ++i ) {
		assert( std::fabs( scalar[i] - simd[i] ) < 0.00001f );
	}
	assert( SIRAnimationSIMD::blendChannels( { simd, simd, 67, 0.375f } ) == AnimCookOk );
	assert( SIRAnimationSIMD::blendChannels( { simd, source, 67, -1.0f } ) == AnimCookInvalid );
	assert( SIRAnimationSIMD::blendChannels( { simd + 1, simd, 32, 0.5f } ) == AnimCookInvalid );
}

#ifdef SIR_ANIM_WITH_JOBS
static void sirTestSchedulerBatch( void )
{
	SIRMemoryManager memory;
	const SIRMemoryConfig memCfg = { 64ULL * 1024 * 1024, 32ULL * 1024 * 1024, 8ULL * 1024 * 1024, 32 };
	assert( memory.init( memCfg ) );
	SIRTaskScheduler scheduler;
	assert( scheduler.init( &memory, { 16, 0, 32 } ) );
	SIRAnimationCookKey keys[2] = { sirSamplingKey( 0, 0 ), sirSamplingKey( 10, 10 ) };
	SIRAnimationCookTrack track = { 0, keys, 2, 0, 0, {} };
	SIRAnimationCookClipInput clip = {};
	clip.pTracks = &track;
	clip.nTrackCount = 1;
	clip.nDuration = 10;
	clip.nRevision = 1;
	clip.nRootBoneIndex = 0;
	clip.fBoneRadius = 0.5f;
	uint8_t bytes[4096] = {};
	SIRAnimationCookOutput output = { bytes, sizeof( bytes ), 0 };
	assert( SIRAnimationCooker::cookClip( clip, &output ) == AnimCookOk );
	std::atomic<uint32_t> generation( 3 );
	SIRAnimationCookKey scratch[2][2] = {};
	uint32_t cursors[2][1] = {};
	SIRAnimationTransform poses[2] = {};
	SIRAnimationSamplingJob jobs[2] = {};
	for ( uint32_t i = 0; i < 2; ++i ) {
		jobs[i].clip = { bytes, output.nWritten };
		jobs[i].options = { ( int64_t )( i * 5 ), 0, 1, AnimationPlayClamp, AnimationInterpolationLinear, false, true };
		jobs[i].scratch = { scratch[i], 2, cursors[i], 1, 0, false };
		jobs[i].pose = { &poses[i], 1, 0 };
		jobs[i].pCancellationGeneration = &generation;
		jobs[i].nExpectedGeneration = 3;
	}
	SIRTaskBatchTask descriptors[2] = {};
	SIRTaskHandle handles[2] = {};
	const SIRAnimationSamplingBatch batch = { jobs, descriptors, handles, 2 };
	assert( SIRAnimationSamplingJobs::submitBatch( scheduler, batch ) );
	assert( scheduler.pumpCPU( 2 ) == 2 );
	assert( scheduler.getState( handles[0] ) == TaskCompleted );
	assert( scheduler.getState( handles[1] ) == TaskCompleted );
	assert( sirSamplingClose( poses[0].fTranslation[0], 0 ) );
	assert( sirSamplingClose( poses[1].fTranslation[0], 5 ) );
	assert( scheduler.releaseTask( handles[0] ) );
	assert( scheduler.releaseTask( handles[1] ) );
	jobs[0].nExpectedGeneration = 3;
	jobs[0].pose.nTransformCount = 0;
	const SIRAnimationSamplingBatch cancelled = { jobs, descriptors, handles, 1 };
	assert( SIRAnimationSamplingJobs::submitBatch( scheduler, cancelled ) );
	generation.store( 4, std::memory_order_release );
	assert( scheduler.pumpCPU( 1 ) == 1 );
	assert( scheduler.getState( handles[0] ) == TaskFailed );
	assert( jobs[0].pose.nTransformCount == 0 );
	assert( scheduler.releaseTask( handles[0] ) );
	assert( scheduler.shutdown() );
	memory.shutdown();
}
#endif

int main( void )
{
	sirTestPlayback();
	sirTestSampling();
	sirTestBlendAndHierarchy();
	sirTestSIMD();
#ifdef SIR_ANIM_WITH_JOBS
	sirTestSchedulerBatch();
#endif
	puts( "ANM-02 CPU animation sampling: tests passed" );
	return 0;
}
