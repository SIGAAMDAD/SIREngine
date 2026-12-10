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

#ifndef __SIR_PREDICTION_SYSTEM_H__
#define __SIR_PREDICTION_SYSTEM_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Streaming/SIRStreamingTypes.h>

struct SIRPredictionCandidate
{
	SIRStreamingUnitKey key;
	uint8_t nConfidence;
	uint64_t nDeadlineTick;
	uint32_t nBytes;
};

struct SIRPredictionConfig
{
	SIRPredictionCandidate *pCandidates;
	uint32_t nCapacity;
	uint32_t nMaxPrefetchBytes;
	uint64_t nConsumerId;
};

struct SIRPredictionContext
{
	const SIRPredictionCandidate *pCandidates;
	uint32_t nCount;
	uint64_t nTick;
	uint32_t nEpoch;
};

struct SIRPredictionFeedback
{
	SIRStreamingUnitKey key;
	uint32_t nUsefulBytes;
	uint32_t nWastedBytes;
};

class SIRPredictionSystem final
{
public:
	sirStreamingResult_t initialize( const SIRPredictionConfig& ) noexcept;
	sirStreamingResult_t update( const SIRPredictionContext& ) noexcept;
	sirStreamingResult_t submitFeedback( const SIRPredictionFeedback& ) noexcept;
	uint32_t collectDemands( SIRStreamingDemand *, uint32_t ) noexcept;
	void reset( void ) noexcept;

private:
	SIRPredictionCandidate *m_pCandidates = nullptr;
	uint32_t m_nCapacity = 0, m_nCount = 0, m_nBudget = 0;
	uint64_t m_nConsumer = 0;
	bool m_bInitialized = false;
};

#endif // __SIR_PREDICTION_SYSTEM_H__
