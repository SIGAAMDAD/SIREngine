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

#ifndef __SIR_RENDER_SHADER_H__
#define __SIR_RENDER_SHADER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Resources/SIRRenderResource.h"
#include "../Types/SIRRenderPipelineTypes.h"
#include <Core/Containers/Sequences/SIRVector.h>

class SIRRenderShader : public SIRRenderResource
{
public:
	static SIRRenderResult validateCode( const SIRRenderShaderCode& rCode ) noexcept;
	bool matchesArtifact( const SIRRenderShaderCode& rCode ) const noexcept;

	SIRRenderByteView getBytecode( void ) const noexcept
	{
		return m_Code.bytes;
	}

	SIRRenderByteView getBindingMetadata( void ) const noexcept
	{
		return m_Code.bindingMetadata;
	}

	const char *getEntryPoint( void ) const noexcept
	{
		return m_Code.szEntryPoint;
	}

	SIRRenderShaderStage getStage( void ) const noexcept
	{
		return m_Code.eStage;
	}

	SIRRenderShaderFormat getFormat( void ) const noexcept
	{
		return m_Code.eFormat;
	}

	SIRRenderVersion getTargetVersion( void ) const noexcept
	{
		return m_Code.targetVersion;
	}

	const SIRRenderShaderCode& getCode( void ) const noexcept
	{
		return m_Code;
	}

protected:
	// Retain shader bytes and cooked metadata for declaration-coupled D3D8 and PSO construction.
	SIRRenderShader( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderShaderCode& rCode ) noexcept;

private:
	SIRRenderShaderCode m_Code;
	SIRVector<uint8_t> m_Bytes;
	SIRVector<uint8_t> m_BindingMetadata;
};

#endif // __SIR_RENDER_SHADER_H__
