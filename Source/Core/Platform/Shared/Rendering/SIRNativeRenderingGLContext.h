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

#ifndef __SIR_NATIVERENDERINGGLCONTEXT_H__
#define __SIR_NATIVERENDERINGGLCONTEXT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Pointers/SIRSharedPtr.h>
#include "SIRNativeRenderingContext.h"
#include "Core/Platform/Shared/Window/SIRNativeWindowDriver.h"

enum class SIRGLProfile : uint8_t
{
	Core,
	Compatibility,
	Embedded,

	Default = Core,
};

// Desired context configuration (input to initialization)
struct SIRGLContextConfig
{
	uint32_t nVersionMajor = 4;
	uint32_t nVersionMinor = 6;

	int32_t nRedSize = 8;
	int32_t nGreenSize = 8;
	int32_t nBlueSize = 8;
	int32_t nAlphaSize = 8;

	int32_t nDepthSize = 24;
	int32_t nStencilSize = 8;

	bool bDebug = false;
	bool bForwardCompatible = false;
	bool bRobustAccess = false;
	bool bNoError = false;
	bool bDoubleBuffer = true;
	bool bSRGBCapable = false;
};

// Actual context capabilities (detected after creation)
struct SIRGLContextCaps
{
	uint32_t nVersionMajor = 0;
	uint32_t nVersionMinor = 0;

	int32_t nRedSize = 0;
	int32_t nGreenSize = 0;
	int32_t nBlueSize = 0;
	int32_t nAlphaSize = 0;

	int32_t nDepthSize = 0;
	int32_t nStencilSize = 0;

	bool bDebug = false;
	bool bForwardCompatible = false;
	bool bRobustAccess = false;
	bool bNoError = false;
	bool bDoubleBuffer = false;
	bool bSRGBCapable = false;

	// Extension support
	bool bKHRDebug = false;
	bool bARBRobustness = false;
	bool bKHRRobustness = false;
	bool bARBTextureStorage = false;
	bool bARBVertexArrayObject = false;
	bool bKHRContextFlushControl = false;

	// Profile info
	SIRGLProfile eProfile = SIRGLProfile::Core;
	bool bIsCoreProfile = false;
	bool bIsCompatibilityProfile = false;
	bool bIsESProfile = false;

	// Vendor/renderer strings
	const char *pszVendor = nullptr;
	const char *pszRenderer = nullptr;
	const char *pszVersion = nullptr;
	const char *pszShadingLanguageVersion = nullptr;
};

typedef void ( *glProc_t )( const char *pszProcName );

// Legacy struct for backward compatibility - maps to config
struct SIRGLContext
{
	uint32_t nVersionMajor;
	uint32_t nVersionMinor;

	int32_t nRedSize;
	int32_t nGreenSize;
	int32_t nBlueSize;
	int32_t nAlphaSize;

	int32_t nDepthSize;
	int32_t nStencilSize;

	bool bDebug : 1;
	bool bForwardCompatibile : 1;
	bool bRobustAccess : 1;
	bool bNoError : 1;
	bool bDoubleBuffer : 1;

	SIR_FORCEINLINE operator SIRGLContextConfig() const noexcept
	{
		SIRGLContextConfig config;
		config.nVersionMajor = nVersionMajor;
		config.nVersionMinor = nVersionMinor;
		config.nRedSize = nRedSize;
		config.nGreenSize = nGreenSize;
		config.nBlueSize = nBlueSize;
		config.nAlphaSize = nAlphaSize;
		config.nDepthSize = nDepthSize;
		config.nStencilSize = nStencilSize;
		config.bDebug = bDebug;
		config.bForwardCompatible = bForwardCompatibile;
		config.bRobustAccess = bRobustAccess;
		config.bNoError = bNoError;
		config.bDoubleBuffer = bDoubleBuffer;
		return config;
	}
};

class SIRNativeRenderingGLContext : public virtual SIRNativeRenderingContext
{
public:
	~SIRNativeRenderingGLContext() noexcept = default;

	// Initialize with desired config; backend performs feature detection
	[[nodiscard]] virtual bool initializeContext( const SIRGLContextConfig& config ) noexcept = 0;

	// Query detected capabilities
	[[nodiscard]] virtual const SIRGLContextCaps& getCaps( void ) const noexcept = 0;
	[[nodiscard]] virtual bool hasExtension( const char *pszName ) const noexcept = 0;
	[[nodiscard]] virtual bool hasProfile( SIRGLProfile profile ) const noexcept = 0;

	// Standard GL context operations
	virtual bool makeCurrent( void ) noexcept = 0;
	virtual bool releaseCurrent( void ) noexcept = 0;
	virtual bool swapBuffers( void ) noexcept = 0;
	virtual bool isCurrent( void ) const noexcept = 0;

	virtual glProc_t getProcFunc( void ) noexcept = 0;

	// Legacy getter for backward compatibility
	[[nodiscard]] virtual const SIRGLContext& getLegacyContext( void ) const noexcept = 0;

protected:
	SIRNativeRenderingGLContext( void ) noexcept = default;
};

#endif // __SIR_NATIVERENDERINGGLCONTEXT_H__
