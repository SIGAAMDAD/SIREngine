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

#include "SIRD3D11Texture.h"
#include "Core/Platform/SIRCompiler.h"
#include "Renderer/RHI/SIRRenderTypes.h"
#include "SIRD3D11Device.h"
#include <d3d11.h>

SIRD3D11Texture::SIRD3D11Texture( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& rDesc ) noexcept
	: SIRRenderTexture( pDevice, rDesc )
{
	switch ( rDesc.eDimension ) {
		case SIRRenderTextureDimension::Texture1D:
			createTexture1D( rDesc );
			break;

		case SIRRenderTextureDimension::Texture2D:
			createTexture2D( rDesc );
			break;

		case SIRRenderTextureDimension::Texture3D:
			createTexture3D( rDesc );
			break;

		case SIRRenderTextureDimension::Texture2DArray:

			break;

		case SIRRenderTextureDimension::Cube:
			createCubemap( rDesc );
			break;
	}
}

void SIRD3D11Texture::createCubemap( const SIRRenderTextureDesc& rDesc ) noexcept
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	D3D11_TEXTURE2D_DESC textureDesc{};
	textureDesc.Width = rDesc.nWidth;
	textureDesc.Height = rDesc.nHeight;
	textureDesc.SampleDesc.Count = rDesc.nMultisampleSamples;
	textureDesc.SampleDesc.Quality = 0;
	textureDesc.ArraySize = 6;
	textureDesc.MipLevels = 1;
	textureDesc.CPUAccessFlags = 0;
	textureDesc.Usage = D3D11_USAGE_IMMUTABLE;
	textureDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	textureDesc.MiscFlags = D3D11_RESOURCE_MISC_TEXTURECUBE;

	D3D11_SUBRESOURCE_DATA subresources[6]{};
	for ( uint32_t i = 0; i < SIR_ARRAY_LENGTH( subresources ); i++ ) {
		const uint8_t *pBase = rDesc.data.data();
		// TODO: needs a bytesPerPixel
		//		subresources[i].pSysMem = pBase + i * static_cast<size_t>( rDesc.nWidth * rDesc.nHeight * rDesc.);
	}

	DXDevice.createTexture2D( &textureDesc, subresources, reinterpret_cast<ID3D11Texture2D **>( m_pTexture.GetAddressOf() ) );
}

void SIRD3D11Texture::createTexture2D( const SIRRenderTextureDesc& rDesc ) noexcept
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	D3D11_TEXTURE2D_DESC textureDesc{};
	textureDesc.Width = rDesc.nWidth;
	textureDesc.Height = rDesc.nHeight;
	textureDesc.SampleDesc.Count = rDesc.nMultisampleSamples;
	textureDesc.SampleDesc.Quality = 0;
	textureDesc.ArraySize = rDesc.nArrayLayers;
	textureDesc.MipLevels = rDesc.nMipCount;
	textureDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ | D3D11_CPU_ACCESS_WRITE;
	textureDesc.Usage = D3D11_USAGE_DYNAMIC;
	textureDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

	D3D11_SUBRESOURCE_DATA subresource{};
	subresource.pSysMem = rDesc.data.data();
	subresource.SysMemPitch = rDesc.data.size();

	DXDevice.createTexture2D( &textureDesc, &subresource, reinterpret_cast<ID3D11Texture2D **>( m_pTexture.GetAddressOf() ) );
}

void SIRD3D11Texture::createTexture3D( const SIRRenderTextureDesc& rDesc ) noexcept
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	D3D11_TEXTURE3D_DESC textureDesc{};
	textureDesc.Width = rDesc.nWidth;
	textureDesc.Height = rDesc.nHeight;
	textureDesc.MipLevels = rDesc.nMipCount;
	textureDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ | D3D11_CPU_ACCESS_WRITE;
	textureDesc.Usage = D3D11_USAGE_DYNAMIC;
	textureDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

	D3D11_SUBRESOURCE_DATA subresource{};
	subresource.pSysMem = rDesc.data.data();
	subresource.SysMemPitch = rDesc.data.size();

	DXDevice.createTexture3D( &textureDesc, &subresource, reinterpret_cast<ID3D11Texture3D **>( m_pTexture.GetAddressOf() ) );
}
