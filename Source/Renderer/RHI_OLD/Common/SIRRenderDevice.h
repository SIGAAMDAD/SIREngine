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

#ifndef __SIR_RENDER_DEVICE_H__
#define __SIR_RENDER_DEVICE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderForwardDeclarations.h"
#include "Types/SIRRenderCommonExtensions.h"
#include "Types/SIRRenderPipelineTypes.h"
#include <Core/Containers/Sequences/SIRVector.h>
#include <Resources/SIRResourcePtr.h>
#include <Resources/SIRResourceReadPtr.h>
#include <atomic>

class SIRRenderDevice
{
public:
	SIRRenderDevice( const SIRRenderDevice& rOther ) = delete;
	SIRRenderDevice& operator=( const SIRRenderDevice& rOther ) = delete;
	virtual ~SIRRenderDevice() noexcept = default;

	bool acceptsResource( const SIRRenderResource& rResource ) const noexcept;
	static SIRRenderResult resolveBufferUsage( const SIRRenderBufferDesc& rDesc, SIRRenderBufferUsage& rUsage ) noexcept;
	static SIRRenderResult resolveTextureUsage( const SIRRenderTextureDesc& rDesc, SIRRenderTextureUsage& rUsage ) noexcept;

	[[nodiscard]] SIRRenderResult initialize( void ) noexcept;
	[[nodiscard]] SIRRenderResult shutdown( void ) noexcept;
	[[nodiscard]] SIRRenderResult waitIdle( void ) noexcept;

	const SIRContainerAlloctaor *getHostAllocator( void ) const noexcept
	{
		return &m_HostAllocator;
	}

	SIRRenderBackend getBackend( void ) const noexcept
	{
		return m_eBackend;
	}

	SIRPipelineEra getEra( void ) const noexcept
	{
		return m_eEra;
	}

	const SIRRenderDeviceCapabilities& getCapabilities( void ) const noexcept;
	SIRResourceGraph& getResourceGraph( void ) const noexcept;
	SIRRenderDeviceIdentity getDeviceIdentity( void ) const noexcept;
	SIRRenderVersion getVersion( void ) const noexcept;

	bool isLost( void ) const noexcept;
	bool isInitialized( void ) const noexcept;
	[[nodiscard]] SIRRenderResult queryExtension( SIRRenderExtensionParent eParent, SIRRenderExtensionHeader& rOutput ) const noexcept;

	[[nodiscard]] SIRRenderResult createBuffer( const SIRRenderBufferDesc& rDesc, SIRResourcePtr<SIRRenderStorageBuffer>& pOut ) noexcept;
	[[nodiscard]] SIRRenderResult createVertexBuffer( const SIRRenderBufferDesc& rDesc, SIRResourcePtr<SIRRenderVertexBuffer>& pOut ) noexcept;
	[[nodiscard]] SIRRenderResult createIndexBuffer(
		const SIRRenderBufferDesc& rDesc,
		SIRRenderIndexType eType,
		SIRResourcePtr<SIRRenderIndexBuffer>& pOut
	) noexcept;

