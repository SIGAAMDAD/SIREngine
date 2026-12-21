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

#ifndef __SIR_RENDER_FRAME_TYPES_H__
#define __SIR_RENDER_FRAME_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

constexpr uint16_t SIR_RENDER_FRAME_INVALID = UINT16_MAX;
constexpr uint32_t SIR_RENDER_FRAME_MAX_PASSES = 32;
constexpr uint32_t SIR_RENDER_FRAME_MAX_RESOURCES = 64;
constexpr uint32_t SIR_RENDER_FRAME_MAX_VERSIONS = 128;
constexpr uint32_t SIR_RENDER_FRAME_MAX_ACCESSES = 256;
constexpr uint32_t SIR_RENDER_FRAME_MAX_ATTACHMENTS = 9;
constexpr uint32_t SIR_RENDER_FRAME_MAX_INSTRUCTIONS = SIR_RENDER_FRAME_MAX_ACCESSES + 3 * SIR_RENDER_FRAME_MAX_PASSES + 5 * SIR_RENDER_FRAME_MAX_RESOURCES;
using SIRRenderFrameHandle = uint16_t;

// Format IDs and allocation compatibility keys are supplied by the RHI.
// The graph does not invent native format compatibility rules.
enum class SIRRenderFrameAspect : uint8_t
{
	Color = 1,
	Depth = 2,
	Stencil = 4,
	DepthStencil = 6
};

enum class SIRRenderFrameUsage : uint32_t
{
	ShaderRead = 1U << 0,
	StorageRead = 1U << 1,
	StorageWrite = 1U << 2,
	ColorAttachment = 1U << 3,
	DepthAttachment = 1U << 4,
	TransferSource = 1U << 5,
	TransferDestination = 1U << 6,
	ResolveSource = 1U << 7,
	ResolveDestination = 1U << 8,
	Present = 1U << 9
};

struct SIRRenderFrameTextureDesc
{
	uint32_t m_nFormat = 0;
	uint32_t m_nWidth = 0;
	uint32_t m_nHeight = 0;
	uint16_t m_nLayers = 1;
	uint16_t m_nMipLevels = 1;
	uint8_t m_nSamples = 1;
	SIRRenderFrameAspect m_eAspect = SIRRenderFrameAspect::Color;
};

struct SIRRenderFrameSubresource
{
	uint16_t m_iMip = 0;
	uint16_t m_iLayer = 0;
};

enum class SIRRenderFrameLoad : uint8_t
{
	Discard,
	Clear,
	Preserve
};

struct SIRRenderFrameAttachment
{
	SIRRenderFrameSubresource m_range;
	SIRRenderFrameLoad m_eLoad = SIRRenderFrameLoad::Discard;
	float m_szClear[4] = {};
	uint32_t m_nClearStencil = 0;
};

enum class SIRRenderFrameTransfer : uint8_t
{
	Copy,
	Blit,
	Resolve,
	Convert,
	GenerateMipmaps
};

enum class SIRRenderFrameFilter : uint8_t
{
	Nearest,
	Linear
};

struct SIRRenderFrameTransferDesc
{
	SIRRenderFrameTransfer m_eOperation = SIRRenderFrameTransfer::Copy;
	SIRRenderFrameFilter m_eFilter = SIRRenderFrameFilter::Nearest;
	SIRRenderFrameSubresource m_source;
	SIRRenderFrameSubresource m_destination;
	// Custom conversion and resolve semantics must be identified explicitly.
	uint32_t m_nShaderOperation = 0;
	// Explicit permission to retarget the producer attachment.
	bool m_bAllowRetarget = false;
};

enum class SIRRenderFrameTransferMethod : uint8_t
{
	None,
	ForwardResource,
	ForwardSubresource,
	AttachmentResolve,
	NativeResolve,
	NativeCopy,
	NativeBlit,
	GraphicsShader,
	ComputeShader
};

struct SIRRenderFrameTransferPlan
{
	SIRRenderFrameTransferDesc m_desc;
	uint16_t m_iSource = SIR_RENDER_FRAME_INVALID;
	uint16_t m_iDestination = SIR_RENDER_FRAME_INVALID;
	uint16_t m_iProducer = SIR_RENDER_FRAME_INVALID;
	SIRRenderFrameTransferMethod m_eMethod = SIRRenderFrameTransferMethod::None;
};

// Pure backend capability/cost query. UINT64_MAX rejects a method; otherwise
// costs are comparable within this query. Shader methods must implement the
// exact requested semantics. No GPU operations are issued during compilation.
struct SIRRenderFrameTransferQuery
{
	SIRRenderFrameTransferPlan m_transfer;
	SIRRenderFrameTextureDesc m_source;
	SIRRenderFrameTextureDesc m_destination;
	uint32_t m_nSourceUsage = 0;
	uint32_t m_nDestinationUsage = 0;
};

