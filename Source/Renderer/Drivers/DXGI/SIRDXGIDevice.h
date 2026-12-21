#ifndef __SIR_DXGI_DEVICE_H__
#define __SIR_DXGI_DEVICE_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRDXGIShared.h"
#include <Renderer/RHI/SIRRenderDevice.h>
#include <Renderer/Drivers/DirectX/SIRDirectXFactory.h>
#include <Core/Diagnostics/Logging/SIRLogCategory.h>
#include <Core/Diagnostics/Logging/SIRLogMacros.h>

template<typename TTraits>
class SIRDXGIDevice : public SIRRenderDevice
{
public:
	SIRDXGIDevice( const SIRDXGIDevice& ) noexcept = delete;
	SIRDXGIDevice( SIRDXGIDevice&& ) noexcept = delete;
	~SIRDXGIDevice( void ) noexcept override;

	SIRDXGIDevice& operator=( const SIRDXGIDevice& ) noexcept = delete;
	SIRDXGIDevice& operator=( SIRDXGIDevice&& ) noexcept = delete;

	SIR_NODISCARD constexpr const SIRRenderBackend getBackend( void ) const noexcept override;

	SIR_NODISCARD constexpr Microsoft::WRL::ComPtr<typename TTraits::Device>& getDevice( void ) noexcept;
	SIR_NODISCARD constexpr const Microsoft::WRL::ComPtr<typename TTraits::Device>& getDevice( void ) const noexcept;

	SIR_NODISCARD constexpr const Microsoft::WRL::ComPtr<IDXGISwapChain>& getSwapChain( void ) const noexcept;
	SIR_NODISCARD constexpr const Microsoft::WRL::ComPtr<IDXGIAdapter1>& getAdapter( void ) const noexcept;

	SIR_NODISCARD constexpr D3D_FEATURE_LEVEL getFeatureLevel( void ) const noexcept;
	SIR_NODISCARD constexpr const SIRDirectXDeviceCapabilities& getCapabilities( void ) const noexcept;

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

	SIR_NODISCARD constexpr const TTraits& getTraits( void ) const noexcept;

protected:
	explicit SIRDXGIDevice( const SIRSharedPtr<SIRResourceGraph>& pGraph, HWND hWindow ) noexcept;

	SIR_NODISCARD SIRRenderResult initializeAdapter( void ) noexcept;
	SIR_NODISCARD SIRRenderResult initializeSwapChain( void ) noexcept;
	SIR_NODISCARD SIRRenderResult initializeBackBuffer( const DXGI_SWAP_CHAIN_DESC& rDesc ) noexcept;
	SIR_NODISCARD SIRRenderResult createDefaultTargets( const DXGI_SWAP_CHAIN_DESC& rDesc ) noexcept;

	void releaseSwapChain( void ) noexcept;

	SIRDirectXFactory m_Factory;
	SIRDirectXDeviceCapabilities m_Capabilities;

	HWND m_hWindow;
	TTraits m_Traits;

	D3D_FEATURE_LEVEL m_eFeatureLevel;

	Microsoft::WRL::ComPtr<IDXGIAdapter1> m_pAdapter;
	Microsoft::WRL::ComPtr<typename TTraits::Device> m_pDevice;
	Microsoft::WRL::ComPtr<IDXGISwapChain> m_pSwapChain;

	Microsoft::WRL::ComPtr<typename TTraits::RenderTargetView> m_pRenderTarget;
	Microsoft::WRL::ComPtr<typename TTraits::DepthStencilView> m_pDepthStencilView;
};

SIR_DECLARE_LOG_CATEGORY( LogDXGIDriver, Debug, Debug );

template<typename TTraits>
SIR_FORCEINLINE constexpr const TTraits& SIRDXGIDevice<TTraits>::getTraits( void ) const noexcept
{
	return m_Traits;
}

#endif // __SIR_DXGI_DEVICE_H__
