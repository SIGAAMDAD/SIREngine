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

#include "SIRRenderDevice.h"
#include "SIRRenderSharedResources.h"
#include "Types/SIRRenderExtensionValidation.h"
#include <stdlib.h>

static uint64_t allocateDeviceId( void ) noexcept
{
	static std::atomic<uint64_t> s_nNextId{ 1 };
	const uint64_t nId = s_nNextId.fetch_add( 1, std::memory_order_relaxed );
	if ( nId == 0 ) {
		abort();
	}
	return nId;
}

SIRRenderDevice::SIRRenderDevice(
	SIRResourceGraph& rGraph,
	SIRRenderBackend eBackend,
	SIRPipelineEra eEra,
	const sirContainerAllocator_t& rHostAllocator
) noexcept
	: m_ResourceGraph( rGraph ),
	  m_HostAllocator( rHostAllocator ),
	  m_eBackend( eBackend ),
	  m_eEra( eEra ),
	  m_nId( allocateDeviceId() ),
	  m_nGeneration( 0 ),
	  m_bInitialized( false ),
	  m_bLost( false )
{
}

SIRRenderResult SIRRenderDevice::initialize( void ) noexcept
{
	if ( !SIRRawStorage::isValidAllocator( &m_HostAllocator ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( m_bInitialized || m_bInitializing ) {
		return SIRRenderResult::Busy;
	}
	if ( m_nGeneration == UINT64_MAX ) {
		return SIRRenderResult::CapacityExceeded;
	}
	++m_nGeneration;
	m_Version = {};
	m_Capabilities = {};

	m_bLost.store( false, std::memory_order_release );

	resetTierState();
	m_bInitializing = true;
	const SIRRenderResult eResult = initializeNative();
	m_bInitializing = false;
	if ( eResult != SIRRenderResult::Success ) {
		resetTierState();
		m_Version = {};
		m_Capabilities = {};

		if ( eResult == SIRRenderResult::DeviceLost ) {
			markDeviceLost();
		}
		return eResult;
	}
	// The native hook must not return Success if initialization lost the device.
	m_bInitialized = true;
	if ( isLost() ) {
		const SIRRenderResult eShutdown = shutdown();
		if ( eShutdown != SIRRenderResult::Success && eShutdown != SIRRenderResult::DeviceLost ) {
			return eShutdown;
		}
		return SIRRenderResult::DeviceLost;
	}
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderDevice::waitIdle( void ) noexcept
{
	if ( isLost() ) {
		return SIRRenderResult::DeviceLost;
	}
	if ( !m_bInitialized ) {
		return SIRRenderResult::InvalidResource;
	}
	const SIRRenderResult eResult = waitNativeIdle();
	if ( eResult == SIRRenderResult::DeviceLost ) {
		markDeviceLost();
	}
	return eResult;
}

SIRRenderResult SIRRenderDevice::shutdown( void ) noexcept
{
	if ( !m_bInitialized ) {
		return SIRRenderResult::Success;
	}
	const SIRRenderResult eResult = shutdownNative();
	if ( eResult == SIRRenderResult::DeviceLost ) {
		markDeviceLost();
	}
	if ( eResult == SIRRenderResult::Success || eResult == SIRRenderResult::DeviceLost ) {
		m_bInitialized = false;
		resetTierState();
		m_Version = {};
		m_Capabilities = {};
	}
	return eResult;
}

const SIRRenderDeviceCapabilities& SIRRenderDevice::getCapabilities( void ) const noexcept
{
	return m_Capabilities;
}

SIRResourceGraph& SIRRenderDevice::getResourceGraph( void ) const noexcept
{
	return m_ResourceGraph;
}

SIRRenderDeviceIdentity SIRRenderDevice::getDeviceIdentity( void ) const noexcept
{
	return { m_nId, m_nGeneration };
}

SIRRenderVersion SIRRenderDevice::getVersion( void ) const noexcept
{
	return m_Version;
}

bool SIRRenderDevice::isLost( void ) const noexcept
{
	return m_bLost.load( std::memory_order_acquire );
}

bool SIRRenderDevice::isInitialized( void ) const noexcept
{
	return m_bInitialized;
}

void SIRRenderDevice::markDeviceLost( void ) noexcept
{
	m_bLost.store( true, std::memory_order_release );
}

SIRRenderResult SIRRenderDevice::checkReady( void ) const noexcept
{
	if ( isLost() ) {
		return SIRRenderResult::DeviceLost;
	}
	return isInitialized() ? SIRRenderResult::Success : SIRRenderResult::InvalidResource;
}

SIRRenderResult SIRRenderDevice::queryExtension( SIRRenderExtensionParent eParent, SIRRenderExtensionHeader& rOutput ) const noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	if ( rOutput.pNext != nullptr ) {
		return SIRRenderResult::InvalidArgument;
	}
	const SIRRenderResult eResult = sirValidateRenderExtensionHeader( eParent, rOutput );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	return queryNativeExtension( eParent, rOutput );
}

SIRRenderResult SIRRenderDevice::validateBuffer( const SIRRenderBufferDesc& rDesc ) noexcept
{
	return SIRRenderStorageBuffer::validateDescription( rDesc );
}

SIRRenderResult SIRRenderDevice::validateTexture( const SIRRenderTextureDesc& rDesc ) noexcept
{
	return SIRRenderTexture::validateDescription( rDesc );
}

SIRRenderResult SIRRenderDevice::createBuffer( const SIRRenderBufferDesc& rDesc, SIRResourcePtr<SIRRenderStorageBuffer>& pOut ) noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	const SIRRenderResult eResult = validateBuffer( rDesc );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	SIRRenderBufferSupport support{};
	const SIRRenderResult eSupport = queryBufferSupport( rDesc, support );
	if ( eSupport != SIRRenderResult::Success ) {
		return eSupport;
	}
	if ( !support.bSupported ) {
		return SIRRenderResult::Unsupported;
	}
	return createNativeBuffer( rDesc, pOut );
}

SIRRenderResult SIRRenderDevice::createTexture( const SIRRenderTextureDesc& rDesc, SIRResourcePtr<SIRRenderTexture>& pOut ) noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	const SIRRenderResult eResult = validateTexture( rDesc );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	SIRRenderTextureSupport support{};
	const SIRRenderResult eSupport = queryTextureSupport( rDesc, support );
	if ( eSupport != SIRRenderResult::Success ) {
		return eSupport;
	}
	if ( !support.bSupported ) {
		return SIRRenderResult::Unsupported;
	}
	return createNativeTexture( rDesc, pOut );
}

