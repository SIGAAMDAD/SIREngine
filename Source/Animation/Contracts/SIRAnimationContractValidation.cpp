/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include "SIRAnimationContractValidation.h"

#include <cmath>
#include <limits>

SIRAnimationResult SIRAnimationContractValidation::validateVersion( const SIRAnimationContractVersion& requested ) noexcept
{
	if ( requested.nMajor != SIR_ANIMATION_CONTRACT_MAJOR || requested.nStructSize < sizeof( SIRAnimationContractVersion ) ) {
		return SIRAnimationResult::AnimationVersionMismatch;
	}
	if ( requested.nMinor > SIR_ANIMATION_CONTRACT_MINOR || requested.nReserved != 0 ) {
		return SIRAnimationResult::AnimationVersionMismatch;
	}
	return SIRAnimationResult::AnimationSuccess;
}

SIRAnimationResult SIRAnimationContractValidation::validateCapacity( const SIRAnimationCapacityContract& capacity ) noexcept
{
	if ( !capacity.nMaximumInstances || !capacity.nMaximumBonesPerInstance || !capacity.nMaximumPoseSlots || !capacity.nMaximumConcurrentReaders ||
		 !capacity.nCpuScratchBudgetBytes || !capacity.nPoseStorageBudgetBytes ) {
		return SIRAnimationResult::AnimationInvalidArgument;
	}
	if ( validateBufferRange( 0, sizeof( SIRAnimationTransform ), capacity.nMaximumBonesPerInstance, capacity.nCpuScratchBudgetBytes ) !=
		 SIRAnimationResult::AnimationSuccess ) {
		return SIRAnimationResult::AnimationOutOfCapacity;
	}
	const uint64_t nBytesPerPose = static_cast<uint64_t>( sizeof( SIRAnimationTransform ) ) * capacity.nMaximumBonesPerInstance;
	if ( validateBufferRange( 0, nBytesPerPose, capacity.nMaximumPoseSlots, capacity.nPoseStorageBudgetBytes ) != SIRAnimationResult::AnimationSuccess ) {
		return SIRAnimationResult::AnimationOutOfCapacity;
	}
	return SIRAnimationResult::AnimationSuccess;
}

SIRAnimationResult SIRAnimationContractValidation::validateAsset(
	const SIRAnimationAssetRef& asset,
	SIRAnimationAssetKind eExpectedKind,
	uint64_t nExpectedRevision
) noexcept
{
	if ( asset.eKind != eExpectedKind || asset.eKind > SIRAnimationAssetKind::AnimationAssetRetarget || asset.keyResource.m_nAssetId == 0 ||
		 asset.keyResource.m_nTypeId == 0 || asset.nCookedFormatId == 0 || asset.nSchemaVersion == 0 || asset.nReserved != 0 ) {
		return SIRAnimationResult::AnimationInvalidArgument;
	}
	if ( asset.nRevision == 0 || asset.nRevision != nExpectedRevision ) {
		return SIRAnimationResult::AnimationStaleAsset;
	}
	return SIRAnimationResult::AnimationSuccess;
}

SIRAnimationResult SIRAnimationContractValidation::validateInstance( const SIRAnimationInstance& instance ) noexcept
{
	if ( instance.nEntityId == 0 || instance.nEntityGeneration == 0 || instance.nWorldGeneration == 0 || instance.nSlotGeneration == 0 ) {
		return SIRAnimationResult::AnimationInvalidHandle;
	}
	return SIRAnimationResult::AnimationSuccess;
}

SIRAnimationResult SIRAnimationContractValidation::validateBoneSelection( const SIRAnimationBoneSelection& bones, uint32_t nMaximumBones ) noexcept
{
	if ( nMaximumBones == 0 || bones.nBoneCount > nMaximumBones || ( bones.nBoneCount != 0 && bones.pBoneIndices == nullptr ) ) {
		return SIRAnimationResult::AnimationInvalidArgument;
	}
	for ( uint32_t i = 0; i < bones.nBoneCount; ++i ) {
		if ( bones.pBoneIndices[i] >= nMaximumBones ) {
			return SIRAnimationResult::AnimationOutOfCapacity;
		}
		if ( i != 0 && bones.pBoneIndices[i] <= bones.pBoneIndices[i - 1] ) {
			return SIRAnimationResult::AnimationInvalidArgument;
		}
	}
	return SIRAnimationResult::AnimationSuccess;
}

