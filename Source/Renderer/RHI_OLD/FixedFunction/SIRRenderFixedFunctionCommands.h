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

#ifndef __SIR_RENDER_FIXED_FUNCTION_COMMANDS_H__
#define __SIR_RENDER_FIXED_FUNCTION_COMMANDS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderFixedFunctionResources.h"

// One immediate context per native drawable/device. All calls are serialized by its owner.
class SIRRenderFixedFunctionCommands
{
public:
	SIRRenderFixedFunctionCommands( const SIRRenderFixedFunctionCommands& rOther ) = delete;
	SIRRenderFixedFunctionCommands& operator=( const SIRRenderFixedFunctionCommands& rOther ) = delete;
	virtual ~SIRRenderFixedFunctionCommands() noexcept = default;

	virtual SIRRenderResult bindDefaultTarget( void ) noexcept = 0;
	virtual SIRRenderResult bindRenderTarget( const SIRResourceReadPtr<SIRRenderFixedTarget>& pTarget ) noexcept = 0;
	virtual SIRRenderResult beginScene( void ) noexcept = 0;
	virtual SIRRenderResult endScene( void ) noexcept = 0;
	virtual SIRRenderResult present( void ) noexcept = 0;
	virtual SIRRenderResult resetState( void ) noexcept = 0;
	virtual SIRRenderResult resizeBackBuffer( uint32_t nWidth, uint32_t nHeight ) noexcept = 0;
	virtual SIRRenderResult setViewport( const SIRRenderFixedViewport& rViewport ) noexcept = 0;
	virtual SIRRenderResult setScissor( bool bEnabled, const SIRRenderFixedRect& rRect ) noexcept = 0;
	virtual SIRRenderResult clear( const SIRRenderFixedClear& rClear ) noexcept = 0;

	virtual SIRRenderResult setTransforms( const SIRRenderFixedTransforms& rTransforms ) noexcept = 0;
	virtual SIRRenderResult setLighting( const SIRRenderFixedLightingState& rState ) noexcept = 0;
	virtual SIRRenderResult setMaterial( const SIRRenderFixedMaterial& rMaterial ) noexcept = 0;
	virtual SIRRenderResult setLight( uint32_t nSlot, const SIRRenderFixedLight& rLight ) noexcept = 0;
	virtual SIRRenderResult enableLight( uint32_t nSlot, bool bEnabled ) noexcept = 0;
	virtual SIRRenderResult setFog( const SIRRenderFixedFog& rFog ) noexcept = 0;
	virtual SIRRenderResult setClipPlane( uint32_t nSlot, bool bEnabled, const SIRRenderFixedClipPlane& rPlane ) noexcept = 0;
	virtual SIRRenderResult setRasterizerState( const SIRRenderFixedRasterState& rState ) noexcept = 0;
	virtual SIRRenderResult setDepthStencilState( const SIRRenderFixedDepthStencilState& rState ) noexcept = 0;
	virtual SIRRenderResult setAlphaTest( const SIRRenderFixedAlphaTest& rState ) noexcept = 0;
	virtual SIRRenderResult setBlendState( const SIRRenderFixedBlendState& rState ) noexcept = 0;

	// Complete active stage state; no separate sampler resource.
	virtual SIRRenderResult setTextureFactor( uint32_t nRGBA ) noexcept = 0;
	virtual SIRRenderResult setTextureStage(
		uint32_t nStage,
		const SIRResourceReadPtr<SIRRenderFixedTexture>& pTexture,
		const SIRRenderFixedSampler& rSampler,
		const SIRRenderFixedTextureStage& rStage
	) noexcept = 0;
	virtual SIRRenderResult setTextureTransform( uint32_t nStage, const SIRRenderFixedTextureTransform& rTransform ) noexcept = 0;
	virtual SIRRenderResult disableTextureStages( uint32_t nFirstStage ) noexcept = 0;
	// Check the selected layout against current native state; D3D7/8/9 must validate single-pass realization.
	virtual SIRRenderResult validateDrawState( const SIRRenderFixedVertexLayout& rLayout ) noexcept = 0;

	// Native application-memory drawing. Spans are consumed by return, never retained.
	virtual SIRRenderResult draw( const SIRRenderFixedClientVertices& rVertices, const SIRRenderFixedDraw& rDraw ) noexcept = 0;
	virtual SIRRenderResult drawIndexed(
		const SIRRenderFixedClientVertices& rVertices,
		const SIRRenderFixedClientIndices& rIndices,
		const SIRRenderFixedIndexedDraw& rDraw
	) noexcept = 0;
	// Optional native storage-buffer drawing. No auto-upload, CPU shadow or index conversion.
	virtual SIRRenderResult drawBuffered( const SIRResourceReadPtr<SIRRenderFixedStorageBuffer>& pVertices, const SIRRenderFixedDraw& rDraw ) noexcept = 0;
	virtual SIRRenderResult drawBufferedIndexed(
		const SIRResourceReadPtr<SIRRenderFixedStorageBuffer>& pVertices,
		const SIRResourceReadPtr<SIRRenderFixedStorageBuffer>& pIndices,
		const SIRRenderFixedIndexedDraw& rDraw
	) noexcept = 0;
	virtual SIRRenderResult drawBufferedIndexedClient(
		const SIRResourceReadPtr<SIRRenderFixedStorageBuffer>& pVertices,
		const SIRRenderFixedClientIndices& rIndices,
		const SIRRenderFixedIndexedDraw& rDraw
	) noexcept = 0;

	virtual SIRRenderResult beginOcclusionQuery( const SIRResourceWritePtr<SIRRenderFixedQuery>& pQuery ) noexcept = 0;
	virtual SIRRenderResult endOcclusionQuery( const SIRResourceWritePtr<SIRRenderFixedQuery>& pQuery ) noexcept = 0;
	// Success writes completed sample count; Busy does not write rSamples or block.
	virtual SIRRenderResult tryGetOcclusionResult( const SIRResourceReadPtr<SIRRenderFixedQuery>& pQuery, uint64_t& rSamples ) noexcept = 0;

protected:
	SIRRenderFixedFunctionCommands() noexcept = default;
};

#endif // __SIR_RENDER_FIXED_FUNCTION_COMMANDS_H__
