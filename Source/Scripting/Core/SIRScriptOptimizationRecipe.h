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

#ifndef __SIR_SCRIPT_OPTIMIZATION_RECIPE_H__
#define __SIR_SCRIPT_OPTIMIZATION_RECIPE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Core/SIRScriptOptimizationProtocol.h>

// All four digests are canonical 32-byte SHA-256 values selected by the
// frontend: complete dependency closure, frontend/tool version, native
// optimizer/tool version, and all code generation options/target features.
struct SIRScriptOptimizerRecipeIngredients
{
	uint8_t szDependencies[32];
	uint8_t szFrontend[32];
	uint8_t szOptimizer[32];
	uint8_t szOptions[32];
};

struct SIRScriptOptimizerRecipe
{
	uint8_t szBytes[248];
	SIRScriptCacheKey key;
};

class SIRScriptOptimizationRecipe
{
public:
	static constexpr uint32_t RECIPE_BYTES = 248;

	static SIRScriptResult build(
		const SIRScriptOptimizationRequest& request,
		const SIRScriptOptimizerRecipeIngredients& ingredients,
		const void *pInput,
		SIRScriptOptimizerRecipe *pRecipe
	) noexcept;
	static SIRScriptResult verify( const SIRScriptOptimizationRequest& request, const void *pInput, const void *pRecipe, uint64_t nRecipeBytes ) noexcept;

protected:
	// Only canonical bytes participate in the recipe digest; never pointers.

private:
	static bool validRequest( const SIRScriptOptimizationRequest& request ) noexcept;
};

#endif // __SIR_SCRIPT_OPTIMIZATION_RECIPE_H__
