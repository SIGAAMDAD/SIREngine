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

#ifndef __SIR_D3D9_DEVICE_H__
#define __SIR_D3D9_DEVICE_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRD3D9Shared.h"
#include <Renderer/RHI/SIRRenderDevice.h>

class SIRD3D9Device final : public SIRRenderDevice
{
public:
	SIR_NODISCARD constexpr const SIRRenderBackend getBackend( void ) const noexcept override;

	SIRResourcePtr<SIRRenderSharedBuffer> createSharedBuffer( const SIRRenderBufferDesc& rDesc ) noexcept override;
	SIRResourcePtr<SIRRenderDeviceBuffer> createDeviceBuffer( const SIRRenderBufferDesc& rDesc ) noexcept override;
	SIRResourcePtr<SIRRenderUploadBuffer> createUploadBuffer( const SIRRenderBufferDesc& rDesc ) noexcept override;
	SIRResourcePtr<SIRRenderReadbackBuffer> createReadbackBuffer( const SIRRenderBufferDesc& rDesc ) noexcept override;
	SIRResourcePtr<SIRRenderShader> createShader( const SIRRenderShaderDesc& rDesc ) noexcept override;
	SIRResourcePtr<SIRRenderTexture> createTexture( const SIRRenderTextureDesc& rDesc ) noexcept override;
	SIRResourcePtr<SIRRenderRenderPass> createRenderPass( const SIRRenderRenderPassDesc& rDesc ) noexcept override;
	SIRResourcePtr<SIRRenderRenderPassAttachment> createRenderPassAttachment( const SIRRenderTexture& rDesc ) noexcept override;
	SIRResourcePtr<SIRRenderPipeline> createPipeline( const SIRRenderPipelineDesc& rDesc ) noexcept override;
	SIRResourcePtr<SIRRenderSampler> createSampler( const SIRRenderSamplerDesc& rDesc ) noexcept override;
	SIRResourcePtr<SIRRenderSynchronization> createSyncObject( void ) noexcept override;
	SIRResourcePtr<SIRRenderCommandBuffer> createCommandBuffer( void ) noexcept override;

#include "SIRD3D9DeviceProcMethods.inl"

private:
	Microsoft::WRL::ComPtr<IDirect3DDevice9> m_pDevice;
};

SIR_FORCEINLINE constexpr const SIRRenderBackend SIRD3D9Device::getBackend( void ) const noexcept
{
	return SIRRenderBackend::D3D9;
}

#endif // __SIR_D3D9_DEVICE_H__