SIRAnimationResult SIRAnimationContractValidation::validateStateAdvance(
	const SIRAnimationStateSnapshot& current,
	const SIRAnimationStateSnapshot& next
) noexcept
{
	if ( validateInstance( current.instance ) != SIRAnimationResult::AnimationSuccess ||
		 validateInstance( next.instance ) != SIRAnimationResult::AnimationSuccess ) {
		return SIRAnimationResult::AnimationInvalidHandle;
	}
	if ( memcmp( &current.instance, &next.instance, sizeof( current.instance ) ) != 0 || current.tick.nWorldEpoch != next.tick.nWorldEpoch ||
		 current.tick.nCancellationGeneration != next.tick.nCancellationGeneration ) {
		return SIRAnimationResult::AnimationStaleEntity;
	}
	if ( memcmp( &current.graph, &next.graph, sizeof( current.graph ) ) != 0 ) {
		return SIRAnimationResult::AnimationStaleAsset;
	}
	if ( current.nStateRevision == UINT64_MAX || next.nStateRevision != current.nStateRevision + 1 || next.tick.nFixedTick < current.tick.nFixedTick ||
		 ( next.tick.nFixedTick == current.tick.nFixedTick && next.tick.nSubstep < current.tick.nSubstep ) || next.nEventCursor < current.nEventCursor ||
		 next.nRootMotionCursor < current.nRootMotionCursor ) {
		return SIRAnimationResult::AnimationStalePose;
	}
	return SIRAnimationResult::AnimationSuccess;
}

SIRAnimationResult SIRAnimationContractValidation::validatePublication( const SIRAnimationPosePublication& pose, uint32_t nMaximumBones ) noexcept
{
	if ( validateInstance( pose.instance ) != SIRAnimationResult::AnimationSuccess ) {
		return SIRAnimationResult::AnimationStaleEntity;
	}
	if ( validateAsset( pose.rig, SIRAnimationAssetKind::AnimationAssetSkeleton, pose.rig.nRevision ) != SIRAnimationResult::AnimationSuccess ) {
		return SIRAnimationResult::AnimationStaleAsset;
	}
	if ( pose.nTransformCount == 0 || pose.nTransformCount > nMaximumBones || pose.pModelTransforms == nullptr ) {
		return SIRAnimationResult::AnimationOutOfCapacity;
	}
	for ( uint32_t i = 0; i < pose.nTransformCount; ++i ) {
		const SIRAnimationTransform& t = pose.pModelTransforms[i];
		for ( float f : t.fTranslation ) {
			if ( !std::isfinite( f ) ) {
				return SIRAnimationResult::AnimationInvalidArgument;
			}
		}
		for ( float f : t.fRotation ) {
			if ( !std::isfinite( f ) ) {
				return SIRAnimationResult::AnimationInvalidArgument;
			}
		}
		for ( float f : t.fScale ) {
			if ( !std::isfinite( f ) ) {
				return SIRAnimationResult::AnimationInvalidArgument;
			}
		}
	}
	for ( uint32_t i = 0; i < 3; ++i ) {
		if ( !std::isfinite( pose.conservativeBounds.fMinimum[i] ) || !std::isfinite( pose.conservativeBounds.fMaximum[i] ) ||
			 pose.conservativeBounds.fMinimum[i] > pose.conservativeBounds.fMaximum[i] ) {
			return SIRAnimationResult::AnimationInvalidArgument;
		}
	}
	return SIRAnimationResult::AnimationSuccess;
}

SIRAnimationResult SIRAnimationContractValidation::validateGraphScratch(
	const SIRAnimationGraphRequest& request,
	const SIRAnimationGraphScratch& scratch
) noexcept
{
	if ( request.nMaximumLayers > scratch.nLayerCapacity || request.nMaximumEvents > scratch.nEventCapacity ) {
		return SIRAnimationResult::AnimationOutOfCapacity;
	}
	if ( ( request.nMaximumLayers && !scratch.pLayers ) || ( request.nMaximumEvents && !scratch.pEvents ) ) {
		return SIRAnimationResult::AnimationInvalidArgument;
	}
	return SIRAnimationResult::AnimationSuccess;
}

SIRAnimationResult SIRAnimationContractValidation::validateBufferRange( uint64_t nOffset, uint64_t nStride, uint64_t nCount, uint64_t nCapacity ) noexcept
{
	if ( nCount != 0 && nStride == 0 ) {
		return SIRAnimationResult::AnimationInvalidArgument;
	}
	if ( nCount != 0 && nStride > ( UINT64_MAX - nOffset ) / nCount ) {
		return SIRAnimationResult::AnimationOutOfCapacity;
	}
	if ( nOffset > nCapacity || nCount * nStride > nCapacity - nOffset ) {
		return SIRAnimationResult::AnimationOutOfCapacity;
	}
	return SIRAnimationResult::AnimationSuccess;
}

