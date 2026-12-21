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

#ifndef __SIR_RENDER_SHADER_LIBRARY_H__
#define __SIR_RENDER_SHADER_LIBRARY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Associative/Hashed/SIRHashMap.h>
#include <Core/Containers/Bitwise/SIRBitVector.h>
#include <Core/Containers/Bitwise/SIRFixedBitset.h>
#include <Core/Strings/SIRString.h>
#include <Renderer/RHI/SIRRenderShader.h>
#include <Core/Strings/Interning/SIRStringPool.h>
#include <Core/Hashing/NonCryptographic/SIRXXHash.h>
#include <slang.h>
#include <slang-com-ptr.h>
#include "SIRCachedShader.h"
#include "SIRRenderShaderTypes.h"

/**
 * @brief
 */
class SIRRenderShaderLibrary final
{
public:
	static Slang::ComPtr<slang::IGlobalSession> g_pGlobalSession;

public:
	explicit SIRRenderShaderLibrary( void ) noexcept;
	SIRRenderShaderLibrary( const SIRRenderShaderLibrary& ) noexcept = delete;
	SIRRenderShaderLibrary( SIRRenderShaderLibrary&& ) noexcept = delete;
	~SIRRenderShaderLibrary() noexcept;

	bool isShaderCached( const SIRString& shaderKey ) const noexcept;
	bool loadShader( const SIRString& shaderKey ) noexcept;

#if SIR_EDITOR
	bool compileShaders( void ) noexcept;
#endif

private:
	bool permutationExists();
	uint64_t buildShaderVariantHash( const SIRRenderShaderMaterialConfiguration& rConfiguration ) const noexcept;

	SIRHashMap<uint64_t, SIRCachedShader> m_Shaders;

	// The currently loaded shader variants
	SIRRenderShaderMaterialCapability m_LoadedFeatures;

	SIRXXHash64Runtime m_ShaderCapabilityHash;

	Slang::ComPtr<slang::ISession> m_pSession;
};

#endif // __SIR_RENDER_SHADER_LIBRARY_H__