	[[nodiscard]] SIRRenderResult createTexture( const SIRRenderTextureDesc& rDesc, SIRResourcePtr<SIRRenderTexture>& pOut ) noexcept;
	[[nodiscard]] SIRRenderResult createSampler( const SIRRenderSamplerDesc& rDesc, SIRResourcePtr<SIRRenderSampler>& pOut ) noexcept;
	virtual SIRRenderResult queryBufferSupport( const SIRRenderBufferDesc& rDesc, SIRRenderBufferSupport& rOut ) const noexcept = 0;
	virtual SIRRenderResult queryTextureSupport( const SIRRenderTextureDesc& rDesc, SIRRenderTextureSupport& rOut ) const noexcept = 0;
	virtual SIRRenderResult queryFormatSupport( SIRRenderFormat eFormat, SIRRenderFormatSupport& rOut ) const noexcept = 0;
	// Creation consumes borrowed descriptors and graph access; native objects retain owned identity and metadata.
	// Require ready device, validate same-generation operands, native profile/format support and metadata allocation before publishing output.
	// Unsupported optional features return Unsupported; output remains unchanged on prevalidation failure.
	[[nodiscard]] SIRRenderResult createShader( const SIRRenderShaderCode& rCode, SIRResourcePtr<SIRRenderShader>& pOut ) noexcept;
	[[nodiscard]] SIRRenderResult createVertexArray( const SIRRenderVertexLayout& rLayout, SIRResourcePtr<SIRRenderVertexArray>& pOut ) noexcept;
	[[nodiscard]] SIRRenderResult createShaderProgram(
		const SIRRenderShaderProgramDesc& rDesc,
		const SIRResourceReadPtr<SIRRenderVertexArray>& pArray,
		SIRResourcePtr<SIRRenderShaderProgram>& pOut
	) noexcept;
	[[nodiscard]] SIRRenderResult createShaderProgram( const SIRRenderShaderProgramDesc& rDesc, SIRResourcePtr<SIRRenderShaderProgram>& pOut ) noexcept;
	[[nodiscard]] SIRRenderResult createFramebuffer( const SIRRenderFramebufferCreateDesc& rDesc, SIRResourcePtr<SIRRenderFramebuffer>& pOut ) noexcept;
	[[nodiscard]] SIRRenderResult createTextureView(
		const SIRResourceReadPtr<SIRRenderTexture>& pTexture,
		const SIRRenderTextureViewDesc& rDesc,
		SIRResourcePtr<SIRRenderTextureView>& pOut
	) noexcept;
	[[nodiscard]] SIRRenderResult createStorageBufferView(
		const SIRResourceReadPtr<SIRRenderStorageBuffer>& pBuffer,
		const SIRRenderBufferViewDesc& rDesc,
		SIRResourcePtr<SIRRenderStorageBufferView>& pOut
	) noexcept;
	[[nodiscard]] SIRRenderResult createColorAttachment(
		const SIRResourceReadPtr<SIRRenderTextureView>& pView,
		SIRResourcePtr<SIRRenderColorAttachment>& pOut
	) noexcept;
	[[nodiscard]] SIRRenderResult createDepthStencilAttachment(
		const SIRResourceReadPtr<SIRRenderTextureView>& pView,
		SIRResourcePtr<SIRRenderDepthStencilAttachment>& pOut
	) noexcept;
	[[nodiscard]] SIRRenderResult createColorAttachment( const SIRRenderTextureDesc& rDesc, SIRResourcePtr<SIRRenderColorAttachment>& pOut ) noexcept;
	[[nodiscard]] SIRRenderResult createDepthStencilAttachment(
		const SIRRenderTextureDesc& rDesc,
		SIRResourcePtr<SIRRenderDepthStencilAttachment>& pOut
	) noexcept;

protected:
	SIRRenderDevice( SIRResourceGraph& rGraph, SIRRenderBackend eBackend, SIRPipelineEra eEra, const sirContainerAllocator_t& rHostAllocator ) noexcept;
	SIRRenderResult checkReady( void ) const noexcept;

	bool isInitializing( void ) const noexcept
	{
		return m_bInitializing;
	}

	static SIRRenderResult validateBuffer( const SIRRenderBufferDesc& rDesc ) noexcept;
	static SIRRenderResult validateTexture( const SIRRenderTextureDesc& rDesc ) noexcept;
	virtual SIRRenderResult waitNativeIdle( void ) noexcept = 0;
	virtual SIRRenderResult initializeNative( void ) noexcept = 0;
	virtual SIRRenderResult shutdownNative( void ) noexcept = 0;

	virtual void resetTierState( void ) noexcept
	{
	}

	virtual SIRRenderResult queryNativeExtension(
		SIRRenderExtensionParent eParent [[maybe_unused]],
		SIRRenderExtensionHeader& rOutput [[maybe_unused]]
	) const noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult createNativeBuffer( const SIRRenderBufferDesc& rDesc, SIRResourcePtr<SIRRenderStorageBuffer>& pOut ) noexcept = 0;