SIRRenderResult SIRRenderDevice::createSampler( const SIRRenderSamplerDesc& rDesc, SIRResourcePtr<SIRRenderSampler>& pOut ) noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	const SIRRenderResult eResult = SIRRenderSampler::validateDescription( rDesc );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	return createNativeSampler( rDesc, pOut );
}

SIRRenderResult SIRRenderDevice::resolveBufferUsage( const SIRRenderBufferDesc& rDesc, SIRRenderBufferUsage& rUsage ) noexcept
{
	const SIRRenderResult eResult = sirValidateRenderExtensions( SIRRenderExtensionParent::BufferDesc, rDesc.extensions );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( ( rDesc.eUsage & ~SIR_RENDER_VALID_BUFFER_USAGE ) != SIRRenderBufferUsage::None ) {
		return SIRRenderResult::InvalidArgument;
	}
	rUsage = rDesc.eUsage;
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderDevice::resolveTextureUsage( const SIRRenderTextureDesc& rDesc, SIRRenderTextureUsage& rUsage ) noexcept
{
	const SIRRenderResult eResult = sirValidateRenderExtensions( SIRRenderExtensionParent::TextureDesc, rDesc.extensions );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( ( rDesc.eUsage & ~SIR_RENDER_VALID_TEXTURE_USAGE ) != SIRRenderTextureUsage::None ) {
		return SIRRenderResult::InvalidArgument;
	}
	rUsage = rDesc.eUsage;
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderDevice::createVertexBuffer( const SIRRenderBufferDesc& rDesc, SIRResourcePtr<SIRRenderVertexBuffer>& pOut ) noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	if ( ( rDesc.eUsage & SIRRenderBufferUsage::Vertex ) == SIRRenderBufferUsage::None ) {
		return SIRRenderResult::InvalidArgument;
	}
	const SIRRenderResult eResult = validateBuffer( rDesc );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	SIRRenderBufferSupport support{};
	const SIRRenderResult eSupport = queryBufferSupport( rDesc, support );
	if ( eSupport != SIRRenderResult::Success ) {
		return eSupport;
	}
	if ( !support.bSupported ) {
		return SIRRenderResult::Unsupported;
	}
	return createNativeVertexBuffer( rDesc, pOut );
}

SIRRenderResult SIRRenderDevice::createIndexBuffer(
	const SIRRenderBufferDesc& rDesc,
	SIRRenderIndexType eType,
	SIRResourcePtr<SIRRenderIndexBuffer>& pOut
) noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	if ( eType >= SIRRenderIndexType::None || ( rDesc.eUsage & SIRRenderBufferUsage::Index ) == SIRRenderBufferUsage::None ) {
		return SIRRenderResult::InvalidArgument;
	}
	const uint32_t nStride = SIRRenderIndexBuffer::getIndexStride( eType );
	if ( rDesc.nSizeBytes % nStride ) {
		return SIRRenderResult::InvalidArgument;
	}
	const SIRRenderResult eResult = validateBuffer( rDesc );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	SIRRenderBufferSupport support{};
	const SIRRenderResult eSupport = queryBufferSupport( rDesc, support );
	if ( eSupport != SIRRenderResult::Success ) {
		return eSupport;
	}
	if ( !support.bSupported ) {
		return SIRRenderResult::Unsupported;
	}
	if ( ( getCapabilities().eIndexTypes & sirRenderMask( eType ) ) == SIRRenderIndexTypeMask::None ) {
		return SIRRenderResult::Unsupported;
	}
	return createNativeIndexBuffer( rDesc, eType, pOut );
}

