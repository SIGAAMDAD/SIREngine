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

#ifndef __SIR_SCRIPT_OPTIMIZATION_PROTOCOL_H__
#define __SIR_SCRIPT_OPTIMIZATION_PROTOCOL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Core/SIRScriptArtifactCache.h>

// Scripting-language-independent record sent to an external optimizer.
// A caller computes the recipe key from canonical source/dependency/toolchain
// inputs. It is never constructed from a host pointer or process-local ID.
enum class SIRScriptOptimizationTier : uint32_t
{
	ScriptOptBaseline = 0,
	ScriptOptTargetCpu = 1,
	ScriptOptProfileGuided = 2
};

struct SIRScriptOptimizationRequest
{
	uint64_t nJobId;
	SIRScriptCodeArtifact artifact;
	SIRScriptCacheKey key;
	uint64_t nInputBytes;
	SIRScriptOptimizationTier eTier;
	uint32_t nFlags;
};

struct SIRScriptOptimizationReply
{
	uint64_t nJobId;
	SIRScriptResult eResult;
	SIRScriptCachedArtifact cached;
};

// Canonical versioned IPC records: no C++ padding, pointers or executable
// bytes on the wire. The SHA-256 trailer detects transport corruption;
// completion still requires a trusted worker and cache payload verification.
class SIRScriptOptimizationProtocol
{
public:
	static constexpr uint32_t REQUEST_BYTES = 160;
	static constexpr uint32_t REPLY_BYTES = 200;

	static SIRScriptResult encodeRequest( const SIRScriptOptimizationRequest& request, uint8_t szOutput[REQUEST_BYTES] ) noexcept;
	static SIRScriptResult decodeRequest( const uint8_t *pInput, uint32_t nBytes, SIRScriptOptimizationRequest *pRequest ) noexcept;
	static SIRScriptResult encodeReply( const SIRScriptOptimizationReply& reply, uint8_t szOutput[REPLY_BYTES] ) noexcept;
	static SIRScriptResult decodeReply( const uint8_t *pInput, uint32_t nBytes, SIRScriptOptimizationReply *pReply ) noexcept;
	static SIRScriptResult validateCompletion( const SIRScriptOptimizationRequest& request, const SIRScriptOptimizationReply& reply ) noexcept;

private:
	static bool validRequest( const SIRScriptOptimizationRequest& request ) noexcept;
	static bool validReply( const SIRScriptOptimizationReply& reply ) noexcept;
};

#endif // __SIR_SCRIPT_OPTIMIZATION_PROTOCOL_H__
