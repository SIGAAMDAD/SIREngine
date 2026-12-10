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

#ifndef __SIR_RENDER_OPERATIONS_H__
#define __SIR_RENDER_OPERATIONS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderTypes.h"

// Optional operation masks are per owning object, independent of creation extensions.
// A bit promises an implementation for supported operands; exact limits and modes still require validation.

enum class SIRRenderCommandOp : uint16_t
{
	Begin = 0,
	End = 1,
	Reset = 2,
	BeginRenderPass = 3,
	EndRenderPass = 5,
	ClearColorAttachment = 6,
	ClearDepthStencilAttachment = 7,
	ClearTexture = 8,
	UploadTexture = 9,
	DiscardResource = 10,
	UpdateBuffer = 11,
	GenerateMipmaps = 12,
	BindBindings = 17,
	BindVertexBuffers = 18,
	BindIndexBuffer = 19,
	BindStreamOutput = 20,
	SetViewport = 21,
	SetScissor = 22,
	SetConstants = 33,
	// Retired command ID 34 (legacy or queue-only).
	// Retired command ID 35 (legacy or queue-only).
	// Retired command ID 36 (legacy or queue-only).
	// Retired command ID 37 (legacy or queue-only).
	// Retired command ID 39 (legacy or queue-only).
	Draw = 40,
	DrawIndexed = 41,
	DrawIndirect = 42,
	DrawIndexedIndirect = 43,
	// Retired command ID 44 (legacy or queue-only).
	// Retired command ID 45 (legacy or queue-only).
	DrawAuto = 46,
	ExecuteSecondary = 47,
	Dispatch = 49,
	DispatchIndirect = 50,
	DispatchMesh = 51,
	DispatchMeshIndirect = 52,
	TraceRays = 54,
	BuildAccelerationStructure = 55,
	CopyAccelerationStructure = 56,
	CopyBuffer = 57,
	CopyTexture = 58,
	CopyBufferToTexture = 59,
	CopyTextureToBuffer = 60,
	BlitTexture = 61,
	ResolveTexture = 62,
	FillBuffer = 63,
	CopyBufferBatch = 64,
	CopyTextureBatch = 65,
	FillBuffersBatch = 66,
	ResolveTextureBatch = 67,
	ResolveQueriesBatch = 68,
	ClearTextureBatch = 69,
	Barrier = 71,
	BeginQuery = 76,
	EndQuery = 77,
	WriteTimestamp = 78,
	ResetQueries = 79,
	ResolveQueries = 80,
	SetPredication = 81,
	BeginDebugRegion = 82,
	EndDebugRegion = 83,
	InsertDebugMarker = 84,
	BindPipeline = 85,
	// Retired command ID 86 (legacy or queue-only).
	DisablePredication = 87,
	SetViewports = 88,
	SetScissors = 89,
	AliasingBarrier = 90,
	ResetBufferCounter = 91,
	CopyBufferCounter = 92,
	WriteAccelerationCompactedSize = 93,
	DrawBatch = 95,
	DrawIndexedBatch = 96,
	BindResources = 97,
	// Retired command ID 98 (legacy or queue-only).
	BeginStreamOutput = 99,
	EndStreamOutput = 100,
	WriteEvent = 101,
	BindComputePipeline = 102,
	BindMeshPipeline = 103,
	BindRayTracingPipeline = 104,
	DrawCountedIndirect = 105,
	// Retired command ID 106 (legacy or queue-only).
	// Retired command ID 107 (legacy or queue-only).
	ClearAttachmentRegion = 108,
	TransferQueueOwnership = 109,
	DisableScissor = 110,
	SetQueryPredication = 111,
	SetBufferPredication = 112,
	Count = 113
};

enum class SIRRenderStorageBufferOperations : uint32_t
{
	None = 0,
	Map = 1U << 0,
	Unmap = 1U << 1,
	CopyFrom = 1U << 2,
	Flush = 1U << 3,
	Invalidate = 1U << 4,
	GetDeviceAddress = 1U << 5,
	Update = 1U << 6,
	Fill = 1U << 7,
	Discard = 1U << 8
};

constexpr SIRRenderStorageBufferOperations operator|( SIRRenderStorageBufferOperations eLeft, SIRRenderStorageBufferOperations eRight ) noexcept
{
	return static_cast<SIRRenderStorageBufferOperations>( static_cast<uint32_t>( eLeft ) | static_cast<uint32_t>( eRight ) );
}

constexpr SIRRenderStorageBufferOperations operator&( SIRRenderStorageBufferOperations eLeft, SIRRenderStorageBufferOperations eRight ) noexcept
{
	return static_cast<SIRRenderStorageBufferOperations>( static_cast<uint32_t>( eLeft ) & static_cast<uint32_t>( eRight ) );
}

[[nodiscard]] constexpr bool sirRenderHasOperations( SIRRenderStorageBufferOperations eAvailable, SIRRenderStorageBufferOperations eRequested ) noexcept
{
	return ( eAvailable & eRequested ) == eRequested;
}

