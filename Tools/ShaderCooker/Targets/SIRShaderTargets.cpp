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

#include <Tools/ShaderCooker/Targets/SIRShaderTargets.h>

SIRShaderCookResult sirShaderCookResolveTargetInfo( sirGraphicsBackend_t eBackend, uint32_t nStage,
                                                      SIRShaderCookTarget *pTarget ) noexcept
{
	if ( pTarget == nullptr ) {
		return SIRShaderCookResult::InvalidArgument;
	}
	*pTarget = {};
	const char *pszPrefix = nullptr;
	switch ( nStage ) {
	case SIR_GRAPHICS_STAGE_VERTEX:
		pszPrefix = "vs";
		break;
	case SIR_GRAPHICS_STAGE_FRAGMENT:
		pszPrefix = "ps";
		break;
	case SIR_GRAPHICS_STAGE_COMPUTE:
		pszPrefix = "cs";
		break;
	case SIR_GRAPHICS_STAGE_GEOMETRY:
		pszPrefix = "gs";
		break;
	case SIR_GRAPHICS_STAGE_TESS_CONTROL:
		pszPrefix = "hs";
		break;
	case SIR_GRAPHICS_STAGE_TESS_EVALUATION:
		pszPrefix = "ds";
		break;
	case SIR_GRAPHICS_STAGE_MESH:
		pszPrefix = "ms";
		break;
	case SIR_GRAPHICS_STAGE_TASK:
		pszPrefix = "as";
		break;
	default:
		return SIRShaderCookResult::InvalidArgument;
	}
	const char *pszVersion = nullptr;
	switch ( eBackend ) {
	case SIR_GRAPHICS_BACKEND_OPENGL:
		if ( nStage != SIR_GRAPHICS_STAGE_VERTEX && nStage != SIR_GRAPHICS_STAGE_FRAGMENT ) return SIRShaderCookResult::Unsupported;
		pTarget->eModel = SIR_GRAPHICS_PIPELINE_MODEL_PROGRAMMABLE;
		pTarget->eCompiler = SIRShaderCompiler::Slang;
		pTarget->eFormat = SIR_GRAPHICS_SHADER_GLSL;
		pTarget->bSpirv = false;
		pTarget->sProfile = "glsl_330";
		return SIRShaderCookResult::Ok;
	case SIR_GRAPHICS_BACKEND_VULKAN:
	case SIR_GRAPHICS_BACKEND_D3D12:
		pszVersion = "6_6";
		pTarget->eModel = SIR_GRAPHICS_PIPELINE_MODEL_MODERN;
		pTarget->eCompiler = eBackend == SIR_GRAPHICS_BACKEND_VULKAN ? SIRShaderCompiler::Slang : SIRShaderCompiler::Dxc;
		pTarget->eFormat = eBackend == SIR_GRAPHICS_BACKEND_VULKAN ? SIR_GRAPHICS_SHADER_SPIRV : SIR_GRAPHICS_SHADER_DXIL;
		pTarget->bSpirv = eBackend == SIR_GRAPHICS_BACKEND_VULKAN;
		break;
	case SIR_GRAPHICS_BACKEND_D3D11:
		if ( nStage == SIR_GRAPHICS_STAGE_MESH || nStage == SIR_GRAPHICS_STAGE_TASK ) {
			return SIRShaderCookResult::Unsupported;
		}
		pszVersion = "5_0";
		pTarget->eModel = SIR_GRAPHICS_PIPELINE_MODEL_PROGRAMMABLE;
		pTarget->eCompiler = SIRShaderCompiler::Fxc;
		pTarget->eFormat = SIR_GRAPHICS_SHADER_DXBC;
		break;
	case SIR_GRAPHICS_BACKEND_D3D10:
		if ( nStage != SIR_GRAPHICS_STAGE_VERTEX && nStage != SIR_GRAPHICS_STAGE_FRAGMENT && nStage != SIR_GRAPHICS_STAGE_GEOMETRY ) {
			return SIRShaderCookResult::Unsupported;
		}
		pszVersion = "4_0";
		pTarget->eModel = SIR_GRAPHICS_PIPELINE_MODEL_PROGRAMMABLE;
		pTarget->eCompiler = SIRShaderCompiler::Fxc;
		pTarget->eFormat = SIR_GRAPHICS_SHADER_DXBC;
		break;
	case SIR_GRAPHICS_BACKEND_D3D9:
		if ( nStage != SIR_GRAPHICS_STAGE_VERTEX && nStage != SIR_GRAPHICS_STAGE_FRAGMENT ) {
			return SIRShaderCookResult::Unsupported;
		}
		pszVersion = "3_0";
		pTarget->eModel = SIR_GRAPHICS_PIPELINE_MODEL_PROGRAMMABLE;
		pTarget->eCompiler = SIRShaderCompiler::Fxc;
		pTarget->eFormat = SIR_GRAPHICS_SHADER_D3D_LEGACY_TOKENS;
		break;
	case SIR_GRAPHICS_BACKEND_D3D8:
		if ( nStage != SIR_GRAPHICS_STAGE_VERTEX && nStage != SIR_GRAPHICS_STAGE_FRAGMENT ) {
			return SIRShaderCookResult::Unsupported;
		}
		pszVersion = "1_1";
		pTarget->eModel = SIR_GRAPHICS_PIPELINE_MODEL_PROGRAMMABLE;
		pTarget->eCompiler = SIRShaderCompiler::Fxc;
		pTarget->eFormat = SIR_GRAPHICS_SHADER_D3D_LEGACY_TOKENS;
		break;
	default:
		// GL HLSL->Glsl and ARB assembly need a qualified cross-compiler;
		// D3d7 uses the separate shaderless fixed-function recipe cooker.
		return SIRShaderCookResult::Unsupported;
	}
	pTarget->sProfile = std::string( pszPrefix ) + "_" + pszVersion;
	return SIRShaderCookResult::Ok;
}

SIRShaderCookResult sirShaderCookResolveTarget( sirGraphicsBackend_t eBackend, uint32_t nStage, std::string *pProfile, bool *pSpirv )
{
	if ( pProfile == nullptr || pSpirv == nullptr ) {
		return SIRShaderCookResult::InvalidArgument;
	}
	pProfile->clear();
	*pSpirv = false;
	SIRShaderCookTarget target = {};
	const SIRShaderCookResult eResult = sirShaderCookResolveTargetInfo( eBackend, nStage, &target );
	if ( eResult == SIRShaderCookResult::Ok ) {
		*pProfile = target.sProfile;
		*pSpirv = target.bSpirv;
	}
	return eResult;
}