SIRAnimationResult SIRAnimationContractValidation::validateAuthorityAck(
	const SIRAnimationAuthorityRequest& request,
	const SIRAnimationAuthorityAck& acknowledgement
) noexcept
{
	if ( validateInstance( request.instance ) != SIRAnimationResult::AnimationSuccess ) {
		return SIRAnimationResult::AnimationStaleEntity;
	}
	if ( request.eNewOwner > SIRAnimationAuthority::AnimationAuthorityPhysics || acknowledgement.eOwner != request.eNewOwner ) {
		return SIRAnimationResult::AnimationAuthorityConflict;
	}
	if ( acknowledgement.effectiveTick.nFixedTick != request.effectiveTick.nFixedTick ||
		 acknowledgement.effectiveTick.nWorldEpoch != request.effectiveTick.nWorldEpoch ||
		 acknowledgement.effectiveTick.nSubstep != request.effectiveTick.nSubstep ||
		 acknowledgement.effectiveTick.nCancellationGeneration != request.effectiveTick.nCancellationGeneration ||
		 request.nExpectedAuthorityGeneration == UINT64_MAX || acknowledgement.nAuthorityGeneration != request.nExpectedAuthorityGeneration + 1 ) {
		return SIRAnimationResult::AnimationStalePose;
	}
	return SIRAnimationResult::AnimationSuccess;
}

SIRAnimationResult SIRAnimationContractValidation::validateGraphicsCompletion(
	const sirGraphicsCompletionSet_t& completion,
	uint32_t nExpectedDeviceGeneration
) noexcept
{
	const uint32_t nAllLanes = ( 1U << SIRGraphicsQueue::SIR_GRAPHICS_QUEUE_COUNT ) - 1U;
	if ( nExpectedDeviceGeneration == 0 || completion.nDeviceGeneration != nExpectedDeviceGeneration || ( completion.nQueueMask & ~nAllLanes ) != 0 ) {
		return SIRAnimationResult::AnimationStalePose;
	}
	for ( uint32_t i = 0; i < SIRGraphicsQueue::SIR_GRAPHICS_QUEUE_COUNT; ++i ) {
		if ( ( completion.nQueueMask & ( 1U << i ) ) != 0 && completion.szQueueValues[i] == 0 ) {
			return SIRAnimationResult::AnimationInvalidArgument;
		}
	}
	return SIRAnimationResult::AnimationSuccess;
}

SIRAnimationResult SIRAnimationContractValidation::selectDeformation(
	const sirGraphicsCapabilities_t& graphics,
	SIRAnimationDeformationMode ePreferred,
	SIRAnimationDeformationMode *pSelected
) noexcept
{
	if ( !pSelected || ePreferred > SIRAnimationDeformationMode::AnimationDeformCompute ) {
		return SIRAnimationResult::AnimationInvalidArgument;
	}
	const bool bCompute = ( graphics.nFeatureMask & SIRGraphicsFeature::SIR_GRAPHICS_FEATURE_COMPUTE ) != 0 &&
						  ( graphics.nFeatureMask & SIRGraphicsFeature::SIR_GRAPHICS_FEATURE_SHADER_STORAGE ) != 0;
	const uint32_t nProgrammableModels = ( 1U << ( SIRGraphicsPipelineModel::SIR_GRAPHICS_PIPELINE_MODEL_PROGRAMMABLE - 1 ) ) |
										 ( 1U << ( SIRGraphicsPipelineModel::SIR_GRAPHICS_PIPELINE_MODEL_MODERN - 1 ) );
	const bool bVertex =
		( graphics.nFeatureMask & SIRGraphicsFeature::SIR_GRAPHICS_FEATURE_GRAPHICS ) != 0 && ( graphics.nPipelineModelMask & nProgrammableModels ) != 0;
	*pSelected = ( ePreferred == SIRAnimationDeformationMode::AnimationDeformCompute && bCompute ) ? SIRAnimationDeformationMode::AnimationDeformCompute
				 : ( ePreferred != SIRAnimationDeformationMode::AnimationDeformCpu && bVertex )	   ? SIRAnimationDeformationMode::AnimationDeformVertex
																								   : SIRAnimationDeformationMode::AnimationDeformCpu;
	return SIRAnimationResult::AnimationSuccess;
}
