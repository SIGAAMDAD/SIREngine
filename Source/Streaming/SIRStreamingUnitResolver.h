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

#ifndef __SIR_STREAMING_UNIT_RESOLVER_H__
#define __SIR_STREAMING_UNIT_RESOLVER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Streaming/SIRStreamingTypes.h>
#include <Streaming/Pack/SIRPackRuntimeTypes.h>

struct SIRStreamingChunkDemand
{
	SIRPackLookup lookup;
	uint32_t nChunkId;
	SIRStreamingTarget eTarget;
};

struct SIRStreamingUnitRecord
{
	SIRStreamingUnitKey key;
	const SIRStreamingChunkDemand *pChunks;
	uint32_t nChunkCount;
};

struct SIRStreamingUnitManifest
{
	uint32_t nGeneration;
	const SIRStreamingUnitRecord *pRecords;
	uint32_t nRecordCount;
};

struct SIRStreamingUnitResolverConfig
{
	SIRStreamingUnitRecord *pRecords;
	uint32_t nCapacity;
};

struct SIRStreamingUnitPlan
{
	SIRStreamingChunkDemand *pChunks;
	uint32_t nCapacity;
	uint32_t nRequired;
};

class SIRStreamingUnitResolver final
{
public:
	sirStreamingResult_t initialize( const SIRStreamingUnitResolverConfig& ) noexcept;
	sirStreamingResult_t resolve( const SIRStreamingUnitKey&, SIRStreamingUnitPlan * ) const noexcept;
	sirStreamingResult_t replaceManifest( const SIRStreamingUnitManifest& ) noexcept;

private:
	SIRStreamingUnitRecord *m_pRecords = nullptr;
	uint32_t m_nCount = 0, m_nCapacity = 0, m_nGeneration = 0;
	bool m_bInitialized = false;
};

#endif // __SIR_STREAMING_UNIT_RESOLVER_H__
