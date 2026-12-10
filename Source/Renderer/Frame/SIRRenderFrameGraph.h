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

#ifndef __SIR_RENDER_FRAME_GRAPH_H__
#define __SIR_RENDER_FRAME_GRAPH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Views/SIRSpan.h>

constexpr uint16_t SIR_RENDER_FRAME_INVALID = std::numeric_limits<uint16_t>::max();
constexpr uint32_t SIR_RENDER_FRAME_MAX_PASSES = 32;
constexpr uint32_t SIR_RENDER_FRAME_MAX_RESOURCES = 64;
constexpr uint32_t SIR_RENDER_FRAME_MAX_VERSIONS = 128;
constexpr uint32_t SIR_RENDER_FRAME_MAX_ACCESSES = 256;

using SIRRenderFrameHandle = uint16_t;

enum class SIRRenderFrameAccessMode : uint8_t
{
	Read,
	Write,
	Modify
};

// Backend-provided allocation requirements. Equal compatibility keys must
// represent compatible resource descriptions and memory classes. Zero disables
// allocation-slot reuse.
struct SIRRenderFrameResourceDesc
{
	uint64_t nBytes = 0;
	uint64_t nCompatibilityKey = 0;
	uint32_t nAlignment = 1;
};

// One logical GPU resource, possibly containing several sequential versions.
// Imported resources retain their caller-owned native identity; transients use
// a planned allocation slot. Lifetime indices refer to the original declared pass indices.
struct SIRRenderFrameResource
{
	SIRRenderFrameResourceDesc desc;
	uint64_t nImported = 0;
	uint32_t nUsage = 0;
	uint16_t iCurrent = SIR_RENDER_FRAME_INVALID;
	uint16_t iFirst = SIR_RENDER_FRAME_INVALID;
	uint16_t iLast = SIR_RENDER_FRAME_INVALID;
	uint16_t iSlot = SIR_RENDER_FRAME_INVALID;
	bool bExported = false;
};

// One declared access. Usage flags are supplied by the renderer/RHI; Modify
// means existing contents must survive the write (e.g. attachment load).
struct SIRRenderFrameAccess
{
	uint32_t nUsage = 0;
	SIRRenderFrameHandle handle = SIR_RENDER_FRAME_INVALID;
	uint16_t iResource = SIR_RENDER_FRAME_INVALID;
	SIRRenderFrameAccessMode eMode = SIRRenderFrameAccessMode::Read;
};

// A proposed reusable GPU allocation, not an allocated native resource.
// The backend must validate usage compatibility and synchronize reuse.
struct SIRRenderFrameSlot
{
	SIRRenderFrameResourceDesc desc;
	uint32_t nUsage = 0;
	uint16_t iLast = SIR_RENDER_FRAME_INVALID;
};

// Read-only views of one pass's declarations and the compiled resource plan.
// The caller owns the native command context and all actual GPU allocations.
struct SIRRenderFrameContext
{
	SIRSpan<const SIRRenderFrameAccess> accesses;
	SIRSpan<const SIRRenderFrameResource> resources;
	SIRSpan<const SIRRenderFrameSlot> slots;
	void *pCommands = nullptr;
	uint16_t iPass = SIR_RENDER_FRAME_INVALID;
};

using SIRRenderFrameFunction = bool ( * )( const SIRRenderFrameContext& rContext, void *pData ) noexcept;

// A recording callback and its contiguous range of declared resource accesses.
struct SIRRenderFramePass
{
	const char *pName = nullptr;
	SIRRenderFrameFunction pExecute = nullptr;
	void *pData = nullptr;
	uint32_t nInputs = 0;
	uint16_t iFirstAccess = 0;
	uint16_t nAccesses = 0;
};

// Builds a small, insertion-ordered render graph on the recording owner.
// Setup declares versioned reads/writes, compile removes unused callbacks
// and plans transient lifetimes, execute records live passes in order.
// No CPU scheduler, fences, heap allocation, inheritance, or GPU ownership.
class SIRRenderFrameGraph final
{
public:
	SIRRenderFrameGraph( void ) noexcept = default;
	SIRRenderFrameGraph( const SIRRenderFrameGraph& ) = delete;
	SIRRenderFrameGraph& operator=( const SIRRenderFrameGraph& ) = delete;

	void beginFrame( void ) noexcept;
	bool addPass( const char *pName, SIRRenderFrameFunction pExecute, void *pData, bool bSideEffect = false ) noexcept;
	SIRRenderFrameHandle importResource( uint64_t nNative ) noexcept;
	SIRRenderFrameHandle create( const SIRRenderFrameResourceDesc& rDesc, uint32_t nUsage ) noexcept;
	bool read( SIRRenderFrameHandle handle, uint32_t nUsage ) noexcept;
	SIRRenderFrameHandle write( SIRRenderFrameHandle handle, uint32_t nUsage, bool bPreserve = false ) noexcept;
	bool exportResource( SIRRenderFrameHandle handle ) noexcept;
	bool compile( void ) noexcept;

	// Prepare is the backend's per-pass resource realization/barrier operation.
	// No retry after a failed recording: discard that command stream instead.
	bool execute( void *pCommands, SIRRenderFrameFunction pPrepare, void *pBackend ) noexcept;
	uint32_t liveMask( void ) const noexcept;
	const SIRRenderFrameResource *resource( SIRRenderFrameHandle handle ) const noexcept;
	SIRSpan<const SIRRenderFrameResource> resources( void ) const noexcept;
	SIRSpan<const SIRRenderFrameSlot> slots( void ) const noexcept;

private:
	// SSA-like version token; all versions of a logical resource share its
	// backing. Only the current version can be declared for a new access.
	struct Version
	{
		uint16_t iResource = SIR_RENDER_FRAME_INVALID;
		uint16_t iProducer = SIR_RENDER_FRAME_INVALID;
	};

	bool isCurrent( SIRRenderFrameHandle handle ) const noexcept;
	bool canAccess( uint16_t iResource, uint32_t nUsage ) const noexcept;
	void addInput( SIRRenderFrameHandle handle ) noexcept;
	void addAccess( SIRRenderFrameHandle handle, uint32_t nUsage, SIRRenderFrameAccessMode eMode ) noexcept;
	void assignSlots( void ) noexcept;

	SIRRenderFramePass m_szPasses[SIR_RENDER_FRAME_MAX_PASSES];
	SIRRenderFrameResource m_szResources[SIR_RENDER_FRAME_MAX_RESOURCES];
	Version m_szVersions[SIR_RENDER_FRAME_MAX_VERSIONS];
	SIRRenderFrameAccess m_szAccesses[SIR_RENDER_FRAME_MAX_ACCESSES];
	SIRRenderFrameSlot m_szSlots[SIR_RENDER_FRAME_MAX_RESOURCES];
	uint32_t m_nRoots = 0;
	uint32_t m_nLive = 0;
	uint16_t m_nPasses = 0;
	uint16_t m_nResources = 0;
	uint16_t m_nVersions = 0;
	uint16_t m_nAccesses = 0;
	uint16_t m_nSlots = 0;
	bool m_bCompiled = false;
	bool m_bExecuted = false;
};

#endif // __SIR_RENDER_FRAME_GRAPH_H__
