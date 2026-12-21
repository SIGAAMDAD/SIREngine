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

#ifndef __SIR_RENDER_SAMPLER_H__
#define __SIR_RENDER_SAMPLER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "../SIRRenderResource.h"

/**
 * @brief
 */
class SIRRenderSampler : public SIRRenderResource
{
public:
	SIRRenderSampler( const SIRRenderSampler& ) noexcept = delete;
	SIRRenderSampler( SIRRenderSampler&& ) noexcept = delete;
	~SIRRenderSampler() noexcept override = default;

	SIRRenderSampler& operator=( const SIRRenderSampler& ) noexcept = delete;
	SIRRenderSampler& operator=( SIRRenderSampler&& ) noexcept = delete;

	virtual void setMinFilter( const SIRRenderTextureFilter eMinFilter ) noexcept = 0;
	virtual void setMagFilter( const SIRRenderTextureFilter eMagFilter ) noexcept = 0;
	virtual void setMinLOD( const float fMinLOD ) noexcept = 0;
	virtual void setMaxLOD( const float fMaxLOD ) noexcept = 0;
	virtual void setLODBias( const float fLODBias ) noexcept = 0;
	virtual void setAddressModeU( const SIRRenderAddressMode eAddressMode ) noexcept = 0;
	virtual void setAddressModeV( const SIRRenderAddressMode eAddressMode ) noexcept = 0;
	virtual void setAddressModeW( const SIRRenderAddressMode eAddressMode ) noexcept = 0;
	virtual void setMaxAnisotropy( const uint8_t nMaxAnisotropy ) noexcept = 0;
	virtual void setCompareOp( const SIRRenderCompareOp eCompareOp ) noexcept = 0;
	virtual void setBorderColor( const uint8_t nBorderColor ) noexcept = 0;

	SIR_NODISCARD constexpr const SIRRenderTextureFilter getMinFilter( void ) const noexcept;
	SIR_NODISCARD constexpr const SIRRenderFilter getMagFilter( void ) const noexcept;
	SIR_NODISCARD constexpr const float getMinLOD( void ) const noexcept;
	SIR_NODISCARD constexpr const float getMaxLOD( void ) const noexcept;
	SIR_NODISCARD constexpr const float getLODBias( void ) const noexcept;
	SIR_NODISCARD constexpr const SIRRenderAddressMode getAddressModeU( void ) const noexcept;
	SIR_NODISCARD constexpr const SIRRenderAddressMode getAddressModeV( void ) const noexcept;
	SIR_NODISCARD constexpr const SIRRenderAddressMode getAddressModeW( void ) const noexcept;
	SIR_NODISCARD constexpr const uint8_t getMaxAnisotropy( void ) const noexcept;
	SIR_NODISCARD constexpr const SIRRenderCompareOp getCompareOp( void ) const noexcept;
	SIR_NODISCARD constexpr const uint8_t getBorderColor( void ) const noexcept;

protected:
	explicit SIRRenderSampler( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderSamplerDesc& rDesc ) noexcept
		: SIRRenderResource( pDevice ),
		  m_Config( rDesc )
	{
	}

	const SIRRenderSamplerDesc m_Config;
};

SIR_FORCEINLINE constexpr const SIRRenderTextureFilter SIRRenderSampler::getMinFilter( void ) const noexcept
{
	return m_Config.eMinFilter;
}

SIR_FORCEINLINE constexpr const SIRRenderFilter SIRRenderSampler::getMagFilter( void ) const noexcept
{
	return m_Config.eMagFilter;
}

SIR_FORCEINLINE constexpr const float SIRRenderSampler::getMinLOD( void ) const noexcept
{
	return m_Config.fMinLOD;
}

SIR_FORCEINLINE constexpr const float SIRRenderSampler::getMaxLOD( void ) const noexcept
{
	return m_Config.fMaxLOD;
}

SIR_FORCEINLINE constexpr const float SIRRenderSampler::getLODBias( void ) const noexcept
{
	return m_Config.fLODBias;
}

SIR_FORCEINLINE constexpr const SIRRenderAddressMode SIRRenderSampler::getAddressModeU( void ) const noexcept
{
	return m_Config.eAddressU;
}

SIR_FORCEINLINE constexpr const SIRRenderAddressMode SIRRenderSampler::getAddressModeV( void ) const noexcept
{
	return m_Config.eAddressV;
}

SIR_FORCEINLINE constexpr const SIRRenderAddressMode SIRRenderSampler::getAddressModeW( void ) const noexcept
{
	return m_Config.eAddressW;
}

SIR_FORCEINLINE constexpr const uint8_t SIRRenderSampler::getMaxAnisotropy( void ) const noexcept
{
	return m_Config.nMaxAnisotropy;
}

SIR_FORCEINLINE constexpr const SIRRenderCompareOp SIRRenderSampler::getCompareOp( void ) const noexcept
{
	return m_Config.eCompareOp;
}

SIR_FORCEINLINE constexpr const uint8_t SIRRenderSampler::getBorderColor( void ) const noexcept
{
	return m_Config.nBorderColor;
}

#endif // __SIR_RENDER_SAMPLER_H__
