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

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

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
};

class SIRRenderCommandBuffer;
class SIRRenderBuffer;
class SIRRenderShader;
class SIRRenderProgram;
class SIRRenderRenderPass;
class SIRRenderRenderPassAttachment;
class SIRRenderTexture;
class SIRRenderPipeline;

class SIRRenderDevice
{
public:
	SIRRenderDevice( const SIRRenderDevice& ) noexcept = delete;
	SIRRenderDevice( SIRRenderDevice&& ) noexcept = delete;
	virtual ~SIRRenderDevice() noexcept;

	SIRRenderDevice& operator=( const SIRRenderDevice& ) noexcept = delete;
	SIRRenderDevice& operator=( SIRRenderDevice&& ) noexcept = delete;

	constexpr const SIRSharedPtr<SIRResourceGraph>& getGraph( void ) const noexcept;

	virtual SIRResourcePtr<SIRRenderBuffer> createBuffer( const SIRRenderBufferDesc& rDesc );

protected:
	explicit SIRRenderDevice( const SIRSharedPtr<SIRResourceGraph>& pGraph, const SIRRenderVersion& iVersion ) noexcept
		: m_pGraph( pGraph ),
		  m_DriverVersion( iVersion )
	{
	}

	SIRSharedPtr<SIRResourceGraph> m_pGraph;
	SIRResourcePtr<SIRRenderCommandBuffer> m_pCommandBuffer;

	const SIRRenderVersion m_DriverVersion;
	uint64_t m_nDeviceGeneration;
};

SIR_FORCEINLINE constexpr const SIRSharedPtr<SIRResourceGraph>& SIRRenderDevice::getGraph( void ) const noexcept
{
	return m_pGraph;
}

#endif // __SIR_RENDER_DEVICE_H__
