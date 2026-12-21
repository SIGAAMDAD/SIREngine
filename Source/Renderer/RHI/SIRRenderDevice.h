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

#ifndef __SIR_RENDER_DEVICE_H__
#define __SIR_RENDER_DEVICE_H__

#include "Core/Platform/SIRCompiler.h"
#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRRenderTypes.h"
#include <Resources/SIRResourceGraph.h>
#include <Resources/SIRResourcePtr.h>
#include <Core/Memory/Pointers/SIRSharedPtr.h>

enum class SIRRenderBackend : uint8_t
{
	Auto,
	Vulkan,
	D3D12,
	D3D11,
	D3D10,
	D3D9,
	D3D8,
	D3D7,
	OpenGL,
	Metal,
	Software,
	Null,
	Custom
};

enum class SIRPipelineEra : uint8_t
{
	Advanced,
	Programmable,
	FixedFunction
};

struct SIRRenderVersion
{
	// Native API version components.
	uint32_t nMajor;
	uint32_t nMinor;
	uint32_t nPatch;
	uint32_t nRevision;
};

class SIRRenderSharedBuffer;
class SIRRenderDeviceBuffer;
class SIRRenderUploadBuffer;
class SIRRenderReadbackBuffer;
class SIRRenderCommandBuffer;
class SIRRenderShader;
class SIRRenderRenderPass;
class SIRRenderRenderPassAttachment;
class SIRRenderTexture;
class SIRRenderPipeline;
class SIRRenderSampler;
class SIRRenderSynchronization;

class SIRRenderDevice
{
public:
	SIRRenderDevice( const SIRRenderDevice& ) noexcept = delete;
	SIRRenderDevice( SIRRenderDevice&& ) noexcept = delete;
	virtual ~SIRRenderDevice() noexcept;

	SIRRenderDevice& operator=( const SIRRenderDevice& ) noexcept = delete;
	SIRRenderDevice& operator=( SIRRenderDevice&& ) noexcept = delete;

	SIR_NODISCARD constexpr const SIRSharedPtr<SIRResourceGraph>& getGraph( void ) const noexcept;
	SIR_NODISCARD constexpr const SIRRenderVersion& getVersion( void ) const noexcept;
	SIR_NODISCARD constexpr uint64_t getDeviceGeneration( void ) const noexcept;

	SIR_NODISCARD virtual constexpr const SIRRenderBackend getBackend( void ) const noexcept = 0;

	SIR_NODISCARD virtual SIRResourcePtr<SIRRenderSharedBuffer> createSharedBuffer( const SIRRenderBufferDesc& rDesc ) noexcept = 0;
	SIR_NODISCARD virtual SIRResourcePtr<SIRRenderDeviceBuffer> createDeviceBuffer( const SIRRenderBufferDesc& rDesc ) noexcept = 0;
	SIR_NODISCARD virtual SIRResourcePtr<SIRRenderUploadBuffer> createUploadBuffer( const SIRRenderBufferDesc& rDesc ) noexcept = 0;
	SIR_NODISCARD virtual SIRResourcePtr<SIRRenderReadbackBuffer> createReadbackBuffer( const SIRRenderBufferDesc& rDesc ) noexcept = 0;
	SIR_NODISCARD virtual SIRResourcePtr<SIRRenderShader> createShader( const SIRRenderShaderDesc& rDesc ) noexcept = 0;
	SIR_NODISCARD virtual SIRResourcePtr<SIRRenderTexture> createTexture( const SIRRenderTextureDesc& rDesc ) noexcept = 0;
	SIR_NODISCARD virtual SIRResourcePtr<SIRRenderRenderPass> createRenderPass( const SIRRenderRenderPassDesc& rDesc ) noexcept = 0;
	SIR_NODISCARD virtual SIRResourcePtr<SIRRenderRenderPassAttachment> createRenderPassAttachment( const SIRRenderTexture& rDesc ) noexcept = 0;
	SIR_NODISCARD virtual SIRResourcePtr<SIRRenderPipeline> createPipeline( const SIRRenderPipelineDesc& rDesc ) noexcept = 0;
	SIR_NODISCARD virtual SIRResourcePtr<SIRRenderSampler> createSampler( const SIRRenderSamplerDesc& rDesc ) noexcept = 0;
	SIR_NODISCARD virtual SIRResourcePtr<SIRRenderSynchronization> createSyncObject( void ) noexcept = 0;
	SIR_NODISCARD virtual SIRResourcePtr<SIRRenderCommandBuffer> createCommandBuffer( void ) noexcept = 0;

protected:
	explicit SIRRenderDevice( const SIRSharedPtr<SIRResourceGraph>& pGraph ) noexcept
		: m_pGraph( pGraph ),
		  m_DriverVersion{},
		  m_nDeviceGeneration( 0 )
	{
	}

	SIRSharedPtr<SIRResourceGraph> m_pGraph;

	SIRRenderVersion m_DriverVersion;
	uint64_t m_nDeviceGeneration;
};

SIR_FORCEINLINE constexpr const SIRSharedPtr<SIRResourceGraph>& SIRRenderDevice::getGraph( void ) const noexcept
{
	return m_pGraph;
}

SIR_FORCEINLINE constexpr const SIRRenderVersion& SIRRenderDevice::getVersion( void ) const noexcept
{
	return m_DriverVersion;
}

SIR_FORCEINLINE constexpr uint64_t SIRRenderDevice::getDeviceGeneration( void ) const noexcept
{
	return m_nDeviceGeneration;
}

#endif // __SIR_RENDER_DEVICE_H__
