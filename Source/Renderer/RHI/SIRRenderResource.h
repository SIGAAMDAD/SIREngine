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

#ifndef __SIR_RENDER_RESOURCE_H__
#define __SIR_RENDER_RESOURCE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderDevice.h"

enum class SIRRenderResourceType : uint8_t
{
	/**
	 * Generic shader starage buffer. Can range with anything from cold static data to hot frame-based MiB allocations.
	 */
	StorageBuffer,

	/**
	 * Constants set buffer, usually either a uniform buffer, or a literal push constant. Small data.
	 */
	ConstantsBuffer,

	/**
	 * A traditional vertex buffer.
	 */
	VertexBuffer,

	/**
	 * A traditional index buffer.
	 */
	IndexBuffer,

	IndirectBuffer,

	TexelBuffer,

	ReadbackBuffer,

	QueryBuffer,

	Texture,

	RenderPass,

	ColorAttachment,

	DepthAttachment,

	Sampler,
};

/**
 * @brief A base class for all render resources.
*/
class SIRRenderResource
{
public:
	SIRRenderResource( const SIRRenderResource& ) noexcept = delete;
	SIRRenderResource( SIRRenderResource&& ) noexcept = delete;
	virtual ~SIRRenderResource() noexcept = default;

	SIRRenderResource& operator=( const SIRRenderResource& ) noexcept = delete;
	SIRRenderResource& operator=( SIRRenderResource&& ) noexcept = delete;

	template <typename TDevice>
	TDevice& getDevice( void ) noexcept;

	template <typename TDevice>
	const TDevice& getDevice( void ) const noexcept;

	constexpr uint64_t getDeviceGeneration( void ) const noexcept;

protected:
	explicit SIRRenderResource( const SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept
		: m_pDevice( pDevice )
	{
	}

	const SIRSharedPtr<SIRRenderDevice> m_pDevice;

	/**
	 * The generation of this resource's rendering device context.
	 */
	uint64_t m_nDeviceGeneration;
};

template <typename TDevice>
SIR_FORCEINLINE TDevice& SIRRenderResource::getDevice( void ) noexcept
{
	return static_cast<TDevice&>( *m_pDevice.get() );
}

template <typename TDevice>
SIR_FORCEINLINE const TDevice& SIRRenderResource::getDevice( void ) const noexcept
{
	return static_cast<const TDevice&>( *m_pDevice.get() );
}

SIR_FORCEINLINE constexpr uint64_t SIRRenderResource::getDeviceGeneration( void ) const noexcept
{
	return m_nDeviceGeneration;
}

#endif // __SIR_RENDER_RESOURCE_H__
