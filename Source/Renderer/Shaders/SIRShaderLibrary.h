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

#ifndef __SIR_SHADER_LIBRARY_H__
#define __SIR_SHADER_LIBRARY_H__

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
#include <slang.h>
#include <slang-com-ptr.h>

class SIRShaderLibrary final
{
public:
	static Slang::ComPtr<slang::IGlobalSession> g_pGlobalSession;

public:
	explicit SIRShaderLibrary( void ) noexcept;
	~SIRShaderLibrary() noexcept;

	bool isShaderCached( const SIRString& shaderKey ) const noexcept;

	bool loadShader( const SIRString& shaderName ) noexcept;

	bool importBlob( const SIR );

	//#if SIR_EDITOR
	bool compileShaders( void ) noexcept;
	//#endif

private:
	Slang::ComPtr<slang::ISession> m_pSession;

	SIRHashMap<SIRString, SIRRenderShader> m_Shaders;
	SIRBitVector m_LoadedFeatures;
};

#endif // __SIR_SHADER_LIBRARY_H__