using SIRRenderFrameTransferScore = uint64_t ( * )( const SIRRenderFrameTransferQuery& rQuery, SIRRenderFrameTransferMethod eMethod, void *pData ) noexcept;

class SIRRenderFrameGraph;
using SIRRenderFramePlanValidate = bool ( * )( const SIRRenderFrameGraph& rGraph, void *pData ) noexcept;

struct SIRRenderFrameCapabilities
{
	SIRRenderFrameTransferScore m_pScore = nullptr;
	void *m_pData = nullptr;
	bool m_bRenderingScopes = false;
	bool m_bFuseScopes = false;
	bool m_bForwardResources = false;
	bool m_bForwardSubresources = false;
	// Optional final capability validation.
	SIRRenderFramePlanValidate m_pValidatePlan = nullptr;
	// The provider supports compute-only recording, cross-queue synchronization,
	// compatible queue sharing and a graphics completion joined with compute.
	bool m_bAsyncCompute = false;
	// Track exact mip/layer states for roots whose every access is explicit.
	bool m_bSubresourceBarriers = false;
};

enum class SIRRenderFrameQueuePreference : uint8_t
{
	Graphics,
	AsyncCompute
};

// A queue segment owns a complete rendering scope or one standalone pass.
// Wait/signal values are relative to this frame, not native fence values.
struct SIRRenderFrameQueueBatch
{
	uint16_t m_iFirstInstruction = 0;
	uint16_t m_nInstructions = 0;
	uint16_t m_iFirstPass = SIR_RENDER_FRAME_INVALID;
	uint16_t m_iLastPass = SIR_RENDER_FRAME_INVALID;
	uint16_t m_nWait = 0;
	uint16_t m_nSignal = 0;
	SIRRenderFrameQueuePreference m_eQueue = SIRRenderFrameQueuePreference::Graphics;
};

struct SIRRenderFramePlanStats
{
	uint32_t m_nLivePasses = 0;
	uint32_t m_nScopes = 0;
	uint32_t m_nTransferCommands = 0;
	uint32_t m_nForwardedTransfers = 0;
	uint32_t m_nAttachmentResolves = 0;
	uint32_t m_nBarriers = 0;
	uint32_t m_nAliasBarriers = 0;
	uint32_t m_nSerialQueueFallbacks = 0;
	uint64_t m_nPlannedSlotBytes = 0;
	bool m_bSizeOverflow = false;
	uint32_t m_nAsyncPasses = 0;
	uint32_t m_nQueueWaits = 0;
	uint32_t m_nQueueSignals = 0;
	uint32_t m_nSubresourceBarriers = 0;
};

enum class SIRRenderFrameInstructionType : uint8_t
{
	AcquireTransient,
	AliasBarrier,
	Barrier,
	BeginRendering,
	ExecutePass,
	EndRendering,
	Transfer,
	ReleaseTransient,
	PreparePresent
};

struct SIRRenderFrameInstruction
{
	SIRRenderFrameInstructionType m_eType = SIRRenderFrameInstructionType::ExecutePass;
	uint16_t m_iPass = SIR_RENDER_FRAME_INVALID;
	uint16_t m_iResource = SIR_RENDER_FRAME_INVALID;
	// Barrier: optional index in graph.barrierRanges(); invalid = whole root.
	// Other instruction types retain their original argument semantics.
	uint16_t m_iArgument = SIR_RENDER_FRAME_INVALID;
	uint32_t m_nBeforeUsage = 0;
	uint32_t m_nAfterUsage = 0;
	bool m_bBeforeWrite = false;
	bool m_bAfterWrite = false;
	bool m_bBeforeRead = false;
	bool m_bAfterRead = false;
};

struct SIRRenderFrameScopeAttachment
{
	SIRRenderFrameAttachment m_attachment;
	uint16_t m_iResource = SIR_RENDER_FRAME_INVALID;
	uint16_t m_iResolvePass = SIR_RENDER_FRAME_INVALID;
	bool m_bStore = true;
};

struct SIRRenderFrameScope
{
	SIRRenderFrameScopeAttachment m_szAttachments[SIR_RENDER_FRAME_MAX_ATTACHMENTS];
	uint16_t m_iFirstPass = SIR_RENDER_FRAME_INVALID;
	uint16_t m_iLastPass = SIR_RENDER_FRAME_INVALID;
	uint16_t m_nAttachments = 0;
};

#endif // __SIR_RENDER_FRAME_TYPES_H__
