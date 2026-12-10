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

#ifndef __SIR_GPU_MEMORY_MANAGER_H__
#define __SIR_GPU_MEMORY_MANAGER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// BEGINNER'S GUIDE
// ================
// This interface is the common language used by the Vulkan, D3d12, OpenGL, and
// older D3D memory backends. One implementation owns one arena: a contiguous
// native GPU allocation that supplies the physical slots used by the cache.
//
// The page cache decides WHAT is resident. A memory manager decides HOW to
// create native storage and copy bytes into it. Neither class submits a frame;
// the frame executor coordinates submission, barriers, and observed fences.
// A mapped CPU pointer is never used to infer which logical page is resident.
//
// The types below describe arena settings, byte ranges, backend capabilities,
// transfer tickets, and completion evidence shared by all implementations.
enum class SIRMemoryArenaKind : uint8_t
{
	Storage,
	Vertex,
	Index,
	Upload,
	Transient
};

enum class SIRMemoryBacking : uint8_t
{
	Fixed,
	Sparse
};

enum class SIRGPUMemoryClass : uint8_t
{
	DeviceLocal,
	HostUpload,
	Readback,
	Transient
};

enum class SIRGPUMemoryResult : uint8_t
{
	Ok,
	Queued,
	Unsupported,
	InvalidArgument,
	InvalidState,
	OutOfBudget,
	OutOfMemory,
	BackendFailure
};

enum class SIRGPUQueue : uint8_t
{
	Graphics = 0,
	Compute = 1,
	Transfer = 2,
	Count = 3
};

// Identifies "queue Q has signalled value V". It is assigned when work is
// submitted. A zero value is invalid because it represents no submitted work.
struct SIRGPUFencePoint
{
	SIRGPUQueue queue = SIRGPUQueue::Graphics;
	uint64_t value = 0; // Zero means no submitted completion point.
};

// A snapshot of work the GPU has actually finished. Reached() compares one
// operation's fence against this snapshot; ReachedAll() checks every queue.
struct SIRGPUQueueProgress
{
	uint64_t completed[3] = {};

	bool Reached( SIRGPUFencePoint point ) const noexcept
	{
		const uint32_t index = static_cast<uint32_t>( point.queue );
		return point.value != 0 && index < 3 && completed[index] >= point.value;
	}

	bool ReachedAll( const uint64_t required[3] ) const noexcept
	{
		for ( uint32_t index = 0; index < 3; ++index ) {
			if ( completed[index] < required[index] ) {
				return false;
			}
		}
		return true;
	}
};

struct SIRMemoryRange
{
	uint64_t offsetBytes = 0;
	uint64_t sizeBytes = 0;
};

struct SIRMemoryArenaDesc
{
	uint64_t capacityBytes = 0;
	uint64_t logicalPageBytes = 65536;
	uint64_t alignmentBytes = 16;
	uint64_t uploadRingBytes = 0; // Explicit bounded staging capacity; 0 disables staging.
	SIRMemoryArenaKind kind = SIRMemoryArenaKind::Storage;
	SIRMemoryBacking backing = SIRMemoryBacking::Fixed;
	SIRGPUMemoryClass memoryClass = SIRGPUMemoryClass::DeviceLocal;
	uint8_t indexBytes = 2; // For D3d8/9 fixed-function index buffers.
	bool dynamicStreaming = false; // Separate append-only dynamic pool, not resident geometry.
};

struct SIRMemoryCapabilities
{
	bool supportsSparsePages = false;
	bool supportsShaderAddressing = false;
	bool supportsPersistentCPUMap = false;
	bool supportsBudgetQuery = false;
	bool supportsDynamicStreaming = false;
	bool supportsNativeAliasing = false;
	uint64_t nativeSparsePageBytes = 0;
};

struct SIRMemoryPoolStats
{
	uint64_t virtualBytes = 0;
	uint64_t allocatedBytes = 0;
	uint64_t committedBytes = 0;
	uint64_t uploadBytes = 0;
};

// Identifies one reserved staging copy so it can be submitted and later
// reclaimed. It is not a fence and does not prove that the copy has completed.
struct SIRGPUTransferTicket
{
	uint64_t value = 0;
};

inline bool SIRRangeInside( uint64_t capacity, SIRMemoryRange range ) noexcept
{
	return range.sizeBytes != 0 && range.offsetBytes <= capacity && range.sizeBytes <= capacity - range.offsetBytes;
}

inline bool SIRIsAligned( uint64_t value, uint64_t alignment ) noexcept
{
	return alignment != 0 && value % alignment == 0;
}

inline bool SIRAlignUp( uint64_t value, uint64_t alignment, uint64_t& aligned ) noexcept
{
	if ( alignment == 0 ) {
		return false;
	}
	const uint64_t remainder = value % alignment;
	const uint64_t padding = remainder == 0 ? 0 : alignment - remainder;
	if ( padding > std::numeric_limits<uint64_t>::max() - value ) {
		return false;
	}
	aligned = value + padding;
	return true;
}

// Owns native storage and upload staging, while SIRGPUPageCache owns logical
// page residency. The manager records operations but does not decide when a
// page becomes visible, when its slot can be reused, or when the GPU is idle.
//
// A Queued upload follows this ownership sequence:
//   UploadRange -> native queue submission -> MarkUploadSubmitted ->
//   observed fence progress -> CollectUploads.
// Until collection, the staging range remains reserved and cannot be reused.
class SIRGPUMemoryManager
{
public:
	virtual ~SIRGPUMemoryManager() = default;

	virtual SIRMemoryCapabilities Capabilities( void ) const = 0;
	virtual SIRGPUMemoryResult CreateArena( const SIRMemoryArenaDesc& desc ) = 0;

	// CPU data is copied or staged by the call. Queued means the caller must
	// submit native commands and attach a real queue completion point before
	// the staging region may be reused. No call implies GPU completion.
	virtual SIRGPUMemoryResult UploadRange( SIRMemoryRange destination, const void *bytes, SIRGPUTransferTicket *ticket ) = 0;

	virtual SIRGPUMemoryResult MarkUploadSubmitted( SIRGPUTransferTicket, SIRGPUFencePoint )
	{
		return SIRGPUMemoryResult::Unsupported;
	}

	virtual void CollectUploads( const SIRGPUQueueProgress& )
	{
	}

	// Explicit native sparse backing operation ONLY; a fixed cache returns
	// Unsupported. The caller must externally guarantee no in-flight usage.
	virtual SIRGPUMemoryResult CommitSparseRange( SIRMemoryRange, bool )
	{
		return SIRGPUMemoryResult::Unsupported;
	}

	virtual SIRMemoryPoolStats GetStats( void ) const = 0;

	// Destruction requires native GPU queue quiescence by the executor.
	virtual void DestroyArena( void ) = 0;
};

#endif // __SIR_GPU_MEMORY_MANAGER_H__
