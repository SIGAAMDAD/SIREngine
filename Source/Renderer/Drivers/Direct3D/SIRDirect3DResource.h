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

#ifndef __SIR_DIRECT3D_RESOURCE_H__
#define __SIR_DIRECT3D_RESOURCE_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRDirect3DShared.h"
#include <Renderer/RHI/SIRRenderResource.h>

/**
 * @brief A base class for a Microsoft COM Object resource within the DirectX runtime.
 */
template<typename TResource>
class SIRDirect3DResource : public SIRRenderResource
{
public:
	SIRDirect3DResource( const SIRDirect3DResource& ) noexcept = delete;
	SIRDirect3DResource( SIRDirect3DResource&& ) noexcept = delete;
	~SIRDirect3DResource() noexcept override = default;

	SIRDirect3DResource& operator=( const SIRDirect3DResource& ) noexcept = delete;
	SIRDirect3DResource& operator=( SIRDirect3DResource&& ) noexcept = delete;

	SIR_NODISCARD TResource *getNative( void ) noexcept;
	SIR_NODISCARD bool isValid( void ) const noexcept;

protected:
	explicit SIRDirect3DResource( const SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept
		: SIRRenderResource( pDevice )
	{
	}

	Microsoft::WRL::ComPtr<TResource> m_pResource;
};

template<typename TResource>
SIR_FORCEINLINE TResource *SIRDirect3DResource<TResource>::getNative( void ) noexcept
{
	return m_pResource.Get();
}

template<typename TResource>
SIR_FORCEINLINE bool SIRDirect3DResource<TResource>::isValid( void ) const noexcept
{
	return m_pResource.Get() != nullptr;
}

#endif // __SIR_DIRECT3D_RESOURCE_H__
