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

#ifndef __SIR_RENDER_FIXED_FUNCTION_RESOURCES_H__
#define __SIR_RENDER_FIXED_FUNCTION_RESOURCES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRFixedFunctionRenderTypes.h"
#include <Core/Memory/Pointers/SIRSharedPtr.h>
#include <Resources/SIRResourcePtr.h>
#include <Resources/SIRResourceReadPtr.h>

template <typename T>
class SIRResourceWritePtr;

class SIRFixedFunctionRenderDevice;

class SIRRenderFixedResource
{
public:
	SIRRenderFixedResource( const SIRRenderFixedResource& rOther ) = delete;
	SIRRenderFixedResource& operator=( const SIRRenderFixedResource& rOther ) = delete;
	virtual ~SIRRenderFixedResource() noexcept = default;

	const SIRSharedPtr<SIRFixedFunctionRenderDevice>& getDevice( void ) const noexcept
	{
		return m_pDevice;
	}

	virtual bool isValid( void ) const noexcept = 0;

protected:
	explicit SIRRenderFixedResource( const SIRSharedPtr<SIRFixedFunctionRenderDevice>& pDevice ) noexcept
		: m_pDevice( pDevice )
	{
	}

private:
	SIRSharedPtr<SIRFixedFunctionRenderDevice> m_pDevice;
};

class SIRRenderFixedStorageBuffer : public SIRRenderFixedResource
{
public:
	const SIRRenderFixedBufferDesc& getDescription( void ) const noexcept
	{
		return m_Desc;
	}

protected:
	SIRRenderFixedStorageBuffer( const SIRSharedPtr<SIRFixedFunctionRenderDevice>& pDevice, const SIRRenderFixedBufferDesc& rDesc ) noexcept
		: SIRRenderFixedResource( pDevice ),
		  m_Desc( rDesc )
	{
	}

private:
	const SIRRenderFixedBufferDesc m_Desc;
};

class SIRRenderFixedTexture : public SIRRenderFixedResource
{
public:
	const SIRRenderFixedTextureDesc& getDescription( void ) const noexcept
	{
		return m_Desc;
	}

protected:
	SIRRenderFixedTexture( const SIRSharedPtr<SIRFixedFunctionRenderDevice>& pDevice, const SIRRenderFixedTextureDesc& rDesc ) noexcept
		: SIRRenderFixedResource( pDevice ),
		  m_Desc( rDesc )
	{
	}

private:
	const SIRRenderFixedTextureDesc m_Desc;
};

// Optional native single-color render target with matching optional depth/stencil.
// Owns its color resource reference; no framebuffer-copy fallback.
class SIRRenderFixedTarget : public SIRRenderFixedResource
{
public:
	virtual const SIRResourcePtr<SIRRenderFixedTexture>& getColorTexture( void ) const noexcept = 0;
	virtual SIRRenderFixedDrawableInfo getDescription( void ) const noexcept = 0;

protected:
	explicit SIRRenderFixedTarget( const SIRSharedPtr<SIRFixedFunctionRenderDevice>& pDevice ) noexcept
		: SIRRenderFixedResource( pDevice )
	{
	}
};

class SIRRenderFixedQuery : public SIRRenderFixedResource
{
protected:
	explicit SIRRenderFixedQuery( const SIRSharedPtr<SIRFixedFunctionRenderDevice>& pDevice ) noexcept
		: SIRRenderFixedResource( pDevice )
	{
	}
};

#endif // __SIR_RENDER_FIXED_FUNCTION_RESOURCES_H__
