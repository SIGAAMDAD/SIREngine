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

#ifndef __SIR_D3D11_DEVICE_H__
#define __SIR_D3D11_DEVICE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRD3D11Shared.h"
#include "SIRD3D11Traits.h"
#include <Renderer/Drivers/DXGI/SIRDXGIDevice.h>

class SIRD3D11Buffer;
class SIRD3D11Pipeline;
class SIRD3D11CommandBuffer;
class SIRD3D11PixelShader;
class SIRD3D11VertexShader;
class SIRD3D11HullShader;
class SIRD3D11Query;
class SIRD3D11RenderPass;
class SIRD3D11RenderPassAttachment;
class SIRD3D11ShaderConstantsCache;

template<typename TShader>
class SIRD3D11Shader;

struct SIRD3D11Capabilities
{
	bool bConcurrentResourceCreation : 1;
	bool bNativeCommandLists : 1;

	bool bGeometryShader : 1;
	bool bComputeShader : 1;
	bool bTesselationShader : 1;
	bool bDoublePrecisionShader : 1;
	bool bShaderModel5 : 1;

	bool bTypedBuffer : 1;
	bool bRawBuffer : 1;
	bool bStructuredBuffer : 1;
	bool bUnorderedAccessView : 1;
	bool bPixelShaderUAV : 1;
	bool bStreamOutput : 1;

	bool bInstancedDrawing : 1;
	bool bIndirectDrawing : 1;
	bool bIndirectDispatch : 1;

	bool bTextureArray : 1;
	bool bCubeMapArray : 1;
	bool bMultisampledTexture : 1;
	bool bBC4BC5Compression : 1;
	bool bBC6HBC7Compression : 1;
	bool bFullNonPowerOfTwoTextures : 1;
	bool bDepthTextureComparison : 1;
	bool bSimpleInstancing : 1;

	bool bConstantBufferOffsetting : 1;
	bool bConstantBufferPartialUpdate : 1;
	bool bMapNoOverwriteOnDynamicConstantBuffer : 1;
	bool bMapNoOverwriteOnDynamicBufferSRV : 1;
	bool bDiscardResource : 1;
	bool bNativeDiscardResource : 1;

	bool bMapOnDefaultBuffers : 1;
	bool bTiledResourcesTier1 : 1;
	bool bTiledResourcesTier2 : 1;
	bool bTiledResourcesTier3 : 1;

	bool bClearViewDepthFormats : 1;
};

// The driver owns one bounded, in-place native device (no heap allocation).
// Public headers contain no COM/DXGI/Windows SDK declarations.
class SIRD3D11Device final : public SIRDXGIDevice<SIRD3D11Traits>
{
public:
	SIRD3D11Device( const SIRSharedPtr<SIRResourceGraph>& pGraph, HWND hWindow ) noexcept;
	SIRD3D11Device( const SIRD3D11Device& ) noexcept = delete;
	SIRD3D11Device( SIRD3D11Device&& ) noexcept = delete;
	~SIRD3D11Device( void ) noexcept override;

	SIRD3D11Device& operator=( const SIRD3D11Device& ) noexcept = delete;
	SIRD3D11Device& operator=( SIRD3D11Device&& ) noexcept = delete;

	SIR_NODISCARD constexpr const SIRRenderBackend getBackend( void ) const noexcept override;

	SIR_NODISCARD constexpr Microsoft::WRL::ComPtr<ID3D11DeviceContext>& getContext( void ) noexcept;
	SIR_NODISCARD constexpr const Microsoft::WRL::ComPtr<ID3D11DeviceContext>& getContext( void ) const noexcept;

	SIR_NODISCARD SIRResourcePtr<SIRRenderSharedBuffer> createSharedBuffer( const SIRRenderBufferDesc& rDesc ) noexcept override;
	SIR_NODISCARD SIRResourcePtr<SIRRenderDeviceBuffer> createDeviceBuffer( const SIRRenderBufferDesc& rDesc ) noexcept override;
	SIR_NODISCARD SIRResourcePtr<SIRRenderUploadBuffer> createUploadBuffer( const SIRRenderBufferDesc& rDesc ) noexcept override;
	SIR_NODISCARD SIRResourcePtr<SIRRenderReadbackBuffer> createReadbackBuffer( const SIRRenderBufferDesc& rDesc ) noexcept override;
	SIR_NODISCARD SIRResourcePtr<SIRRenderShader> createShader( const SIRRenderShaderDesc& rDesc ) noexcept override;
	SIR_NODISCARD SIRResourcePtr<SIRRenderTexture> createTexture( const SIRRenderTextureDesc& rDesc ) noexcept override;
	SIR_NODISCARD SIRResourcePtr<SIRRenderRenderPass> createRenderPass( const SIRRenderRenderPassDesc& rDesc ) noexcept override;
	SIR_NODISCARD SIRResourcePtr<SIRRenderRenderPassAttachment> createRenderPassAttachment( const SIRRenderTexture& rDesc ) noexcept override;
	SIR_NODISCARD SIRResourcePtr<SIRRenderPipeline> createPipeline( const SIRRenderPipelineDesc& rDesc ) noexcept override;
	SIR_NODISCARD SIRResourcePtr<SIRRenderSampler> createSampler( const SIRRenderSamplerDesc& rDesc ) noexcept override;
	SIR_NODISCARD SIRResourcePtr<SIRRenderSynchronization> createSyncObject( void ) noexcept override;
	SIR_NODISCARD SIRResourcePtr<SIRRenderCommandBuffer> createCommandBuffer( void ) noexcept override;

#include "SIRD3D11DeviceProcMethods.inl"

private:
	void queryDeviceFeatures( void ) noexcept;

	void detectDevice( void ) noexcept;
	void initializeSwapChain( void ) noexcept;
	void initializeBackBuffer( const DXGI_SWAP_CHAIN_DESC& rSwapChainDesc ) noexcept;
	void createDefaultTargets( const DXGI_SWAP_CHAIN_DESC& rSwapChainDesc ) noexcept;

	SIRD3D11Capabilities m_Capabilities;

	HWND m_hWindow;

	Microsoft::WRL::ComPtr<ID3D11Device> m_pDevice;
	Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_pImmediateContext;
	Microsoft::WRL::ComPtr<IDXGISwapChain> m_pSwapChain;

	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_pRenderTarget;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_pDepthStencilView;
};

SIR_FORCEINLINE constexpr const SIRRenderBackend SIRD3D11Device::getBackend( void ) const noexcept
{
	return SIRRenderBackend::D3D11;
}

SIR_FORCEINLINE constexpr Microsoft::WRL::ComPtr<ID3D11DeviceContext>& SIRD3D11Device::getContext( void ) noexcept
{
	return m_pImmediateContext;
}

SIR_FORCEINLINE constexpr const Microsoft::WRL::ComPtr<ID3D11DeviceContext>& SIRD3D11Device::getContext( void ) const noexcept
{
	return m_pImmediateContext;
}

#endif // __SIR_D3D11_DEVICE_H__