SIRRenderResult SIRRenderDevice::createShader( const SIRRenderShaderCode& rCode, SIRResourcePtr<SIRRenderShader>& pOut ) noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	const SIRRenderResult eResult = SIRRenderShader::validateCode( rCode );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	return createNativeShader( rCode, pOut );
}

SIRRenderResult SIRRenderDevice::createVertexArray( const SIRRenderVertexLayout& rLayout, SIRResourcePtr<SIRRenderVertexArray>& pOut ) noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	const SIRRenderResult eResult = SIRRenderVertexArray::validateLayout( rLayout );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	return createNativeVertexArray( rLayout, pOut );
}

SIRRenderResult SIRRenderDevice::createShaderProgram(
	const SIRRenderShaderProgramDesc& rDesc,
	const SIRResourceReadPtr<SIRRenderVertexArray>& pArray,
	SIRResourcePtr<SIRRenderShaderProgram>& pOut
) noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	const SIRRenderResult eResult = SIRRenderShaderProgram::validateDescription( rDesc );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	return createNativeShaderProgram( rDesc, pArray, pOut );
}

SIRRenderResult SIRRenderDevice::createShaderProgram( const SIRRenderShaderProgramDesc& rDesc, SIRResourcePtr<SIRRenderShaderProgram>& pOut ) noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	const SIRRenderResult eResult = SIRRenderShaderProgram::validateDescription( rDesc );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	return createNativeShaderProgram( rDesc, pOut );
}

