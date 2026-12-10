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

#ifndef __SIRADVANCED_RENDER_DEVICE_H__
#define __SIRADVANCED_RENDER_DEVICE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderForwardDeclarations.h"
#include "../../Common/SIRRenderDevice.h"

#include "../Types/SIRAdvancedRenderTypes.h"
#include "../Types/SIRRenderCommandTypes.h"
#include "../../Common/Types/SIRRenderAdvancedExtensions.h"
#include "../Pipeline/SIRRenderBindingSet.h"
#include "../../Common/Types/SIRRenderOperations.h"
#include <Core/Containers/Sequences/SIRVector.h>

class SIRAdvancedRenderDevice : public SIRRenderDevice
{
public:
	// Ordered submission endpoints. Roles may share one endpoint (OpenGL context replay).
	// Null means that role is unavailable; independent execution is a separate capability.
	virtual SIRRenderQueue *getQueue( SIRRenderQueueType eType ) noexcept = 0;

	// Shared resource factories are inherited from SIRRenderDevice.
	virtual SIRRenderMemoryAllocator& getMemoryAllocator( void ) noexcept = 0;

	SIRRenderDeviceOperations getOperations( void ) const noexcept
	{
		return m_eOperations;
	}

	SIRRenderCommandSupport getCommandSupport( uint32_t nProfile, SIRRenderCommandOp eOperation ) const noexcept;
	SIRRenderResult createGlobalBuffer( const SIRRenderGlobalBufferDesc& rDesc, SIRResourcePtr<SIRRenderGlobalBuffer>& pOut ) noexcept;
	virtual SIRRenderResult createPresentation(
		const SIRResourceReadPtr<SIRRenderSurface>& pSurface,
		const SIRRenderPresentationDesc& rDesc,
		SIRResourcePtr<SIRRenderPresentation>& pOut
	) noexcept = 0;
	virtual SIRRenderResult createGraphicsPipeline(
		const SIRRenderGraphicsPipelineDesc& rDesc,
		const SIRResourceReadPtr<SIRRenderShaderProgram>& pProgram,
		const SIRResourceReadPtr<SIRRenderBindingLayout>& pLayout,
		SIRResourcePtr<SIRRenderRasterPipeline>& pOut
	) noexcept = 0;
	virtual SIRRenderResult createComputePipeline(
		const SIRRenderComputePipelineDesc& rDesc,
		const SIRResourceReadPtr<SIRRenderShaderProgram>& pProgram,
		const SIRResourceReadPtr<SIRRenderBindingLayout>& pLayout,
		SIRResourcePtr<SIRRenderPipeline>& pOut
	) noexcept = 0;
	virtual SIRRenderResult createBindingLayout( const SIRRenderBindingLayoutDesc& rDesc, SIRResourcePtr<SIRRenderBindingLayout>& pOut ) noexcept = 0;
	virtual SIRRenderResult createBindingSet(
		const SIRResourceReadPtr<SIRRenderBindingLayout>& pLayout,
		const SIRRenderBindingSet::Bindings& rBindings,
		SIRResourcePtr<SIRRenderBindingSet>& pOut
	) noexcept = 0;
	virtual SIRRenderResult createTimelineSynchronization( uint64_t nInitialValue, SIRResourcePtr<SIRRenderTimelineSynchronization>& pOut ) noexcept = 0;
	virtual SIRRenderResult createBinarySynchronization( SIRResourcePtr<SIRRenderBinarySynchronization>& pOut ) noexcept = 0;
	virtual SIRRenderResult createQueryPool( const SIRRenderQueryPoolDesc& rDesc, SIRResourcePtr<SIRRenderQueryPool>& pOut ) noexcept = 0;
	virtual SIRRenderResult createSwapchain(
		const SIRResourceReadPtr<SIRRenderSurface>& pSurface,
		const SIRRenderPresentationDesc& rDesc,
		SIRResourcePtr<SIRRenderSwapchain>& pOut
	) noexcept = 0;

