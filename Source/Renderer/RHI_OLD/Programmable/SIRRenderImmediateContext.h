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

#ifndef __SIR_RENDER_IMMEDIATE_CONTEXT_H__
#define __SIR_RENDER_IMMEDIATE_CONTEXT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderPipelineStates.h"
#include "../Common/SIRRenderSharedResources.h"
#include "../Common/SIRRenderTransferContext.h"

// One ordered, native immediate context. No command recording, PSO, descriptor sets or queues.
class SIRRenderImmediateContext : public SIRRenderTransferContext
{
public:
	SIRRenderImmediateContext( const SIRRenderImmediateContext& rOther ) = delete;
	SIRRenderImmediateContext& operator=( const SIRRenderImmediateContext& rOther ) = delete;
	virtual ~SIRRenderImmediateContext() noexcept = default;

	// Scope maps to D3D8/9 BeginScene/EndScene; logical scope on GL/D3D10/11.
	virtual SIRRenderResult beginScene( void ) noexcept = 0;
	virtual SIRRenderResult endScene( void ) noexcept = 0;
	virtual SIRRenderResult resetState( void ) noexcept = 0;
	virtual SIRRenderResult bindBackBuffer( void ) noexcept = 0;
	// Framebuffer binding requires transitive write access to output subresources.
	virtual SIRRenderResult bindFramebuffer( const SIRResourceReadPtr<SIRRenderFramebuffer>& pFramebuffer ) noexcept = 0;
	virtual SIRRenderResult clear( const SIRRenderClearDesc& rClear ) noexcept = 0;

	virtual SIRRenderResult bindShaderProgram( const SIRResourceReadPtr<SIRRenderShaderProgram>& pProgram ) noexcept = 0;
	virtual SIRRenderResult bindVertexArray( const SIRResourceReadPtr<SIRRenderVertexArray>& pArray ) noexcept = 0;
	virtual SIRRenderResult bindVertexBuffer( uint32_t nStream, const SIRResourceReadPtr<SIRRenderStorageBuffer>& pBuffer, uint64_t nOffsetBytes ) noexcept = 0;
	virtual SIRRenderResult bindVertexBuffer( uint32_t nStream, const SIRResourceReadPtr<SIRRenderVertexBuffer>& pBuffer, uint64_t nOffsetBytes ) noexcept = 0;
	virtual SIRRenderResult unbindVertexBuffer( uint32_t nStream ) noexcept = 0;
	virtual SIRRenderResult bindIndexBuffer( const SIRResourceReadPtr<SIRRenderIndexBuffer>& pBuffer ) noexcept = 0;
	virtual SIRRenderResult bindIndexBuffer(
		const SIRResourceReadPtr<SIRRenderStorageBuffer>& pBuffer,
		SIRRenderIndexType eType,
		uint64_t nOffsetBytes
	) noexcept = 0;
	virtual SIRRenderResult unbindIndexBuffer( void ) noexcept = 0;
	virtual SIRRenderResult bindRasterizerState( const SIRResourceReadPtr<SIRRenderRasterizerState>& pState ) noexcept = 0;
	virtual SIRRenderResult bindDepthStencilState( const SIRResourceReadPtr<SIRRenderDepthStencilStateObject>& pState ) noexcept = 0;
	virtual SIRRenderResult bindBlendState( const SIRResourceReadPtr<SIRRenderBlendStateObject>& pState ) noexcept = 0;

	virtual SIRRenderResult setTopology( SIRRenderPrimitiveTopology eTopology, uint32_t nPatchVertices = 0 ) noexcept = 0;
	virtual SIRRenderResult setViewport( const SIRRenderViewport& rViewport ) noexcept = 0;
	virtual SIRRenderResult setScissor( const SIRRenderRect& rScissor ) noexcept = 0;
	virtual SIRRenderResult setStencilReference( uint8_t nReference ) noexcept = 0;
	virtual SIRRenderResult setBlendConstant( const SIRRenderColorValue& rColor ) noexcept = 0;
	virtual SIRRenderResult setSampleMask( uint32_t nMask ) noexcept = 0;

	// Slots belong to the currently bound program. A program change invalidates all its logical bindings.
	virtual SIRRenderResult setConstants( uint32_t nSlot, SIRSpan<const float> values ) noexcept = 0;
	// Native typed/structured/raw views are capability-gated; no SSBO requirement on bare GL3.3.
	virtual SIRRenderResult bindReadOnlyBuffer( uint32_t nSlot, const SIRResourceReadPtr<SIRRenderStorageBufferView>& pView ) noexcept = 0;
	virtual SIRRenderResult bindWritableBuffer( uint32_t nSlot, const SIRResourceWritePtr<SIRRenderStorageBufferView>& pView ) noexcept = 0;
	virtual SIRRenderResult bindUniformBuffer( uint32_t nSlot, const SIRResourceReadPtr<SIRRenderStorageBuffer>& pBuffer ) noexcept = 0;
	virtual SIRRenderResult bindTexture( uint32_t nSlot, const SIRResourceReadPtr<SIRRenderTexture>& pTexture ) noexcept = 0;
	virtual SIRRenderResult unbindTexture( uint32_t nSlot ) noexcept = 0;
	virtual SIRRenderResult bindSampler( uint32_t nSlot, const SIRResourceReadPtr<SIRRenderSampler>& pSampler ) noexcept = 0;
	virtual SIRRenderResult unbindSampler( uint32_t nSlot ) noexcept = 0;

	// Reject unsupported first-instance/base-vertex/stream offsets; never alter observable shader IDs.
	virtual SIRRenderResult draw( const SIRRenderDrawArguments& rDraw ) noexcept = 0;
	virtual SIRRenderResult drawIndexed( const SIRRenderDrawIndexedArguments& rDraw ) noexcept = 0;

	virtual SIRRenderResult beginQuery( const SIRResourceWritePtr<SIRRenderQuery>& pQuery ) noexcept = 0;
	virtual SIRRenderResult endQuery( const SIRResourceWritePtr<SIRRenderQuery>& pQuery ) noexcept = 0;
	// Timestamp results are raw device ticks; no frequency/disjoint conversion is implied.
	virtual SIRRenderResult writeTimestamp( const SIRResourceWritePtr<SIRRenderQuery>& pQuery ) noexcept = 0;
	virtual SIRRenderResult getQueryResult( const SIRResourceReadPtr<SIRRenderQuery>& pQuery, uint64_t& nResult ) noexcept = 0;
	virtual SIRRenderResult waitIdle( void ) noexcept = 0;
	virtual SIRRenderResult present( void ) noexcept = 0;
	virtual SIRRenderResult resizeBackBuffer( uint32_t nWidth, uint32_t nHeight ) noexcept = 0;

protected:
	explicit SIRRenderImmediateContext( const SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept
		: SIRRenderTransferContext( pDevice )
	{
	}
};

#endif // __SIR_RENDER_IMMEDIATE_CONTEXT_H__