SIRRenderResult SIRRenderDevice::createFramebuffer( const SIRRenderFramebufferCreateDesc& rDesc, SIRResourcePtr<SIRRenderFramebuffer>& pOut ) noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	const SIRRenderResult eResult = SIRRenderFramebuffer::validateDescription( rDesc );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	return createNativeFramebuffer( rDesc, pOut );
}

SIRRenderResult SIRRenderDevice::createTextureView(
	const SIRResourceReadPtr<SIRRenderTexture>& pTexture,
	const SIRRenderTextureViewDesc& rDesc,
	SIRResourcePtr<SIRRenderTextureView>& pOut
) noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	const SIRRenderResult eResult = SIRRenderTextureView::validateDescription( rDesc );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	return createNativeTextureView( pTexture, rDesc, pOut );
}

SIRRenderResult SIRRenderDevice::createStorageBufferView(
	const SIRResourceReadPtr<SIRRenderStorageBuffer>& pBuffer,
	const SIRRenderBufferViewDesc& rDesc,
	SIRResourcePtr<SIRRenderStorageBufferView>& pOut
) noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	const SIRRenderResult eResult = SIRRenderStorageBufferView::validateDescription( rDesc );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	return createNativeStorageBufferView( pBuffer, rDesc, pOut );
}

SIRRenderResult SIRRenderDevice::createColorAttachment(
	const SIRResourceReadPtr<SIRRenderTextureView>& pView,
	SIRResourcePtr<SIRRenderColorAttachment>& pOut
) noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	return createNativeColorAttachment( pView, pOut );
}

SIRRenderResult SIRRenderDevice::createDepthStencilAttachment(
	const SIRResourceReadPtr<SIRRenderTextureView>& pView,
	SIRResourcePtr<SIRRenderDepthStencilAttachment>& pOut
) noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	return createNativeDepthStencilAttachment( pView, pOut );
}

SIRRenderResult SIRRenderDevice::createColorAttachment( const SIRRenderTextureDesc& rDesc, SIRResourcePtr<SIRRenderColorAttachment>& pOut ) noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	const SIRRenderResult eResult = SIRRenderTexture::validateDescription( rDesc );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( SIRRenderTexture::getFormatAspects( rDesc.eFormat ) != SIRRenderTextureAspect::Color ||
		 ( rDesc.eUsage & SIRRenderTextureUsage::ColorAttachment ) == SIRRenderTextureUsage::None ) {
		return SIRRenderResult::InvalidArgument;
	}
	return createNativeColorAttachment( rDesc, pOut );
}

SIRRenderResult SIRRenderDevice::createDepthStencilAttachment(
	const SIRRenderTextureDesc& rDesc,
	SIRResourcePtr<SIRRenderDepthStencilAttachment>& pOut
) noexcept
{
	const SIRRenderResult eReady = checkReady();
	if ( eReady != SIRRenderResult::Success ) {
		return eReady;
	}
	const SIRRenderResult eResult = SIRRenderTexture::validateDescription( rDesc );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( ( SIRRenderTexture::getFormatAspects( rDesc.eFormat ) & ( SIRRenderTextureAspect::Depth | SIRRenderTextureAspect::Stencil ) ) ==
			 SIRRenderTextureAspect::None ||
		 ( rDesc.eUsage & SIRRenderTextureUsage::DepthStencilAttachment ) == SIRRenderTextureUsage::None ) {
		return SIRRenderResult::InvalidArgument;
	}
	return createNativeDepthStencilAttachment( rDesc, pOut );
}

bool SIRRenderDevice::acceptsResource( const SIRRenderResource& rResource ) const noexcept
{
	if ( checkReady() != SIRRenderResult::Success || !rResource.isValid() ) {
		return false;
	}
	const SIRRenderDeviceIdentity identity = rResource.getDeviceIdentity();
	const SIRRenderDeviceIdentity current = getDeviceIdentity();
	return identity.nDeviceId == current.nDeviceId && identity.nDeviceEpoch == current.nDeviceEpoch;
}