	virtual SIRRenderResult createNativeVertexBuffer( const SIRRenderBufferDesc& rDesc, SIRResourcePtr<SIRRenderVertexBuffer>& pOut ) noexcept = 0;

	virtual SIRRenderResult createNativeIndexBuffer(
		const SIRRenderBufferDesc& rDesc,
		SIRRenderIndexType eType,
		SIRResourcePtr<SIRRenderIndexBuffer>& pOut
	) noexcept = 0;

	virtual SIRRenderResult createNativeTexture( const SIRRenderTextureDesc& rDesc, SIRResourcePtr<SIRRenderTexture>& pOut ) noexcept = 0;

	virtual SIRRenderResult createNativeSampler( const SIRRenderSamplerDesc& rDesc, SIRResourcePtr<SIRRenderSampler>& pOut ) noexcept = 0;

	virtual SIRRenderResult createNativeShader( const SIRRenderShaderCode& rCode, SIRResourcePtr<SIRRenderShader>& pOut ) noexcept = 0;

	virtual SIRRenderResult createNativeVertexArray( const SIRRenderVertexLayout& rLayout, SIRResourcePtr<SIRRenderVertexArray>& pOut ) noexcept = 0;

	virtual SIRRenderResult createNativeShaderProgram(
		const SIRRenderShaderProgramDesc& rDesc,
		const SIRResourceReadPtr<SIRRenderVertexArray>& pArray,
		SIRResourcePtr<SIRRenderShaderProgram>& pOut
	) noexcept = 0;

	virtual SIRRenderResult createNativeShaderProgram( const SIRRenderShaderProgramDesc& rDesc, SIRResourcePtr<SIRRenderShaderProgram>& pOut ) noexcept = 0;

	virtual SIRRenderResult createNativeFramebuffer( const SIRRenderFramebufferCreateDesc& rDesc, SIRResourcePtr<SIRRenderFramebuffer>& pOut ) noexcept = 0;

	virtual SIRRenderResult createNativeTextureView(
		const SIRResourceReadPtr<SIRRenderTexture>& pTexture,
		const SIRRenderTextureViewDesc& rDesc,
		SIRResourcePtr<SIRRenderTextureView>& pOut
	) noexcept = 0;

	virtual SIRRenderResult createNativeStorageBufferView(
		const SIRResourceReadPtr<SIRRenderStorageBuffer>& pBuffer,
		const SIRRenderBufferViewDesc& rDesc,
		SIRResourcePtr<SIRRenderStorageBufferView>& pOut
	) noexcept = 0;

	virtual SIRRenderResult createNativeColorAttachment(
		const SIRResourceReadPtr<SIRRenderTextureView>& pView,
		SIRResourcePtr<SIRRenderColorAttachment>& pOut
	) noexcept = 0;

	virtual SIRRenderResult createNativeDepthStencilAttachment(
		const SIRResourceReadPtr<SIRRenderTextureView>& pView,
		SIRResourcePtr<SIRRenderDepthStencilAttachment>& pOut
	) noexcept = 0;

	virtual SIRRenderResult createNativeColorAttachment( const SIRRenderTextureDesc& rDesc, SIRResourcePtr<SIRRenderColorAttachment>& pOut ) noexcept = 0;

	virtual SIRRenderResult createNativeDepthStencilAttachment(
		const SIRRenderTextureDesc& rDesc,
		SIRResourcePtr<SIRRenderDepthStencilAttachment>& pOut
	) noexcept = 0;

	void markDeviceLost( void ) noexcept;
	SIRResourceGraph& m_ResourceGraph;
	SIRRenderVersion m_Version{};
	SIRRenderDeviceCapabilities m_Capabilities{};

private:
	const sirContainerAllocator_t m_HostAllocator;
	const SIRRenderBackend m_eBackend;
	const SIRPipelineEra m_eEra;
	const uint64_t m_nId;
	uint64_t m_nGeneration{};
	bool m_bInitialized{};
	bool m_bInitializing{};
	std::atomic<bool> m_bLost{};
};

#endif // __SIR_RENDER_DEVICE_H__
