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

#ifndef __SIRENGINE_SIRSHADERTARGETS_H__
#define __SIRENGINE_SIRSHADERTARGETS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Tools/ShaderCooker/Frontend/SIRShaderFrontend.h>

// Target identity includes the genuine offline compiler API. GL requires
// a separately qualified cross-compiler and cannot silently receive Dxbc.
enum class SIRShaderCompiler : uint32_t {
	Dxc = 1,
	Fxc = 2,
	Slang = 3
};

struct SIRShaderCookTarget
{
	sirGraphicsPipelineModel_t eModel;
	sirGraphicsShaderFormat_t eFormat;
	SIRShaderCompiler eCompiler;
	std::string sProfile;
	bool bSpirv;
};
SIRShaderCookResult sirShaderCookResolveTargetInfo( sirGraphicsBackend_t eBackend, uint32_t nStage,
                                                      SIRShaderCookTarget *pTarget ) noexcept;
SIRShaderCookResult sirShaderCookResolveTarget( sirGraphicsBackend_t eBackend, uint32_t nStage, std::string *pProfile, bool *pSpirv );

#endif // __SIRENGINE_SIRSHADERTARGETS_H__
