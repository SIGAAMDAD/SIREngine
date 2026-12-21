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

#ifndef __SIR_D3D11_COMMAND_BUFFER_H__
#define __SIR_D3D11_COMMAND_BUFFER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Renderer/RHI/SIRRenderCommandBuffer.h>

/**
 * @brief
 */
class SIRD3D11CommandBuffer final : public SIRRenderCommandBuffer
{
public:
	explicit SIRD3D11CommandBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept;
	SIRD3D11CommandBuffer( const SIRD3D11CommandBuffer& ) noexcept = delete;
	SIRD3D11CommandBuffer( SIRD3D11CommandBuffer&& ) noexcept = delete;
	~SIRD3D11CommandBuffer() noexcept override = default;

	SIRD3D11CommandBuffer& operator=( const SIRD3D11CommandBuffer& ) noexcept = delete;
	SIRD3D11CommandBuffer& operator=( SIRD3D11CommandBuffer&& ) noexcept = delete;

	void bindBuffer( const SIRResourcePtr<SIRRenderBuffer>& pBuffer ) noexcept override;
	void flushBuffer( const SIRResourcePtr<SIRRenderBuffer>& pBuffer ) noexcept override;
	void bindPipeline( const SIRResourcePtr<SIRRenderPipeline>& pPipeline ) noexcept override;
	void beginRenderPass( const SIRResourcePtr<SIRRenderRenderPass>& pRenderPass ) noexcept override;
	void finishRenderPass( void ) noexcept override;
	void drawIndexed(
		uint32_t nIndexPerInstanceCount,
		uint32_t nInstanceCount,
		uint32_t nFirstIndex,
		int32_t nBaseVertex,
		uint32_t nFirstInstance
	) noexcept override;
	void drawIndirect( const SIRRenderDrawIndirectCommandArgs& rCommands ) noexcept override;
	void setDynamicState( const SIRRenderPipelineDynamicState& rState ) noexcept override;
	void clearBuffers( const SIRRenderBufferMask eMask ) noexcept override;
	void finish( void ) noexcept override;
	void flush( void ) noexcept override;
};

#endif // __SIR_D3D11_COMMAND_BUFFER_H__
