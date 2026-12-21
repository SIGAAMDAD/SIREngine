/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_CACHED_SHADER_H__
#define __SIR_CACHED_SHADER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Resources/SIRResourcePtr.h>
#include <Renderer/RHI/SIRRenderShader.h>
#include <slang.h>
#include <slang-com-ptr.h>

/**
 * @brief The runtime representation of a compiled shader.
 */
class SIRCachedShader final
{
public:
	explicit SIRCachedShader( const Slang::ComPtr<slang::IModule>& pModule ) noexcept;
	SIRCachedShader( const SIRCachedShader& ) noexcept = default;
	SIRCachedShader( SIRCachedShader&& ) noexcept = default;
	~SIRCachedShader() noexcept = default;

	const SIRResourcePtr<SIRRenderShader>& getHardware( void ) const noexcept;
	const Slang::ComPtr<slang::IModule> getModule( void ) const noexcept;

	constexpr const uint64_t getVariantKey( void ) const noexcept;

private:
	uint64_t m_nShaderVariantKey;

	SIRResourcePtr<SIRRenderShader> m_pShader;
	Slang::ComPtr<slang::IModule> m_pModule;
};

#endif // __SIR_CACHED_SHADER_H__