enum class SIRRenderTextureOperations : uint32_t
{
	None = 0,
	Map = 1U << 0,
	Unmap = 1U << 1,
	CopyFrom = 1U << 2,
	CopyFromBuffer = 1U << 3,
	CopyToBuffer = 1U << 4,
	Clear = 1U << 5,
	BlitFrom = 1U << 6,
	ResolveFrom = 1U << 7,
	GenerateMipmaps = 1U << 8,
	Flush = 1U << 9,
	Invalidate = 1U << 10,
	Upload = 1U << 11,
	Discard = 1U << 12
};

constexpr SIRRenderTextureOperations operator|( SIRRenderTextureOperations eLeft, SIRRenderTextureOperations eRight ) noexcept
{
	return static_cast<SIRRenderTextureOperations>( static_cast<uint32_t>( eLeft ) | static_cast<uint32_t>( eRight ) );
}

constexpr SIRRenderTextureOperations operator&( SIRRenderTextureOperations eLeft, SIRRenderTextureOperations eRight ) noexcept
{
	return static_cast<SIRRenderTextureOperations>( static_cast<uint32_t>( eLeft ) & static_cast<uint32_t>( eRight ) );
}

[[nodiscard]] constexpr bool sirRenderHasOperations( SIRRenderTextureOperations eAvailable, SIRRenderTextureOperations eRequested ) noexcept
{
	return ( eAvailable & eRequested ) == eRequested;
}

enum class SIRRenderMemoryAllocatorOperations : uint32_t
{
	None = 0,
	CreateAliasedBuffer = 1U << 0,
	CreateAliasedTexture = 1U << 1,
	QuerySparseBufferRequirements = 1U << 2,
	QuerySparseTextureRequirements = 1U << 3
};

constexpr SIRRenderMemoryAllocatorOperations operator|( SIRRenderMemoryAllocatorOperations eLeft, SIRRenderMemoryAllocatorOperations eRight ) noexcept
{
	return static_cast<SIRRenderMemoryAllocatorOperations>( static_cast<uint32_t>( eLeft ) | static_cast<uint32_t>( eRight ) );
}

constexpr SIRRenderMemoryAllocatorOperations operator&( SIRRenderMemoryAllocatorOperations eLeft, SIRRenderMemoryAllocatorOperations eRight ) noexcept
{
	return static_cast<SIRRenderMemoryAllocatorOperations>( static_cast<uint32_t>( eLeft ) & static_cast<uint32_t>( eRight ) );
}

[[nodiscard]] constexpr bool sirRenderHasOperations( SIRRenderMemoryAllocatorOperations eAvailable, SIRRenderMemoryAllocatorOperations eRequested ) noexcept
{
	return ( eAvailable & eRequested ) == eRequested;
}

enum class SIRRenderDeviceOperations : uint32_t
{
	None = 0,
	// Retired device operation bit 0.
	// Retired device operation bit 1.
	CreateShader = 1U << 2,
	CreateGraphicsPipeline = 1U << 3,
	CreateBindingLayout = 1U << 4,
	CreateBindingSet = 1U << 5,
	CreateComputePipeline = 1U << 6,
	CreateTimelineSynchronization = 1U << 7,
	CreateBinarySynchronization = 1U << 8,
	CreateSwapchain = 1U << 9,
	CreateTextureView = 1U << 10,
	CreateStorageBufferView = 1U << 11,
	CreateFramebuffer = 1U << 12,
	CreateQueryPool = 1U << 13,
	CreateColorAttachmentFromView = 1U << 14,
	CreateDepthStencilAttachmentFromView = 1U << 15,
	CreateColorAttachment = 1U << 16,
	CreateDepthStencilAttachment = 1U << 17,
	// Retired device operation bit 18.
	WaitIdle = 1U << 19,
	GetQueue = 1U << 20,
	QueryAccelerationBuildSizes = 1U << 21,
	CreateAccelerationStructure = 1U << 22,
	QueryMeshLimits = 1U << 23,
	CreateMeshPipeline = 1U << 24,
	CreateRayTracingPipeline = 1U << 25,
	CreateShaderBindingTable = 1U << 26,
	CreateAccelerationBindingSet = 1U << 27,
	CreateVertexArray = 1U << 28,
	CreateShaderProgram = 1U << 29
};

constexpr SIRRenderDeviceOperations operator|( SIRRenderDeviceOperations eLeft, SIRRenderDeviceOperations eRight ) noexcept
{
	return static_cast<SIRRenderDeviceOperations>( static_cast<uint32_t>( eLeft ) | static_cast<uint32_t>( eRight ) );
}

constexpr SIRRenderDeviceOperations operator&( SIRRenderDeviceOperations eLeft, SIRRenderDeviceOperations eRight ) noexcept
{
	return static_cast<SIRRenderDeviceOperations>( static_cast<uint32_t>( eLeft ) & static_cast<uint32_t>( eRight ) );
}

