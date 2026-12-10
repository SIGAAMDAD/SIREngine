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

#ifndef __SIR_SIRRENDERSHADERPROGRAM_H__
#define __SIR_SIRRENDERSHADERPROGRAM_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderShaderProgramTypes.h"
#include "SIRRenderShader.h"
#include "../Resources/SIRRenderVertexArray.h"

class SIRRenderShaderProgram : public SIRRenderResource
{
public:
	static SIRRenderResult validateDescription( const SIRRenderShaderProgramDesc& rDesc ) noexcept;
	const SIRRenderConstantBlockDesc *findConstantBlock( uint32_t nSlot ) const noexcept;
	const SIRRenderShaderTextureBinding *findTextureBinding( uint32_t nSlot, SIRRenderShaderStage eStage ) const noexcept;
	const SIRRenderShaderBufferBinding *findBufferBinding( uint32_t nSlot, SIRRenderShaderStage eStage ) const noexcept;
	SIRRenderResult validateConstants( uint32_t nSlot, uint32_t nFirstVector, SIRSpan<const float> values ) const noexcept;
	// The backend resolves the stored shader identities under graph access, in stored order.
	SIRRenderResult validateStages( SIRSpan<const SIRRenderShader *const> shaders ) const noexcept;

	const SIRResourcePtr<SIRRenderVertexArray>& getVertexArray( void ) const noexcept
	{
		return m_pVertexArray;
	}

	SIRSpan<const SIRResourcePtr<SIRRenderShader>> getShaders( void ) const noexcept
	{
		return { m_Shaders.data(), m_Shaders.size() };
	}

	SIRSpan<const SIRRenderConstantBlockDesc> getConstantBlocks( void ) const noexcept
	{
		return { m_Constants.data(), m_Constants.size() };
	}

	SIRSpan<const SIRRenderShaderConstantBinding> getConstantBindings( void ) const noexcept
	{
		return { m_ConstantBindings.data(), m_ConstantBindings.size() };
	}

	SIRSpan<const SIRRenderShaderTextureBinding> getTextureBindings( void ) const noexcept
	{
		return { m_TextureBindings.data(), m_TextureBindings.size() };
	}

	SIRSpan<const SIRRenderShaderBufferBinding> getBufferBindings( void ) const noexcept
	{
		return { m_BufferBindings.data(), m_BufferBindings.size() };
	}

protected:
	// pArray is empty for input-free programs; otherwise immutable layout identity is retained.
	SIRRenderShaderProgram(
		const SIRSharedPtr<SIRRenderDevice>& pDevice,
		const SIRRenderShaderProgramDesc& rDesc,
		const SIRResourcePtr<SIRRenderVertexArray>& pArray
	) noexcept;

private:
	const SIRResourcePtr<SIRRenderVertexArray> m_pVertexArray;
	SIRVector<SIRResourcePtr<SIRRenderShader>> m_Shaders;
	SIRVector<SIRRenderConstantBlockDesc> m_Constants;
	SIRVector<SIRRenderShaderConstantBinding> m_ConstantBindings;
	SIRVector<SIRRenderShaderTextureBinding> m_TextureBindings;
	SIRVector<SIRRenderShaderBufferBinding> m_BufferBindings;
};

#endif // __SIR_SIRRENDERSHADERPROGRAM_H__
