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

#ifndef __SIRRENDER_COMMAND_CONTEXT_H__
#define __SIRRENDER_COMMAND_CONTEXT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Device/SIRRenderForwardDeclarations.h"
#include "../../Common/SIRRenderTransferContext.h"

#include "../Types/SIRAdvancedRenderTypes.h"
#include "../../Common/Types/SIRRenderPipelineTypes.h"
#include "../../Common/Types/SIRRenderAdvancedExtensions.h"
#include "../Pipeline/SIRRenderBindingSet.h"
#include "../../Common/Types/SIRRenderCommonExtensions.h"
#include "../Types/SIRRenderOptionalCommandTypes.h"

class SIRRenderCommandContext : public SIRRenderTransferContext
{
public:
	const SIRRenderRasterPipeline *getBoundRasterPipeline( void ) const noexcept
	{
		return m_pBoundPipeline;
	}

	// Availability belongs to the exact command stream, not just its device. Transfer-only and
	// present-only objects must never advertise graphics commands. Check operand-specific limits too.
	SIRRenderCommandSupport getSupport( SIRRenderCommandOp eOperation ) const noexcept;

	// Explicit binding and compute commands share the recording context.
	virtual SIRRenderResult bindBindings( const SIRResourceReadPtr<SIRRenderBindingSet>& pBindings [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult setConstants( const SIRRenderConstantCommand& rConstants [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Binds and dispatches an ordinary compute pipeline. Indirect dispatch is a separate capability.
	virtual SIRRenderResult bindComputePipeline( const SIRResourceReadPtr<SIRRenderPipeline>& pPipeline [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult dispatch( const SIRRenderDispatchArguments& rDispatch [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Consumes GPU-visible dispatch arguments without implicit readback.
	virtual SIRRenderResult dispatchIndirect(
		const SIRResourceReadPtr<SIRRenderStorageBuffer>& pArguments [[maybe_unused]],
		uint64_t nOffsetBytes [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Direct resource binding replaces a complete selected layout group; capture transient descriptor data for deferred execution.
	virtual SIRRenderResult bindResources( const SIRRenderBindingSet::Bindings& rBindings [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Binds actual stream-output/transform-feedback destinations. The pipeline defines output layout and capture mode.
	virtual SIRRenderResult bindStreamOutput(
		uint32_t nSlot [[maybe_unused]],
		const SIRResourceReadPtr<SIRRenderStorageBuffer>& pBuffer [[maybe_unused]],
		const SIRRenderBufferRange& rRange [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult beginStreamOutput( void ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult endStreamOutput( void ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Ordered graphics operations. Transfer-only and compute-only contexts need not implement rasterization.
	// Empty draw batches are no-ops; nonempty batches stop at first failure. Batch semantics equal
	// consecutive direct draws, including shader-visible draw identity and side effects.
	// Borrowed active target, or null outside a render scope.
	const SIRRenderFramebuffer *getActiveRenderPass( void ) const noexcept
	{
		return m_pActivePass;
	}

	virtual SIRRenderResult beginRenderPass(
		const SIRResourceReadPtr<SIRRenderFramebuffer>& pPass [[maybe_unused]],
		const SIRRenderRenderPassDesc& rDesc [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult endRenderPass( void ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult clearAttachment( const SIRRenderAttachmentClearDesc& rClear [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult bindPipeline( const SIRResourceReadPtr<SIRRenderRasterPipeline>& pPipeline [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult bindVertexBuffer(
		const SIRResourceReadPtr<SIRRenderStorageBuffer>& pBuffer [[maybe_unused]],
		const SIRRenderVertexBufferBind& rBinding [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult bindVertexBuffer(
		const SIRResourceReadPtr<SIRRenderVertexBuffer>& pBuffer [[maybe_unused]],
		const SIRRenderVertexBufferBind& rBinding [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult bindIndexBuffer(
		const SIRResourceReadPtr<SIRRenderIndexBuffer>& pBuffer [[maybe_unused]],
		uint64_t nOffsetBytes [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult bindIndexBuffer(
		const SIRResourceReadPtr<SIRRenderStorageBuffer>& pBuffer [[maybe_unused]],
		const SIRRenderIndexBufferBind& rBinding [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult setViewport( const SIRRenderViewport& rViewport [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult draw( const SIRRenderDrawArguments& rDraw [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult drawIndexed( const SIRRenderDrawIndexedArguments& rDraw [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult setScissor( const SIRRenderRect& rScissor [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult disableScissor( void ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Binds independent vertex streams atomically at the logical state boundary; legacy repacking requires accessible source bytes and compatible layout.
	struct VertexOperand
	{
		SIRResourceReadPtr<SIRRenderStorageBuffer> pBuffer;
		SIRRenderVertexBufferBind binding;
	};

	virtual SIRRenderResult bindVertexBuffers( SIRSpan<const VertexOperand> bindings [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Consumes GPU-visible direct/count-independent indirect arguments; unsupported argument combinations are rejected.
	virtual SIRRenderResult drawIndirect(
		const SIRResourceReadPtr<SIRRenderStorageBuffer>& pArguments [[maybe_unused]],
		const SIRRenderIndirectArguments& rArguments [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Consumes a GPU-written count buffer and argument buffer without CPU readback or arbitrary upper-bound draws.
	virtual SIRRenderResult drawCountedIndirect(
		const SIRResourceReadPtr<SIRRenderStorageBuffer>& pArguments [[maybe_unused]],
		const SIRResourceReadPtr<SIRRenderStorageBuffer>& pCount [[maybe_unused]],
		const SIRRenderIndirectArguments& rArguments [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Draws from a previously captured native GPU-produced primitive/vertex count.
	virtual SIRRenderResult drawAuto(
		const SIRResourceReadPtr<SIRRenderStorageBuffer>& pStreamOutputBuffer [[maybe_unused]],
		uint64_t nOffsetBytes [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Explicit producer-to-consumer dependency. Stage/range widening is legal only when
	// it preserves results. Advanced requires this operation for its supported resources.
	virtual SIRRenderResult barrier( const SIRRenderResource *pResource [[maybe_unused]], const SIRRenderBarrier& rBarrier [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Transitions between resources sharing physical memory; logical non-overlapping suballocations do not need alias barriers.
	virtual SIRRenderResult aliasingBarrier( const SIRRenderResource& rBefore [[maybe_unused]], const SIRRenderResource& rAfter [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Replaces the scissor array without changing viewport mapping or draw identity.
	virtual SIRRenderResult setScissors( SIRSpan<const SIRRenderRect> scissors [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Replaces the viewport array; never emulated by replaying side-effecting draws.
	virtual SIRRenderResult setViewports( SIRSpan<const SIRRenderViewport> viewports [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Clears the requested rectangle while preserving all pixels outside it and honoring the requested attachment aspects.
	virtual SIRRenderResult clearAttachmentRegion( const SIRRenderPartialClearDesc& rClear [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Optional diagnostic annotation stream; does not change rendering behavior.
	virtual SIRRenderResult beginDebugRegion( const SIRRenderDebugMarker& rMarker [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult insertDebugMarker( const SIRRenderDebugMarker& rMarker [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult endDebugRegion( void ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// GPU conditional execution from an actual supported query result.
	virtual SIRRenderResult setPredication(
		const SIRResourceReadPtr<SIRRenderQueryPool>& pPool [[maybe_unused]],
		uint32_t nQuery [[maybe_unused]],
		SIRRenderPredicateMode eMode [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult disablePredication( void ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// GPU conditional execution from a buffer predicate with native alignment and width requirements.
	virtual SIRRenderResult setPredication(
		const SIRResourceReadPtr<SIRRenderStorageBuffer>& pBuffer [[maybe_unused]],
		uint64_t nOffsetBytes [[maybe_unused]],
		SIRRenderPredicateMode eMode [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Native queue-family release/acquire on the actual source/destination queues. Requires matching resource range and separate execution dependencies.
	virtual SIRRenderResult transferOwnership(
		const SIRRenderResource& rResource [[maybe_unused]],
		const SIRRenderBarrier& rBarrier [[maybe_unused]],
		const SIRRenderQueue& rSource [[maybe_unused]],
		const SIRRenderQueue& rDestination [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Binds and dispatches mesh pipelines; indirect mesh dispatch is independently negotiated.
	virtual SIRRenderResult bindMeshPipeline( const SIRResourceReadPtr<SIRRenderPipeline>& pPipeline [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult dispatchMesh( const SIRRenderDispatchArguments& rDispatch [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Consumes native GPU-visible mesh dispatch arguments.
	virtual SIRRenderResult dispatchMeshIndirect(
		const SIRResourceReadPtr<SIRRenderStorageBuffer>& pArguments [[maybe_unused]],
		uint64_t nOffsetBytes [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Binds and executes a native ray pipeline with a compatible shader binding table.
	virtual SIRRenderResult bindRayTracingPipeline( const SIRResourceReadPtr<SIRRenderPipeline>& pPipeline [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult traceRays(
		const SIRResourceReadPtr<SIRRenderShaderBindingTable>& pTable [[maybe_unused]],
		const SIRRenderTraceRaysArguments& rArguments [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Sequential fallback preserves the issued prefix if any draw fails.
	virtual SIRRenderResult drawBatch( SIRSpan<const SIRRenderDrawArguments> draws ) noexcept;
	virtual SIRRenderResult drawIndexedBatch( SIRSpan<const SIRRenderDrawIndexedArguments> draws ) noexcept;

protected:
	bool isTransferScopeAvailable( void ) const noexcept override
	{
		return getActiveRenderPass() == nullptr;
	}

	bool supportsTransfer( SIRRenderCommandOp eOperation ) const noexcept override;

	explicit SIRRenderCommandContext( const SIRSharedPtr<SIRRenderDevice>& pDevice, uint32_t nProfile = UINT32_MAX, bool bCanIssue = true ) noexcept
		: SIRRenderTransferContext( pDevice, bCanIssue ),
		  m_nProfile( nProfile )
	{
	}

	// Commit only after successful native operation; GRDG retains the exact representation.
	void setActiveRenderPass( const SIRRenderFramebuffer *pPass ) noexcept
	{
		m_pActivePass = pPass;
	}

	void setBoundRasterPipeline( const SIRRenderRasterPipeline *pPipeline ) noexcept
	{
		m_pBoundPipeline = pPipeline;
	}

	void clearCommandState( void ) noexcept
	{
		m_pActivePass = nullptr;
		m_pBoundPipeline = nullptr;
	}

private:
	const uint32_t m_nProfile;
	const SIRRenderFramebuffer *m_pActivePass{};
	const SIRRenderRasterPipeline *m_pBoundPipeline{};
};

#endif // __SIRRENDER_COMMAND_CONTEXT_H__
