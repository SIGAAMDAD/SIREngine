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
#include <Animation/Cooked/SIRAnimationCooked.h>
#include <SceneCooker/Animation/SIRAnimationCooker.h>
#include <gtest/gtest.h>

TEST( SIRAnimationCook, InvalidInputsDoNotPublish )
{
	SIRAnimationCookSkeletonInput rig = {};
	uint8_t bytes[256] = {};
	SIRAnimationCookOutput output = { bytes, sizeof( bytes ), 0 };
	EXPECT_EQ( AnimCookInvalid, SIRAnimationCooker::cookSkeleton( rig, &output ) );
	SIRAnimationCookClipInput clip = {};
	EXPECT_EQ( AnimCookInvalid, SIRAnimationCooker::cookClip( clip, &output ) );
}

TEST( SIRAnimationCook, InvalidArchiveRejected )
{
	uint8_t bytes[256] = {};
	SIRAnimationCookAssetInfo info = {};
	EXPECT_EQ( AnimCookCorrupt, SIRAnimationCooked::inspect( { bytes, sizeof( bytes ) }, &info ) );
	EXPECT_EQ( AnimCookInvalid, SIRAnimationCooked::inspect( { nullptr, 0 }, &info ) );
	EXPECT_EQ( AnimCookInvalid, SIRAnimationCooked::inspect( { bytes, sizeof( bytes ) }, nullptr ) );
}

TEST( SIRAnimationCook, CoarseOnlyTrackDecodes )
{
	SIRAnimationCookKey key = {};
	key.fComponents[6] = 1.0f;
	key.fComponents[7] = key.fComponents[8] = key.fComponents[9] = 1.0f;
	SIRAnimationCookTrack track = { 5, &key, 1, 1, {} };
	SIRAnimationCookClipInput clip = { &track, 1, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0, 10, 0.0f, 1.0f, 5, 1 };
	uint8_t bytes[512] = {};
	SIRAnimationCookOutput output = { bytes, sizeof( bytes ), 0 };
	ASSERT_EQ( AnimCookOk, SIRAnimationCooker::cookClip( clip, &output ) );
	SIRAnimationCookKey decoded = {};
	SIRAnimationCookTrackOutput result = { &decoded, 1, 0, false };
	EXPECT_EQ( AnimCookOk, SIRAnimationCooked::readTrack( { bytes, output.nWritten }, 5, true, &result ) );
	EXPECT_TRUE( result.bUsedCoarse );
	EXPECT_EQ( 1U, result.nWritten );
}
