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

#ifndef __SIR_SCRIPT_OPTIMIZER_INPUT_STORE_H__
#define __SIR_SCRIPT_OPTIMIZER_INPUT_STORE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Core/SIRScriptOptimizationProtocol.h>
#include <Core/Platform/Shared/SIRThread.h>
#include <Core/VFS/SIRVirtualFileSystem.h>

struct SIRScriptOptimizerInputBuffers
{
	void *pRecipe;
	uint64_t nRecipeCapacity;
	void *pInput;
	uint64_t nInputCapacity;
	uint64_t nRecipeBytes;
};

// Stores an immutable build recipe and compiler input under the recipe hash.
// The job ID is deliberately excluded; identical recipe inputs can be reused
// across child-process starts. The frontend owns canonical recipe semantics.
class SIRScriptOptimizerInputStore
{
public:
	SIRScriptOptimizerInputStore( void ) noexcept;
	SIRScriptOptimizerInputStore( const SIRScriptOptimizerInputStore& ) = delete;
	SIRScriptOptimizerInputStore& operator=( const SIRScriptOptimizerInputStore& ) = delete;

	SIRScriptResult configure( const char *pszRoot, uint64_t nMaximumInputBytes, uint64_t nMaximumRecipeBytes ) noexcept;
	SIRScriptResult stage( const SIRScriptOptimizationRequest& request, const void *pRecipe, uint64_t nRecipeBytes, const void *pInput ) noexcept;
	SIRScriptResult inspect( const SIRScriptOptimizationRequest& request, uint64_t *pRecipeBytes ) const noexcept;
	SIRScriptResult fetch( const SIRScriptOptimizationRequest& request, SIRScriptOptimizerInputBuffers *pBuffers ) const noexcept;
	SIRScriptResult erase( SIRScriptCacheKey key ) noexcept;

protected:
	// The caller provisions and owns the input directory.

private:
	static constexpr uint32_t MAX_PATH_BYTES = 1024;
	static constexpr uint32_t HEADER_BYTES = 224;

	bool isOwnerThread( void ) const noexcept;
	bool formatPath( const SIRScriptCacheKey& key, char szPath[MAX_PATH_BYTES] ) const noexcept;
	bool formatVfsPath( const SIRScriptCacheKey& key, char szVfsPath[MAX_PATH_BYTES] ) const noexcept;
	SIRScriptResult readHeader( const SIRScriptOptimizationRequest& request, uint8_t szHeader[HEADER_BYTES], uint64_t *pRecipeBytes ) const noexcept;
	static void encodeHeader(
		const SIRScriptOptimizationRequest& request,
		uint64_t nRecipeBytes,
		const uint8_t szInputDigest[32],
		uint8_t szHeader[HEADER_BYTES]
	) noexcept;
	static bool validHeader(
		const SIRScriptOptimizationRequest& request,
		const uint8_t szHeader[HEADER_BYTES],
		uint64_t nMaximumRecipeBytes,
		uint64_t *pRecipeBytes
	) noexcept;

	char m_szRoot[MAX_PATH_BYTES];
	char m_szVfsRoot[MAX_PATH_BYTES];
	uint64_t m_nMaximumInputBytes;
	uint64_t m_nMaximumRecipeBytes;
	const SIRThreadId m_OwnerThread;
};

#endif // __SIR_SCRIPT_OPTIMIZER_INPUT_STORE_H__
