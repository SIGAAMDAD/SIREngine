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

#ifndef __SIR_FIXED_FUNCTION_RENDER_DEVICE_H__
#define __SIR_FIXED_FUNCTION_RENDER_DEVICE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderFixedFunctionCommands.h"

// Independent fixed-function device contract; native platform/device creation is backend-owned.
class SIRFixedFunctionRenderDevice
{
public:
	SIRFixedFunctionRenderDevice( const SIRFixedFunctionRenderDevice& rOther ) = delete;
	SIRFixedFunctionRenderDevice& operator=( const SIRFixedFunctionRenderDevice& rOther ) = delete;
	virtual ~SIRFixedFunctionRenderDevice() noexcept = default;
	virtual SIRRenderBackend getBackend( void ) const noexcept = 0;
	virtual SIRRenderVersion getVersion( void ) const noexcept = 0;
	virtual SIRRenderFixedLimits getLimits( void ) const noexcept = 0;
	virtual SIRRenderFixedDrawableInfo getDrawableInfo( void ) const noexcept = 0;
	virtual bool supports( SIRRenderFixedFeature eFeature ) const noexcept = 0;
	virtual SIRRenderFixedFunctionCommands& getImmediateContext( void ) noexcept = 0;
	virtual SIRRenderResult queryVertexLayoutSupport( const SIRRenderFixedVertexLayout& rLayout ) const noexcept = 0;
	virtual SIRRenderResult queryBufferSupport( const SIRRenderFixedBufferDesc& rDesc ) const noexcept = 0;
	virtual SIRRenderResult queryTextureSupport( const SIRRenderFixedTextureDesc& rDesc ) const noexcept = 0;
	virtual SIRRenderResult createStorageBuffer(
		const SIRRenderFixedBufferDesc& rDesc,
		SIRSpan<const uint8_t> initialData,
		SIRResourcePtr<SIRRenderFixedStorageBuffer>& pOut
	) noexcept = 0;
	virtual SIRRenderResult updateStorageBuffer(
		const SIRResourceWritePtr<SIRRenderFixedStorageBuffer>& pBuffer,
		const SIRRenderFixedBufferUpdate& rUpdate
	) noexcept = 0;
	virtual SIRRenderResult createTexture(
		const SIRRenderFixedTextureDesc& rDesc,
		SIRSpan<const SIRRenderFixedTextureUpload> initialData,
		SIRResourcePtr<SIRRenderFixedTexture>& pOut
	) noexcept = 0;
	virtual SIRRenderResult updateTexture(
		const SIRResourceWritePtr<SIRRenderFixedTexture>& pTexture,
		const SIRRenderFixedTextureUpload& rUpload
	) noexcept = 0;
	virtual SIRRenderResult createRenderTarget(
		const SIRResourcePtr<SIRRenderFixedTexture>& pColor,
		const SIRRenderFixedTargetDesc& rDesc,
		SIRResourcePtr<SIRRenderFixedTarget>& pOut
	) noexcept = 0;
	virtual SIRRenderResult createOcclusionQuery( SIRResourcePtr<SIRRenderFixedQuery>& pOut ) noexcept = 0;

protected:
	SIRFixedFunctionRenderDevice() noexcept = default;
};

#endif // __SIR_FIXED_FUNCTION_RENDER_DEVICE_H__
