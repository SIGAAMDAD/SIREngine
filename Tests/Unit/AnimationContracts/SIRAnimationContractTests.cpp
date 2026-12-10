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

#include <Animation/Contracts/SIRAnimationSystem.h>
#include <Animation/Contracts/SIRAnimationContractLeasePool.h>
#include <Animation/Contracts/SIRAnimationContractValidation.h>
#include <Core/Jobs/SIRTaskScheduler.h>
#include <Resources/SIRResourceGraph.h>
#include <Renderer/SIRRenderingDevice.h>

#include <cstdio>
#include <limits>
#include <type_traits>

static uint32_t s_nChecks = 0;
static uint32_t s_nFailures = 0;

#define CHECK( expression )                                                                                                                \
	do {                                                                                                                                   \
		++s_nChecks;                                                                                                                       \
		if ( !( expression ) ) {                                                                                                           \
			++s_nFailures;                                                                                                                 \
			fprintf( stderr, "ANM-00 FAIL:%u: %s\n", ( unsigned )__LINE__, #expression );                                                  \
		}                                                                                                                                  \
	} while ( 0 )

static SIRAnimationAssetRef createAsset( uint64_t nRevision, sirAnimationAssetKind_t eKind )
{
	SIRAnimationAssetRef asset = {};
	asset.keyResource.m_nAssetId = 10;
	asset.keyResource.m_nTypeId = 4;
	asset.nRevision = nRevision;
	asset.nCookedFormatId = 1;
	asset.nSchemaVersion = 1;
	asset.eKind = eKind;
	return asset;
}

static SIRAnimationInstance createInstance( uint32_t nGeneration )
{
	SIRAnimationInstance instance = {};
	instance.nEntityId = 7;
	instance.nEntityGeneration = nGeneration;
	instance.nWorldGeneration = 2;
	instance.nSlot = 0;
	instance.nSlotGeneration = 1;
	return instance;
}

static SIRAnimationTick createTick( uint64_t nTick )
{
	SIRAnimationTick tick = {};
	tick.nFixedTick = nTick;
	tick.nWorldEpoch = 3;
	tick.nCancellationGeneration = 1;
	return tick;
}

static void checkAbi( void )
{
	static_assert( std::is_standard_layout<SIRAnimationAssetRef>::value, "POD API" );
	static_assert( std::is_trivially_copyable<SIRAnimationAssetRef>::value, "POD API" );
	static_assert( std::is_standard_layout<SIRAnimationPoseLease>::value, "POD API" );
	static_assert( std::is_trivially_copyable<SIRAnimationPoseLease>::value, "POD API" );
	CHECK( sizeof( SIRAnimationAssetRef ) == 32 );
	CHECK( sizeof( SIRAnimationContractVersion ) == 12 );
	const SIRAnimationContractVersion current = { sizeof( SIRAnimationContractVersion ), SIR_ANIMATION_CONTRACT_MAJOR,
	                                                SIR_ANIMATION_CONTRACT_MINOR, 0 };
	CHECK( SIRAnimationContractValidation::validateVersion( current ) == AnimationSuccess );
	SIRAnimationContractVersion copy = {};
	memcpy( &copy, &current, sizeof( copy ) );
	CHECK( memcmp( &copy, &current, sizeof( copy ) ) == 0 );
	CHECK( SIRAnimationContractValidation::validateVersion( copy ) == AnimationSuccess );
	copy.nMajor++;
	CHECK( SIRAnimationContractValidation::validateVersion( copy ) == AnimationVersionMismatch );
	copy = current;
	copy.nMinor++;
	CHECK( SIRAnimationContractValidation::validateVersion( copy ) == AnimationVersionMismatch );
	copy = current;
	copy.nStructSize--;
	CHECK( SIRAnimationContractValidation::validateVersion( copy ) == AnimationVersionMismatch );
	copy = current;
	copy.nReserved = 1;
	CHECK( SIRAnimationContractValidation::validateVersion( copy ) == AnimationVersionMismatch );
}

static void checkCapacities( void )
{
	SIRAnimationCapacityContract capacity = {};
	capacity.nMaximumInstances = 2;
	capacity.nMaximumBonesPerInstance = 64;
	capacity.nMaximumPoseSlots = 3;
	capacity.nMaximumConcurrentReaders = 10;
	capacity.nCpuScratchBudgetBytes = 64 * sizeof( SIRAnimationTransform );
	capacity.nPoseStorageBudgetBytes = 3 * capacity.nCpuScratchBudgetBytes;
	CHECK( SIRAnimationContractValidation::validateCapacity( capacity ) == AnimationSuccess );
	capacity.nMaximumInstances = 0;
	CHECK( SIRAnimationContractValidation::validateCapacity( capacity ) == AnimationInvalidArgument );
	capacity.nMaximumInstances = 2;
	capacity.nMaximumBonesPerInstance = 0;
	CHECK( SIRAnimationContractValidation::validateCapacity( capacity ) == AnimationInvalidArgument );
	capacity.nMaximumBonesPerInstance = 64;
	capacity.nMaximumPoseSlots = 0;
	CHECK( SIRAnimationContractValidation::validateCapacity( capacity ) == AnimationInvalidArgument );
	capacity.nMaximumPoseSlots = 3;
	capacity.nMaximumConcurrentReaders = 0;
	CHECK( SIRAnimationContractValidation::validateCapacity( capacity ) == AnimationInvalidArgument );
	capacity.nMaximumConcurrentReaders = 10;
	capacity.nCpuScratchBudgetBytes = 0;
	CHECK( SIRAnimationContractValidation::validateCapacity( capacity ) == AnimationInvalidArgument );
	capacity.nCpuScratchBudgetBytes = 64 * sizeof( SIRAnimationTransform );
	capacity.nPoseStorageBudgetBytes = 0;
	CHECK( SIRAnimationContractValidation::validateCapacity( capacity ) == AnimationInvalidArgument );
	capacity.nPoseStorageBudgetBytes = 3 * capacity.nCpuScratchBudgetBytes;
	capacity.nCpuScratchBudgetBytes--;
	CHECK( SIRAnimationContractValidation::validateCapacity( capacity ) == AnimationOutOfCapacity );
	capacity.nCpuScratchBudgetBytes++;
	capacity.nPoseStorageBudgetBytes--;
	CHECK( SIRAnimationContractValidation::validateCapacity( capacity ) == AnimationOutOfCapacity );
	capacity.nPoseStorageBudgetBytes++;
	CHECK( SIRAnimationContractValidation::validateCapacity( capacity ) == AnimationSuccess );
}

static void checkResources( void )
{
	SIRAnimationAssetRef asset = createAsset( 12, AnimationAssetClip );
	CHECK( SIRAnimationContractValidation::validateAsset( asset, AnimationAssetClip, 12 ) == AnimationSuccess );
	SIRAnimationAssetRef copy = {};
	memcpy( &copy, &asset, sizeof( copy ) );
	CHECK( memcmp( &copy, &asset, sizeof( copy ) ) == 0 );
	CHECK( SIRAnimationContractValidation::validateAsset( asset, AnimationAssetClip, 13 ) == AnimationStaleAsset );
	CHECK( SIRAnimationContractValidation::validateAsset( asset, AnimationAssetSkeleton, 12 ) == AnimationInvalidArgument );
	asset.eKind = ( sirAnimationAssetKind_t )255;
	CHECK( SIRAnimationContractValidation::validateAsset( asset, asset.eKind, 12 ) == AnimationInvalidArgument );
	asset = createAsset( 12, AnimationAssetClip );
	asset.keyResource.m_nAssetId = 0;
	CHECK( SIRAnimationContractValidation::validateAsset( asset, AnimationAssetClip, 12 ) == AnimationInvalidArgument );
	asset = createAsset( 12, AnimationAssetClip );
	asset.keyResource.m_nTypeId = 0;
	CHECK( SIRAnimationContractValidation::validateAsset( asset, AnimationAssetClip, 12 ) == AnimationInvalidArgument );
	asset = createAsset( 12, AnimationAssetClip );
	asset.nCookedFormatId = 0;
	CHECK( SIRAnimationContractValidation::validateAsset( asset, AnimationAssetClip, 12 ) == AnimationInvalidArgument );
	asset = createAsset( 12, AnimationAssetClip );
	asset.nSchemaVersion = 0;
	CHECK( SIRAnimationContractValidation::validateAsset( asset, AnimationAssetClip, 12 ) == AnimationInvalidArgument );
	asset = createAsset( 12, AnimationAssetClip );
	asset.nReserved = 1;
	CHECK( SIRAnimationContractValidation::validateAsset( asset, AnimationAssetClip, 12 ) == AnimationInvalidArgument );
	asset = createAsset( 0, AnimationAssetClip );
	CHECK( SIRAnimationContractValidation::validateAsset( asset, AnimationAssetClip, 0 ) == AnimationStaleAsset );
}

static void checkState( void )
{
	SIRAnimationInstance instance = createInstance( 1 );
	CHECK( SIRAnimationContractValidation::validateInstance( instance ) == AnimationSuccess );
	instance.nEntityId = 0;
	CHECK( SIRAnimationContractValidation::validateInstance( instance ) == AnimationInvalidHandle );
	instance = createInstance( 1 );
	instance.nEntityGeneration = 0;
	CHECK( SIRAnimationContractValidation::validateInstance( instance ) == AnimationInvalidHandle );
	instance = createInstance( 1 );
	instance.nWorldGeneration = 0;
	CHECK( SIRAnimationContractValidation::validateInstance( instance ) == AnimationInvalidHandle );
	instance = createInstance( 1 );
	instance.nSlotGeneration = 0;
	CHECK( SIRAnimationContractValidation::validateInstance( instance ) == AnimationInvalidHandle );

	SIRAnimationStateSnapshot current = {};
	current.instance = createInstance( 1 );
	current.tick = createTick( 15 );
	current.graph = createAsset( 9, AnimationAssetGraph );
	current.nStateRevision = 3;
	current.nEventCursor = 5;
	current.nRootMotionCursor = 7;
	SIRAnimationStateSnapshot next = current;
	next.nStateRevision++;
	next.tick.nFixedTick++;
	next.nEventCursor++;
	CHECK( SIRAnimationContractValidation::validateStateAdvance( current, next ) == AnimationSuccess );
	next.instance.nEntityGeneration++;
	CHECK( SIRAnimationContractValidation::validateStateAdvance( current, next ) == AnimationStaleEntity );
	next = current;
	next.tick.nWorldEpoch++;
	CHECK( SIRAnimationContractValidation::validateStateAdvance( current, next ) == AnimationStaleEntity );
	next = current;
	next.tick.nCancellationGeneration++;
	CHECK( SIRAnimationContractValidation::validateStateAdvance( current, next ) == AnimationStaleEntity );
	next = current;
	next.instance.nEntityId = 0;
	CHECK( SIRAnimationContractValidation::validateStateAdvance( current, next ) == AnimationInvalidHandle );
	next = current;
	next.graph.nRevision++;
	CHECK( SIRAnimationContractValidation::validateStateAdvance( current, next ) == AnimationStaleAsset );
	next = current;
	CHECK( SIRAnimationContractValidation::validateStateAdvance( current, next ) == AnimationStalePose );
	next.nStateRevision++;
	next.tick.nFixedTick--;
	CHECK( SIRAnimationContractValidation::validateStateAdvance( current, next ) == AnimationStalePose );
	next = current;
	next.nStateRevision++;
	next.tick.nSubstep++;
	CHECK( SIRAnimationContractValidation::validateStateAdvance( current, next ) == AnimationSuccess );
	next.tick.nSubstep = 0;
	current.tick.nSubstep = 2;
	CHECK( SIRAnimationContractValidation::validateStateAdvance( current, next ) == AnimationStalePose );
	current.tick.nSubstep = 0;
	next = current;
	next.nStateRevision++;
	next.nEventCursor--;
	CHECK( SIRAnimationContractValidation::validateStateAdvance( current, next ) == AnimationStalePose );
	next = current;
	next.nStateRevision++;
	next.nRootMotionCursor--;
	CHECK( SIRAnimationContractValidation::validateStateAdvance( current, next ) == AnimationStalePose );
	next = current;
	current.nStateRevision = UINT64_MAX;
	next.nStateRevision = 0;
	CHECK( SIRAnimationContractValidation::validateStateAdvance( current, next ) == AnimationStalePose );
	current.instance.nEntityGeneration = 0;
	CHECK( SIRAnimationContractValidation::validateStateAdvance( current, next ) == AnimationInvalidHandle );
}

static void checkBounds( void )
{
	CHECK( SIRAnimationContractValidation::validateBufferRange( 4, 8, 2, 20 ) == AnimationSuccess );
	CHECK( SIRAnimationContractValidation::validateBufferRange( 4, 8, 3, 20 ) == AnimationOutOfCapacity );
	CHECK( SIRAnimationContractValidation::validateBufferRange( UINT64_MAX, 2, 2, UINT64_MAX ) == AnimationOutOfCapacity );
	CHECK( SIRAnimationContractValidation::validateBufferRange( 0, 0, 1, 100 ) == AnimationInvalidArgument );
	CHECK( SIRAnimationContractValidation::validateBufferRange( 101, 0, 0, 100 ) == AnimationOutOfCapacity );
	CHECK( SIRAnimationContractValidation::validateBufferRange( 0, 0, 0, 0 ) == AnimationSuccess );
	uint32_t indices[] = { 0, 3 };
	SIRAnimationBoneSelection selection = { indices, 2, 0 };
	CHECK( SIRAnimationContractValidation::validateBoneSelection( selection, 4 ) == AnimationSuccess );
	CHECK( SIRAnimationContractValidation::validateBoneSelection( selection, 3 ) == AnimationOutOfCapacity );
	CHECK( SIRAnimationContractValidation::validateBoneSelection( selection, 0 ) == AnimationInvalidArgument );
	selection.nBoneCount = 5;
	CHECK( SIRAnimationContractValidation::validateBoneSelection( selection, 4 ) == AnimationInvalidArgument );
	selection.nBoneCount = 2;
	selection.pBoneIndices = nullptr;
	CHECK( SIRAnimationContractValidation::validateBoneSelection( selection, 4 ) == AnimationInvalidArgument );
	selection.pBoneIndices = indices;
	indices[1] = 0;
	CHECK( SIRAnimationContractValidation::validateBoneSelection( selection, 4 ) == AnimationInvalidArgument );
	indices[1] = 3;
	indices[0] = 4;
	CHECK( SIRAnimationContractValidation::validateBoneSelection( selection, 4 ) == AnimationOutOfCapacity );
	indices[0] = 0;
	indices[1] = 1;
	CHECK( SIRAnimationContractValidation::validateBoneSelection( selection, 4 ) == AnimationSuccess );
	indices[1] = 3;
	selection.nBoneCount = 0;
	selection.pBoneIndices = nullptr;
	CHECK( SIRAnimationContractValidation::validateBoneSelection( selection, 4 ) == AnimationSuccess );
	CHECK( SIRAnimationContractValidation::validateBoneSelection( selection, 0 ) == AnimationInvalidArgument );

	SIRAnimationGraphRequest graph = {};
	graph.nMaximumEvents = 2;
	graph.nMaximumLayers = 2;
	SIRAnimationGraphLayer layers[2] = {};
	SIRAnimationEvent events[2] = {};
	SIRAnimationGraphScratch scratch = { layers, events, 2, 2 };
	CHECK( SIRAnimationContractValidation::validateGraphScratch( graph, scratch ) == AnimationSuccess );
	graph.nMaximumEvents = 3;
	CHECK( SIRAnimationContractValidation::validateGraphScratch( graph, scratch ) == AnimationOutOfCapacity );
	graph.nMaximumEvents = 2;
	graph.nMaximumLayers = 3;
	CHECK( SIRAnimationContractValidation::validateGraphScratch( graph, scratch ) == AnimationOutOfCapacity );
	graph.nMaximumLayers = 2;
	scratch.pLayers = nullptr;
	CHECK( SIRAnimationContractValidation::validateGraphScratch( graph, scratch ) == AnimationInvalidArgument );
	scratch.pLayers = layers;
	scratch.pEvents = nullptr;
	CHECK( SIRAnimationContractValidation::validateGraphScratch( graph, scratch ) == AnimationInvalidArgument );
	graph.nMaximumLayers = 0;
	graph.nMaximumEvents = 0;
	CHECK( SIRAnimationContractValidation::validateGraphScratch( graph, scratch ) == AnimationSuccess );
}

static void checkPublication( void )
{
	SIRAnimationTransform transforms[2] = {};
	transforms[0].fRotation[3] = 1;
	transforms[1].fRotation[3] = 1;
	SIRAnimationPosePublication pose = {};
	pose.instance = createInstance( 1 );
	pose.rig = createAsset( 4, AnimationAssetSkeleton );
	pose.tick = createTick( 12 );
	pose.pModelTransforms = transforms;
	pose.nTransformCount = 2;
	for ( int i = 0; i < 3; ++i ) {
		pose.conservativeBounds.fMaximum[i] = 1;
	}
	CHECK( SIRAnimationContractValidation::validatePublication( pose, 2 ) == AnimationSuccess );
	CHECK( SIRAnimationContractValidation::validatePublication( pose, 1 ) == AnimationOutOfCapacity );
	CHECK( SIRAnimationContractValidation::validatePublication( pose, 0 ) == AnimationOutOfCapacity );
	pose.nTransformCount = 0;
	CHECK( SIRAnimationContractValidation::validatePublication( pose, 2 ) == AnimationOutOfCapacity );
	pose.nTransformCount = 2;
	pose.pModelTransforms = nullptr;
	CHECK( SIRAnimationContractValidation::validatePublication( pose, 2 ) == AnimationOutOfCapacity );
	pose.pModelTransforms = transforms;
	pose.rig.nRevision = 0;
	CHECK( SIRAnimationContractValidation::validatePublication( pose, 2 ) == AnimationStaleAsset );
	pose.rig.nRevision = 4;
	pose.instance.nEntityGeneration = 0;
	CHECK( SIRAnimationContractValidation::validatePublication( pose, 2 ) == AnimationStaleEntity );
	pose.instance = createInstance( 1 );
	transforms[0].fTranslation[0] = std::numeric_limits<float>::quiet_NaN();
	CHECK( SIRAnimationContractValidation::validatePublication( pose, 2 ) == AnimationInvalidArgument );
	transforms[0].fTranslation[0] = 0;
	transforms[0].fRotation[0] = std::numeric_limits<float>::infinity();
	CHECK( SIRAnimationContractValidation::validatePublication( pose, 2 ) == AnimationInvalidArgument );
	transforms[0].fRotation[0] = 0;
	transforms[0].fScale[0] = std::numeric_limits<float>::quiet_NaN();
	CHECK( SIRAnimationContractValidation::validatePublication( pose, 2 ) == AnimationInvalidArgument );
	transforms[0].fScale[0] = 0;
	pose.conservativeBounds.fMinimum[0] = std::numeric_limits<float>::quiet_NaN();
	CHECK( SIRAnimationContractValidation::validatePublication( pose, 2 ) == AnimationInvalidArgument );
	pose.conservativeBounds.fMinimum[0] = 0;
	pose.conservativeBounds.fMinimum[1] = 2;
	CHECK( SIRAnimationContractValidation::validatePublication( pose, 2 ) == AnimationInvalidArgument );
	pose.conservativeBounds.fMinimum[1] = 0;
	pose.conservativeBounds.fMaximum[0] = std::numeric_limits<float>::infinity();
	CHECK( SIRAnimationContractValidation::validatePublication( pose, 2 ) == AnimationInvalidArgument );
	pose.conservativeBounds.fMaximum[0] = 1;
}

static void checkAuthority( void )
{
	SIRAnimationAuthorityRequest request = {};
	request.instance = createInstance( 1 );
	request.effectiveTick = createTick( 20 );
	request.eNewOwner = AnimationAuthorityPhysics;
	request.nExpectedAuthorityGeneration = 7;
	SIRAnimationAuthorityAck ack = {};
	ack.effectiveTick = request.effectiveTick;
	ack.eOwner = request.eNewOwner;
	ack.nAuthorityGeneration = 8;
	CHECK( SIRAnimationContractValidation::validateAuthorityAck( request, ack ) == AnimationSuccess );
	ack.eOwner = AnimationAuthorityAnimation;
	CHECK( SIRAnimationContractValidation::validateAuthorityAck( request, ack ) == AnimationAuthorityConflict );
	ack.eOwner = request.eNewOwner;
	ack.effectiveTick.nWorldEpoch++;
	CHECK( SIRAnimationContractValidation::validateAuthorityAck( request, ack ) == AnimationStalePose );
	ack.effectiveTick = request.effectiveTick;
	ack.effectiveTick.nFixedTick++;
	CHECK( SIRAnimationContractValidation::validateAuthorityAck( request, ack ) == AnimationStalePose );
	ack.effectiveTick = request.effectiveTick;
	ack.effectiveTick.nSubstep++;
	CHECK( SIRAnimationContractValidation::validateAuthorityAck( request, ack ) == AnimationStalePose );
	ack.effectiveTick = request.effectiveTick;
	ack.effectiveTick.nCancellationGeneration++;
	CHECK( SIRAnimationContractValidation::validateAuthorityAck( request, ack ) == AnimationStalePose );
	ack.effectiveTick = request.effectiveTick;
	ack.nAuthorityGeneration++;
	CHECK( SIRAnimationContractValidation::validateAuthorityAck( request, ack ) == AnimationStalePose );
	ack.nAuthorityGeneration = 8;
	request.nExpectedAuthorityGeneration = UINT64_MAX;
	CHECK( SIRAnimationContractValidation::validateAuthorityAck( request, ack ) == AnimationStalePose );
	request.nExpectedAuthorityGeneration = 7;
	request.eNewOwner = ( sirAnimationAuthority_t )255;
	CHECK( SIRAnimationContractValidation::validateAuthorityAck( request, ack ) == AnimationAuthorityConflict );
	request.eNewOwner = AnimationAuthorityPhysics;
	request.instance.nEntityId = 0;
	CHECK( SIRAnimationContractValidation::validateAuthorityAck( request, ack ) == AnimationStaleEntity );
}

static void checkGraphics( void )
{
	sirGraphicsCapabilities_t graphics = {};
	sirAnimationDeformationMode_t mode = AnimationDeformCompute;
	CHECK( SIRAnimationContractValidation::selectDeformation( graphics, AnimationDeformCompute, &mode ) == AnimationSuccess );
	CHECK( mode == AnimationDeformCpu );
	graphics.nFeatureMask = SIR_GRAPHICS_FEATURE_GRAPHICS;
	graphics.nPipelineModelMask = 1U << ( SIR_GRAPHICS_PIPELINE_MODEL_PROGRAMMABLE - 1 );
	CHECK( SIRAnimationContractValidation::selectDeformation( graphics, AnimationDeformCompute, &mode ) == AnimationSuccess );
	CHECK( mode == AnimationDeformVertex );
	graphics.nFeatureMask |= SIR_GRAPHICS_FEATURE_COMPUTE | SIR_GRAPHICS_FEATURE_SHADER_STORAGE;
	CHECK( SIRAnimationContractValidation::selectDeformation( graphics, AnimationDeformCompute, &mode ) == AnimationSuccess );
	CHECK( mode == AnimationDeformCompute );
	CHECK( SIRAnimationContractValidation::selectDeformation( graphics, AnimationDeformCpu, &mode ) == AnimationSuccess );
	CHECK( mode == AnimationDeformCpu );
	CHECK( SIRAnimationContractValidation::selectDeformation( graphics, AnimationDeformVertex, nullptr ) ==
	       AnimationInvalidArgument );
	CHECK( SIRAnimationContractValidation::selectDeformation( graphics, ( sirAnimationDeformationMode_t )255, &mode ) ==
	       AnimationInvalidArgument );
	graphics.nFeatureMask = SIR_GRAPHICS_FEATURE_GRAPHICS | SIR_GRAPHICS_FEATURE_FIXED_FUNCTION;
	graphics.nPipelineModelMask = 1U << ( SIR_GRAPHICS_PIPELINE_MODEL_FIXED_FUNCTION - 1 );
	CHECK( SIRAnimationContractValidation::selectDeformation( graphics, AnimationDeformVertex, &mode ) == AnimationSuccess );
	CHECK( mode == AnimationDeformCpu );
	graphics.nFeatureMask = SIR_GRAPHICS_FEATURE_COMPUTE;
	CHECK( SIRAnimationContractValidation::selectDeformation( graphics, AnimationDeformCompute, &mode ) == AnimationSuccess );
	CHECK( mode == AnimationDeformCpu );

	sirGraphicsCompletionSet_t completion = {};
	completion.nDeviceGeneration = 9;
	completion.nQueueMask = ( 1U << SIR_GRAPHICS_QUEUE_DIRECT ) | ( 1U << SIR_GRAPHICS_QUEUE_COPY );
	completion.szQueueValues[SIR_GRAPHICS_QUEUE_DIRECT] = 4;
	completion.szQueueValues[SIR_GRAPHICS_QUEUE_COPY] = 12;
	CHECK( SIRAnimationContractValidation::validateGraphicsCompletion( completion, 9 ) == AnimationSuccess );
	CHECK( SIRAnimationContractValidation::validateGraphicsCompletion( completion, 10 ) == AnimationStalePose );
	CHECK( SIRAnimationContractValidation::validateGraphicsCompletion( completion, 0 ) == AnimationStalePose );
	completion.nQueueMask |= 1U << 7;
	CHECK( SIRAnimationContractValidation::validateGraphicsCompletion( completion, 9 ) == AnimationStalePose );
	completion.nQueueMask &= ~( 1U << 7 );
	completion.szQueueValues[SIR_GRAPHICS_QUEUE_COPY] = 0;
	CHECK( SIRAnimationContractValidation::validateGraphicsCompletion( completion, 9 ) == AnimationInvalidArgument );
	completion.nQueueMask = 0;
	CHECK( SIRAnimationContractValidation::validateGraphicsCompletion( completion, 9 ) == AnimationSuccess );
}

static void checkLeases( void )
{
	SIRAnimationContractPoseSlot poses[2] = {};
	SIRAnimationContractReaderSlot readers[2] = {};
	SIRAnimationContractLeasePool pool;
	CHECK( pool.initialize( nullptr, 2, readers, 2 ) == AnimationInvalidArgument );
	CHECK( pool.initialize( poses, 2, nullptr, 2 ) == AnimationInvalidArgument );
	CHECK( pool.initialize( poses, 0, readers, 2 ) == AnimationInvalidArgument );
	CHECK( pool.initialize( poses, 2, readers, 0 ) == AnimationInvalidArgument );
	CHECK( pool.acquire( { 0, 1 }, nullptr ) == AnimationInvalidArgument );
	CHECK( pool.acquire( { 0, 1 }, ( SIRAnimationPoseLease * )nullptr ) == AnimationInvalidArgument );
	CHECK( pool.registerPose( { 0, 1 }, createInstance( 1 ), createTick( 1 ) ) == AnimationInvalidHandle );
	CHECK( pool.cancelEpoch( 3, 1 ) == AnimationInvalidHandle );
	CHECK( pool.retirePose( { 0, 1 } ) == AnimationInvalidHandle );
	CHECK( pool.initialize( poses, 2, readers, 2 ) == AnimationSuccess );
	CHECK( pool.initialize( poses, 2, readers, 2 ) == AnimationBusy );
	CHECK( pool.getOutstandingReaders() == 0 );
	CHECK( pool.registerPose( { 2, 1 }, createInstance( 1 ), createTick( 1 ) ) == AnimationInvalidHandle );
	CHECK( pool.registerPose( { 0, 0 }, createInstance( 1 ), createTick( 1 ) ) == AnimationInvalidHandle );
	CHECK( pool.registerPose( { 0, 1 }, createInstance( 0 ), createTick( 1 ) ) == AnimationStaleEntity );
	CHECK( pool.registerPose( { 0, 1 }, createInstance( 1 ), createTick( 1 ) ) == AnimationSuccess );
	CHECK( pool.registerPose( { 0, 1 }, createInstance( 1 ), createTick( 1 ) ) == AnimationStalePose );
	SIRAnimationPoseLease leaseA = {};
	SIRAnimationPoseLease leaseB = {};
	CHECK( pool.acquire( { 0, 1 }, &leaseA ) == AnimationSuccess );
	CHECK( pool.acquire( { 0, 1 }, &leaseB ) == AnimationSuccess );
	CHECK( leaseA.nReaderEpoch != leaseB.nReaderEpoch );
	CHECK( pool.getOutstandingReaders() == 2 );
	SIRAnimationPoseLease rejected = {};
	CHECK( pool.acquire( { 0, 1 }, &rejected ) == AnimationOutOfCapacity );
	CHECK( pool.registerPose( { 0, 2 }, createInstance( 1 ), createTick( 2 ) ) == AnimationBusy );
	CHECK( pool.retirePose( { 0, 1 } ) == AnimationBusy );
	CHECK( pool.cancelEpoch( 3, 0 ) == AnimationSuccess );
	CHECK( pool.acquire( { 0, 1 }, &rejected ) == AnimationOutOfCapacity );
	CHECK( pool.cancelEpoch( 3, 1 ) == AnimationSuccess );
	CHECK( pool.acquire( { 0, 1 }, &rejected ) == AnimationStalePose );
	CHECK( pool.getOutstandingReaders() == 2 );
	CHECK( pool.release( leaseA ) == AnimationSuccess );
	CHECK( pool.release( leaseA ) == AnimationInvalidHandle );
	CHECK( pool.getOutstandingReaders() == 1 );
	CHECK( pool.registerPose( { 0, 2 }, createInstance( 1 ), createTick( 2 ) ) == AnimationBusy );
	CHECK( pool.release( leaseB ) == AnimationSuccess );
	CHECK( pool.getOutstandingReaders() == 0 );
	CHECK( pool.retirePose( { 0, 1 } ) == AnimationSuccess );
	CHECK( pool.retirePose( { 0, 1 } ) == AnimationStalePose );
	CHECK( pool.registerPose( { 0, 1 }, createInstance( 1 ), createTick( 2 ) ) == AnimationStalePose );
	CHECK( pool.registerPose( { 0, 2 }, createInstance( 1 ), createTick( 2 ) ) == AnimationCancelled );
	SIRAnimationTick resumed = createTick( 2 );
	resumed.nCancellationGeneration = 2;
	CHECK( pool.registerPose( { 0, 2 }, createInstance( 1 ), resumed ) == AnimationSuccess );
	CHECK( pool.acquire( { 0, 1 }, &rejected ) == AnimationStalePose );
	CHECK( pool.acquire( { 0, 2 }, &rejected ) == AnimationSuccess );
	CHECK( rejected.nLeaseGeneration != leaseA.nLeaseGeneration );
	CHECK( pool.release( leaseA ) == AnimationInvalidHandle );
	CHECK( pool.release( rejected ) == AnimationSuccess );
	CHECK( pool.retirePose( { 0, 2 } ) == AnimationSuccess );
	CHECK( pool.registerPose( { 0, 3 }, createInstance( 2 ), resumed ) == AnimationSuccess );
	CHECK( pool.registerPose( { 0, 2 }, createInstance( 1 ), createTick( 3 ) ) == AnimationStalePose );
	CHECK( pool.acquire( { 3, 1 }, &rejected ) == AnimationInvalidHandle );
	CHECK( pool.acquire( { 0, 0 }, &rejected ) == AnimationInvalidHandle );
	CHECK( pool.retirePose( { 3, 1 } ) == AnimationInvalidHandle );
	CHECK( pool.release( { { 0, 3 }, 999, 1, 0 } ) == AnimationInvalidHandle );
	CHECK( pool.release( { { 0, 3 }, 0, 1, 0 } ) == AnimationInvalidHandle );
	CHECK( pool.release( { { 0, 3 }, 1, 1, 1 } ) == AnimationInvalidHandle );
	CHECK( pool.acquire( { 0, 3 }, &rejected ) == AnimationSuccess );
	const SIRAnimationPoseLease validLease = rejected;
	rejected.pose.nGeneration--;
	CHECK( pool.release( rejected ) == AnimationInvalidHandle );
	rejected = validLease;
	rejected.nLeaseGeneration++;
	CHECK( pool.release( rejected ) == AnimationInvalidHandle );
	CHECK( pool.getOutstandingReaders() == 1 );
	CHECK( pool.shutdown() == AnimationBusy );
	CHECK( pool.getOutstandingReaders() == 1 );
	CHECK( pool.release( validLease ) == AnimationSuccess );
	CHECK( pool.retirePose( { 0, 3 } ) == AnimationSuccess );
	CHECK( pool.shutdown() == AnimationSuccess );
	CHECK( pool.getOutstandingReaders() == 0 );
	CHECK( pool.registerPose( { 0, 4 }, createInstance( 1 ), createTick( 4 ) ) == AnimationInvalidHandle );
}

static void checkAdversarialLeaseStorage( void )
{
	SIRAnimationContractPoseSlot poses[2] = {};
	SIRAnimationContractReaderSlot readers[2] = {};
	SIRAnimationContractLeasePool pool;
	struct SIROrderedStorage
	{
		SIRAnimationContractPoseSlot poses[2];
		SIRAnimationContractReaderSlot readers[2];
	};
	SIROrderedStorage ordered = {};
	SIRAnimationContractLeasePool orderedPool;
	CHECK( orderedPool.initialize( ordered.poses, 2, ordered.readers, 2 ) == AnimationSuccess );
	CHECK( orderedPool.shutdown() == AnimationSuccess );
	// A malformed caller buffer must never be dereferenced.
	alignas( SIRAnimationContractPoseSlot ) uint8_t unalignedPoses[sizeof( poses ) + 8] = {};
	alignas( SIRAnimationContractReaderSlot ) uint8_t unalignedReaders[sizeof( readers ) + 8] = {};
	CHECK( pool.initialize( ( SIRAnimationContractPoseSlot * )( unalignedPoses + 1 ), 2, readers, 2 ) == AnimationInvalidArgument );
	CHECK( pool.initialize( poses, 2, ( SIRAnimationContractReaderSlot * )( unalignedReaders + 1 ), 2 ) ==
	       AnimationInvalidArgument );
	CHECK( pool.initialize( poses, 2, ( SIRAnimationContractReaderSlot * )poses, 2 ) == AnimationInvalidArgument );
	const uintptr_t nAlignedHigh = UINTPTR_MAX - ( UINTPTR_MAX % alignof( SIRAnimationContractPoseSlot ) );
	CHECK( pool.initialize( ( SIRAnimationContractPoseSlot * )nAlignedHigh, 2, readers, 2 ) == AnimationOutOfCapacity );
	const uintptr_t nReaderHigh = UINTPTR_MAX - ( UINTPTR_MAX % alignof( SIRAnimationContractReaderSlot ) );
	CHECK( pool.initialize( poses, 2, ( SIRAnimationContractReaderSlot * )nReaderHigh, 2 ) == AnimationOutOfCapacity );
	SIRAnimationPoseLease lease = {};
	CHECK( pool.acquire( { 0, 1 }, &lease ) == AnimationInvalidHandle );
	CHECK( pool.release( lease ) == AnimationInvalidHandle );
	CHECK( pool.initialize( poses, 2, readers, 2 ) == AnimationSuccess );
	CHECK( pool.registerPose( { 0, 1 }, createInstance( 1 ), createTick( 1 ) ) == AnimationSuccess );
	CHECK( pool.retirePose( { 0, 0 } ) == AnimationInvalidHandle );
	CHECK( pool.acquire( { 0, 1 }, &lease ) == AnimationSuccess );
	// External bounded storage is caller-owned. Fault injection deliberately
	// corrupts bookkeeping to test every stale-ticket rejection path.
	SIRAnimationPoseLease forged = lease;
	forged.pose.nSlot = 1;
	CHECK( pool.release( forged ) == AnimationInvalidHandle );
	forged = lease;
	forged.pose.nGeneration++;
	CHECK( pool.release( forged ) == AnimationInvalidHandle );
	readers[0].pose.nSlot = 2;
	forged = lease;
	forged.pose.nSlot = 2;
	CHECK( pool.release( forged ) == AnimationInvalidHandle );
	readers[0].pose = lease.pose;
	poses[0].nGeneration++;
	CHECK( pool.release( lease ) == AnimationStalePose );
	poses[0].nGeneration--;
	poses[0].nActiveReaders = 0;
	CHECK( pool.release( lease ) == AnimationStalePose );
	poses[0].nActiveReaders = 1;
	CHECK( pool.release( lease ) == AnimationSuccess );
	CHECK( pool.retirePose( { 0, 1 } ) == AnimationSuccess );
	CHECK( pool.acquire( { 0, 1 }, &lease ) == AnimationStalePose );
	CHECK( pool.registerPose( { 0, 2 }, createInstance( 1 ), createTick( 2 ) ) == AnimationSuccess );
	CHECK( pool.retirePose( { 0, 1 } ) == AnimationStalePose );
	// Force ticket-generation exhaustion; the producer must report capacity.
	readers[0].nGeneration = UINT32_MAX;
	readers[1].nGeneration = UINT32_MAX;
	CHECK( pool.acquire( { 0, 2 }, &lease ) == AnimationOutOfCapacity );
	readers[0].nGeneration = 0;
	readers[1].nGeneration = 0;
	CHECK( pool.cancelEpoch( 3, 1 ) == AnimationSuccess );
	CHECK( pool.cancelEpoch( 3, 1 ) == AnimationSuccess );
	CHECK( pool.cancelEpoch( 3, 0 ) == AnimationSuccess );
	CHECK( pool.cancelEpoch( 4, 0 ) == AnimationSuccess );
	CHECK( pool.cancelEpoch( 3, 0 ) == AnimationSuccess );
	CHECK( pool.registerPose( { 0, 3 }, createInstance( 1 ), createTick( 3 ) ) == AnimationCancelled );
	SIRAnimationTick future = createTick( 3 );
	future.nWorldEpoch = 5;
	CHECK( pool.registerPose( { 0, 3 }, createInstance( 1 ), future ) == AnimationSuccess );
	CHECK( pool.acquire( { 0, 3 }, &lease ) == AnimationSuccess );
	CHECK( pool.cancelEpoch( 4, 0 ) == AnimationSuccess );
	CHECK( pool.release( lease ) == AnimationSuccess );
	CHECK( pool.retirePose( { 0, 3 } ) == AnimationSuccess );
	CHECK( pool.shutdown() == AnimationSuccess );
}

int main( void )
{
	checkAbi();
	checkCapacities();
	checkResources();
	checkState();
	checkBounds();
	checkPublication();
	checkAuthority();
	checkGraphics();
	checkLeases();
	checkAdversarialLeaseStorage();
	printf( "ANM-00: %u assertions, %u failures\n", s_nChecks, s_nFailures );
	return s_nFailures ? 1 : 0;
}
