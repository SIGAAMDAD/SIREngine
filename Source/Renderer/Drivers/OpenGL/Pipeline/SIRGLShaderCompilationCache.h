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

#ifndef __SIR_GL_SHADER_COMPILATION_CACHE_H__
#define __SIR_GL_SHADER_COMPILATION_CACHE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRGLShared.h"
#include <Core/Containers/Associative/Hashed/SIRHashMap.h>
#include <Core/Containers/Views/SIRSpan.h>

class SIRGLShaderCompilationCache
{
public:
	SIRGLShaderCompilationCache( void ) noexcept;
	SIRGLShaderCompilationCache( const SIRGLShaderCompilationCache& ) noexcept = delete;
	SIRGLShaderCompilationCache( SIRGLShaderCompilationCache&& ) noexcept = delete;
	~SIRGLShaderCompilationCache() noexcept = default;

	SIRGLShaderCompilationCache& operator=( const SIRGLShaderCompilationCache& ) noexcept = delete;
	SIRGLShaderCompilationCache& operator=( SIRGLShaderCompilationCache&& ) noexcept = delete;

	/**
	 * @brief
	 */
	GLuint getCompileShader( uint64_t hShaderKey ) noexcept;

private:
	GLuint compileShaderFromSource( uint64_t hShaderKey );

	SIRHashMap<uint64_t, SIRSpan<const uint8_t>> m_CompileCache;
};

#endif // __SIR_GL_SHADER_COMPILATION_CACHE_H__
