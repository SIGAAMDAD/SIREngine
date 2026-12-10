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

#include <Animation/Contracts/SIRAnimationContractLeasePool.h>
#include <Animation/Contracts/SIRAnimationContractValidation.h>
#include <gtest/gtest.h>

TEST( SIRAnimationContract, VersionAndAssetIdentity )
{
	SIRAnimationContractVersion version = { sizeof( SIRAnimationContractVersion ), SIR_ANIMATION_CONTRACT_MAJOR,
	                                          SIR_ANIMATION_CONTRACT_MINOR, 0 };
	EXPECT_EQ( AnimationSuccess, SIRAnimationContractValidation::validateVersion( version ) );
	version.nMajor++;
	EXPECT_EQ( AnimationVersionMismatch, SIRAnimationContractValidation::validateVersion( version ) );
	SIRAnimationAssetRef asset = {};
	asset.keyResource.m_nAssetId = 10;
	asset.keyResource.m_nTypeId = 4;
	asset.nRevision = 7;
	asset.nCookedFormatId = 1;
	asset.nSchemaVersion = 1;
	asset.eKind = AnimationAssetClip;
	EXPECT_EQ( AnimationSuccess, SIRAnimationContractValidation::validateAsset( asset, AnimationAssetClip, 7 ) );
	EXPECT_EQ( AnimationStaleAsset, SIRAnimationContractValidation::validateAsset( asset, AnimationAssetClip, 8 ) );
}

TEST( SIRAnimationContract, RangeOverflowAndScratchBounds )
{
	EXPECT_EQ( AnimationOutOfCapacity, SIRAnimationContractValidation::validateBufferRange( UINT64_MAX, 8, 2, UINT64_MAX ) );
	EXPECT_EQ( AnimationSuccess, SIRAnimationContractValidation::validateBufferRange( 0, 8, 4, 32 ) );
	SIRAnimationGraphRequest request = {};
	request.nMaximumEvents = 2;
	SIRAnimationGraphScratch scratch = {};
	EXPECT_EQ( AnimationOutOfCapacity, SIRAnimationContractValidation::validateGraphScratch( request, scratch ) );
}

TEST( SIRAnimationContract, CancellationRetainsActiveBorrow )
{
	SIRAnimationContractPoseSlot poses[1] = {};
	SIRAnimationContractReaderSlot readers[2] = {};
	SIRAnimationContractLeasePool pool;
	ASSERT_EQ( AnimationSuccess, pool.initialize( poses, 1, readers, 2 ) );
	SIRAnimationInstance instance = { 99, 1, 1, 0, 1 };
	SIRAnimationTick tick = { 25, 10, 0, 1 };
	ASSERT_EQ( AnimationSuccess, pool.registerPose( { 0, 1 }, instance, tick ) );
	SIRAnimationPoseLease lease = {};
	ASSERT_EQ( AnimationSuccess, pool.acquire( { 0, 1 }, &lease ) );
	EXPECT_EQ( AnimationSuccess, pool.cancelEpoch( 10, 1 ) );
	EXPECT_EQ( AnimationStalePose, pool.acquire( { 0, 1 }, &lease ) );
	EXPECT_EQ( AnimationBusy, pool.retirePose( { 0, 1 } ) );
	EXPECT_EQ( 1U, pool.getOutstandingReaders() );
	EXPECT_EQ( AnimationSuccess, pool.release( lease ) );
	EXPECT_EQ( AnimationInvalidHandle, pool.release( lease ) );
	EXPECT_EQ( AnimationSuccess, pool.retirePose( { 0, 1 } ) );
	EXPECT_EQ( AnimationSuccess, pool.shutdown() );
}

TEST( SIRAnimationContract, FixedFunctionFallsBackToCPU )
{
	sirGraphicsCapabilities_t graphics = {};
	graphics.nFeatureMask = SIR_GRAPHICS_FEATURE_GRAPHICS | SIR_GRAPHICS_FEATURE_FIXED_FUNCTION;
	graphics.nPipelineModelMask = 1U << ( SIR_GRAPHICS_PIPELINE_MODEL_FIXED_FUNCTION - 1 );
	sirAnimationDeformationMode_t selected = AnimationDeformCompute;
	ASSERT_EQ( AnimationSuccess,
	           SIRAnimationContractValidation::selectDeformation( graphics, AnimationDeformVertex, &selected ) );
	EXPECT_EQ( AnimationDeformCpu, selected );
}