[[nodiscard]] constexpr bool sirRenderHasOperations( SIRRenderDeviceOperations eAvailable, SIRRenderDeviceOperations eRequested ) noexcept
{
	return ( eAvailable & eRequested ) == eRequested;
}

enum class SIRRenderQueryPoolOperations : uint32_t
{
	None = 0,
	Begin = 1U << 0,
	End = 1U << 1,
	WriteTimestamp = 1U << 2,
	Resolve = 1U << 3,
	WriteEvent = 1U << 4,
	WriteAccelerationCompactedSize = 1U << 5
};

constexpr SIRRenderQueryPoolOperations operator|( SIRRenderQueryPoolOperations eLeft, SIRRenderQueryPoolOperations eRight ) noexcept
{
	return static_cast<SIRRenderQueryPoolOperations>( static_cast<uint32_t>( eLeft ) | static_cast<uint32_t>( eRight ) );
}

constexpr SIRRenderQueryPoolOperations operator&( SIRRenderQueryPoolOperations eLeft, SIRRenderQueryPoolOperations eRight ) noexcept
{
	return static_cast<SIRRenderQueryPoolOperations>( static_cast<uint32_t>( eLeft ) & static_cast<uint32_t>( eRight ) );
}

[[nodiscard]] constexpr bool sirRenderHasOperations( SIRRenderQueryPoolOperations eAvailable, SIRRenderQueryPoolOperations eRequested ) noexcept
{
	return ( eAvailable & eRequested ) == eRequested;
}

enum class SIRRenderQueueOperations : uint32_t
{
	None = 0,
	BindSparse = 1U << 0,
	Submit = 1U << 1,
	CreateCommandList = 1U << 2,
	QueryTimestampProperties = 1U << 3
};

constexpr SIRRenderQueueOperations operator|( SIRRenderQueueOperations eLeft, SIRRenderQueueOperations eRight ) noexcept
{
	return static_cast<SIRRenderQueueOperations>( static_cast<uint32_t>( eLeft ) | static_cast<uint32_t>( eRight ) );
}

constexpr SIRRenderQueueOperations operator&( SIRRenderQueueOperations eLeft, SIRRenderQueueOperations eRight ) noexcept
{
	return static_cast<SIRRenderQueueOperations>( static_cast<uint32_t>( eLeft ) & static_cast<uint32_t>( eRight ) );
}

[[nodiscard]] constexpr bool sirRenderHasOperations( SIRRenderQueueOperations eAvailable, SIRRenderQueueOperations eRequested ) noexcept
{
	return ( eAvailable & eRequested ) == eRequested;
}

enum class SIRRenderSwapchainOperations : uint32_t
{
	None = 0,
	AcquireImageAsync = 1U << 0,
	PresentAcquiredAsync = 1U << 1,
	Abandon = 1U << 2,
	AcquireImage = 1U << 3,
	PresentAcquired = 1U << 4
};

constexpr SIRRenderSwapchainOperations operator|( SIRRenderSwapchainOperations eLeft, SIRRenderSwapchainOperations eRight ) noexcept
{
	return static_cast<SIRRenderSwapchainOperations>( static_cast<uint32_t>( eLeft ) | static_cast<uint32_t>( eRight ) );
}

constexpr SIRRenderSwapchainOperations operator&( SIRRenderSwapchainOperations eLeft, SIRRenderSwapchainOperations eRight ) noexcept
{
	return static_cast<SIRRenderSwapchainOperations>( static_cast<uint32_t>( eLeft ) & static_cast<uint32_t>( eRight ) );
}

[[nodiscard]] constexpr bool sirRenderHasOperations( SIRRenderSwapchainOperations eAvailable, SIRRenderSwapchainOperations eRequested ) noexcept
{
	return ( eAvailable & eRequested ) == eRequested;
}

enum class SIRRenderAccelerationStructureOperations : uint32_t
{
	None = 0,
	GetDeviceAddress = 1U << 0
};

constexpr SIRRenderAccelerationStructureOperations operator|(
	SIRRenderAccelerationStructureOperations eLeft,
	SIRRenderAccelerationStructureOperations eRight
) noexcept
{
	return static_cast<SIRRenderAccelerationStructureOperations>( static_cast<uint32_t>( eLeft ) | static_cast<uint32_t>( eRight ) );
}

constexpr SIRRenderAccelerationStructureOperations operator&(
	SIRRenderAccelerationStructureOperations eLeft,
	SIRRenderAccelerationStructureOperations eRight
) noexcept
{
	return static_cast<SIRRenderAccelerationStructureOperations>( static_cast<uint32_t>( eLeft ) & static_cast<uint32_t>( eRight ) );
}

[[nodiscard]] constexpr bool sirRenderHasOperations(
	SIRRenderAccelerationStructureOperations eAvailable,
	SIRRenderAccelerationStructureOperations eRequested
) noexcept
{
	return ( eAvailable & eRequested ) == eRequested;
}

#endif // __SIR_RENDER_OPERATIONS_H__