	// Queries native build sizes and creates acceleration structure storage.
	virtual SIRRenderResult queryAccelerationBuildSizes(
		const SIRRenderAccelerationBuild& rBuild [[maybe_unused]],
		SIRRenderAccelerationBuildSizes& rSizes [[maybe_unused]]
	) const noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult createAccelerationStructure(
		const SIRRenderAccelerationStructureDesc& rDesc [[maybe_unused]],
		SIRResourcePtr<SIRRenderAccelerationStructure>& pOut [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Creates native mesh/task pipelines where the actual shader stages are supported.
	virtual SIRRenderResult queryMeshLimits( SIRRenderMeshLimits& rLimits [[maybe_unused]] ) const noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult createMeshPipeline(
		const SIRRenderMeshPipelineDesc& rDesc [[maybe_unused]],
		SIRSpan<const SIRResourcePtr<SIRRenderShader>> shaders [[maybe_unused]],
		const SIRResourceReadPtr<SIRRenderBindingLayout>& pLayout [[maybe_unused]],
		SIRResourcePtr<SIRRenderPipeline>& pOut [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Creates native ray pipelines and their pipeline-local shader binding tables.
	virtual SIRRenderResult createRayTracingPipeline(
		const SIRRenderRayTracingPipelineDesc& rDesc [[maybe_unused]],
		SIRSpan<const SIRResourcePtr<SIRRenderShader>> shaders [[maybe_unused]],
		const SIRResourceReadPtr<SIRRenderBindingLayout>& pLayout [[maybe_unused]],
		SIRResourcePtr<SIRRenderPipeline>& pOut [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult createShaderBindingTable(
		const SIRResourceReadPtr<SIRRenderPipeline>& pPipeline [[maybe_unused]],
		const SIRRenderShaderTableDesc& rDesc [[maybe_unused]],
		SIRResourcePtr<SIRRenderShaderBindingTable>& pOut [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Creates a single complete binding set containing acceleration structures without adding an advanced pointer to every ordinary binding.
	// Validate the complete immutable group, including non-overlap of ordinary and acceleration slots.
	virtual SIRRenderResult createAccelerationBindingSet(
		const SIRResourceReadPtr<SIRRenderBindingLayout>& pLayout [[maybe_unused]],
		const SIRRenderBindingSet::Bindings& rBindings [[maybe_unused]],
		SIRResourcePtr<SIRRenderBindingSet>& pOut [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

protected:
	SIRRenderResult waitNativeIdle( void ) noexcept override = 0;

	SIRAdvancedRenderDevice( SIRResourceGraph& rGraph, SIRRenderBackend eBackend, const sirContainerAllocator_t& rHostAllocator ) noexcept
		: SIRRenderDevice( rGraph, eBackend, SIRPipelineEra::Advanced, rHostAllocator ),
		  m_CommandProfiles( getHostAllocator() )
	{
	}

	SIRRenderResult registerCommandProfile( const SIRRenderCommandProfile& rProfile, uint32_t& rIndex ) noexcept;

	void setOperations( SIRRenderDeviceOperations eOperations ) noexcept
	{
		m_eOperations = eOperations;
	}

	void resetTierState( void ) noexcept override
	{
		m_CommandProfiles.clear();
		m_eOperations = {};
	}

	SIRRenderResult createNativeBuffer( const SIRRenderBufferDesc& rDesc, SIRResourcePtr<SIRRenderStorageBuffer>& pOut ) noexcept final;
	SIRRenderResult createNativeVertexBuffer( const SIRRenderBufferDesc& rDesc, SIRResourcePtr<SIRRenderVertexBuffer>& pOut ) noexcept final;
	SIRRenderResult createNativeIndexBuffer(
		const SIRRenderBufferDesc& rDesc,
		SIRRenderIndexType eType,
		SIRResourcePtr<SIRRenderIndexBuffer>& pOut
	) noexcept final;
	SIRRenderResult createNativeTexture( const SIRRenderTextureDesc& rDesc, SIRResourcePtr<SIRRenderTexture>& pOut ) noexcept final;
	virtual SIRRenderResult createNativeGlobalBuffer( const SIRRenderGlobalBufferDesc& rDesc, SIRResourcePtr<SIRRenderGlobalBuffer>& pOut ) noexcept = 0;

private:
	SIRVector<SIRRenderCommandProfile, SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_EXACT> m_CommandProfiles;
	SIRRenderDeviceOperations m_eOperations{};
};

#endif // __SIRADVANCED_RENDER_DEVICE_H__
