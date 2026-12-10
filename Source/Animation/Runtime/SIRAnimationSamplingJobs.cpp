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

#include "SIRAnimationSamplingJobs.h"
#include <Core/Jobs/SIRTaskScheduler.h>

SIRTaskResult SIRAnimationSamplingJobs::execute( void *pContext, SIRTaskHandle ) noexcept
{
	SIRAnimationSamplingJob *pJob = static_cast<SIRAnimationSamplingJob *>( pContext );
	if ( !pJob || !pJob->pCancellationGeneration || pJob->pCancellationGeneration->load( std::memory_order_acquire ) != pJob->nExpectedGeneration ) {
		if ( pJob ) {
			pJob->eResult = SIRAnimationCookResult::AnimCookMissing;
		}
		return SIRTaskResult::TaskResultFailure;
	}
	pJob->eResult = SIRAnimationSampler::sample( pJob->clip, pJob->options, &pJob->scratch, &pJob->pose );
	// Callers publish no pose while tasks are pending. A cancellation that
	// races execution must fail this task rather than publish stale output.
	if ( pJob->pCancellationGeneration->load( std::memory_order_acquire ) != pJob->nExpectedGeneration ) {
		pJob->eResult = SIRAnimationCookResult::AnimCookMissing;
		return SIRTaskResult::TaskResultFailure;
	}
	return pJob->eResult == SIRAnimationCookResult::AnimCookOk ? SIRTaskResult::TaskResultSuccess : SIRTaskResult::TaskResultFailure;
}

bool SIRAnimationSamplingJobs::submitBatch( SIRTaskScheduler& scheduler, const SIRAnimationSamplingBatch& batch ) noexcept
{
	if ( !batch.pJobs || !batch.pTasks || !batch.pHandles || !batch.nJobCount || batch.nJobCount > 4096 ) {
		return false;
	}
	for ( uint32_t i = 0; i < batch.nJobCount; ++i ) {
		const SIRAnimationSamplingJob& job = batch.pJobs[i];
		if ( !job.pCancellationGeneration || !job.scratch.pKeys || !job.pose.pLocalTransforms ) {
			return false;
		}
	}
	for ( uint32_t i = 0; i < batch.nJobCount; ++i ) {
		batch.pTasks[i] = { &SIRAnimationSamplingJobs::execute, &batch.pJobs[i], SIRTaskPriority::TaskPriorityNormal, SIRTaskExecutor::TaskExecCpu };
	}
	return scheduler.submitBatch( { batch.pTasks, batch.nJobCount, nullptr, 0 }, batch.pHandles );
}
