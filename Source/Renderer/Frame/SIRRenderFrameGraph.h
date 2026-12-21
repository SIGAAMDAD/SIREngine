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
#include <Core/Containers/Associative/Hashed/SIRFlatHashSet.h>
#include <Renderer/Frame/SIRRenderFrameTypes.h>
#include <Resources/SIRResourceLease.h>

class SIRRenderFrameGraph;
using SIRRenderFrameInstructionFunction =
	bool ( * )( const SIRRenderFrameGraph& rGraph, const SIRRenderFrameInstruction& rInstruction, void *pCommands, void *pBackend ) noexcept;

// Begin selects the recording command context and records a pending wait
// on the other queue. End records a pending signal on this queue. Neither
// callback may submit work. Values are mapped to provider timeline values.
using SIRRenderFrameQueueBegin =
	bool ( * )( const SIRRenderFrameGraph& rGraph, const SIRRenderFrameQueueBatch& rBatch, void *& rpCommands, void *pBackend ) noexcept;
using SIRRenderFrameQueueEnd =
	bool ( * )( const SIRRenderFrameGraph& rGraph, const SIRRenderFrameQueueBatch& rBatch, void *pCommands, void *pBackend ) noexcept;

enum class SIRRenderFrameAccessMode : uint8_t
{
	Read,
	Write,
	Modify
};

// Imports either existing contents or an uninitialized GRDG staging target.
enum class SIRRenderFrameImportMode : uint8_t
{
	ReadWrite,
	ReadOnly,
	WriteDiscard
};

// Backend-provided allocation requirements. Equal compatibility keys must
// represent compatible resource descriptions and memory classes. Zero disables
// allocation-slot reuse.
struct SIRRenderFrameResourceDesc
{
	uint64_t m_nBytes = 0;
	uint64_t m_nCompatibilityKey = 0;
	uint32_t m_nAlignment = 1;
};

// One logical GPU resource, possibly containing several sequential versions.
// Imported resources retain their caller-owned native identity; transients use
// a planned allocation slot. Lifetime indices refer to the original declared pass indices.
// Resolve native identity from an admitted resource; never from an unrelated caller handle.
using SIRRenderFrameNativeResolver = uint64_t ( * )( const void *pResource ) noexcept;

struct SIRRenderFrameResource
{
	SIRRenderFrameResourceDesc m_desc;
	SIRRenderFrameTextureDesc m_texture;
	uint16_t m_iPhysical = SIR_RENDER_FRAME_INVALID;
	SIRRenderFrameSubresource m_physicalRange;
	bool m_bPresent = false;
	uint64_t m_nImported = 0;
	SIRResourceHandle m_resource;
	const void *m_pType = nullptr;
	SIRRenderFrameNativeResolver m_pResolve = nullptr;
	bool m_bImportWrite = false;

	bool isImported() const noexcept
	{
		return m_nImported != 0 || bool( m_resource );
	}

	bool needsLease() const noexcept
	{
		return bool( m_resource ) && ( m_iFirst != SIR_RENDER_FRAME_INVALID || m_bExported || m_bPresent );
	}

	uint32_t m_nUsage = 0;
	uint16_t m_iCurrent = SIR_RENDER_FRAME_INVALID;
	uint16_t m_iFirst = SIR_RENDER_FRAME_INVALID;
	uint16_t m_iLast = SIR_RENDER_FRAME_INVALID;
	uint16_t m_iSlot = SIR_RENDER_FRAME_INVALID;
	bool m_bExported = false;
	SIRRenderFrameImportMode m_eImportMode = SIRRenderFrameImportMode::ReadWrite;
};

// One declared access. Usage flags are supplied by the renderer/RHI; Modify
// means existing contents must survive the write (e.g. attachment load).
struct SIRRenderFrameAccess
{
	uint32_t m_nUsage = 0;
	SIRRenderFrameHandle m_handle = SIR_RENDER_FRAME_INVALID;
	uint16_t m_iResource = SIR_RENDER_FRAME_INVALID;
	SIRRenderFrameAccessMode m_eMode = SIRRenderFrameAccessMode::Read;
	bool m_bAttachment = false;
	SIRRenderFrameAttachment m_attachment;
};

// A proposed reusable GPU allocation, not an allocated native resource.
// The backend must validate usage compatibility and synchronize reuse.
struct SIRRenderFrameSlot
{
	SIRRenderFrameResourceDesc m_desc;
	uint32_t m_nUsage = 0;
	uint16_t m_iLast = SIR_RENDER_FRAME_INVALID;
	SIRRenderFrameTextureDesc m_texture;
	uint16_t m_iFirst = SIR_RENDER_FRAME_INVALID;
};

// Native binding for one logical resource. Subresource forwarding retains the
// original graph identity and selects the physical object's mip/layer.
struct SIRRenderFrameNativeBinding
{
	uint64_t m_nNative = 0;
	SIRRenderFrameSubresource m_range;
};

// Read-only views of one pass's declarations and the compiled resource plan.
// The caller owns the native command context and all actual GPU allocations.
struct SIRRenderFrameContext
{
	SIRSpan<const SIRRenderFrameAccess> m_accesses;
	SIRSpan<const SIRRenderFrameResource> m_resources;
	SIRSpan<const SIRRenderFrameSlot> m_slots;
	void *m_pCommands = nullptr;
	uint16_t m_iPass = SIR_RENDER_FRAME_INVALID;
	SIRSpan<const SIRRenderFrameNativeBinding> m_nativeResources;
};

using SIRRenderFrameFunction = bool ( * )( const SIRRenderFrameContext& rContext, void *pData ) noexcept;

// A recording callback and its contiguous range of declared resource accesses.
struct SIRRenderFramePass
{
	const char *m_pName = nullptr;
	SIRRenderFrameFunction m_pExecute = nullptr;
	void *m_pData = nullptr;
	uint32_t m_nInputs = 0;
	uint16_t m_iFirstAccess = 0;
	uint16_t m_nAccesses = 0;
	SIRRenderFrameQueuePreference m_eQueue = SIRRenderFrameQueuePreference::Graphics;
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
	SIRRenderFrameHandle importExternal( uint64_t nNative, SIRRenderFrameImportMode eMode = SIRRenderFrameImportMode::ReadWrite ) noexcept;
	SIRRenderFrameHandle importResource(
		SIRResourceHandle resource,
		const void *pType,
		SIRRenderFrameImportMode eMode,
		SIRRenderFrameNativeResolver pResolve
	) noexcept;
	// The recording owner supplies an empty, stack-local lease array indexed by logical resource.
	bool acquireImports( SIRResourceGraph& rGraph, SIRSpan<SIRResourceLease> leases ) noexcept;
	bool isReadyForRecording( SIRSpan<const SIRResourceLease> leases = {} ) const noexcept;
	SIRRenderFrameHandle create( const SIRRenderFrameResourceDesc& rDesc, uint32_t nUsage ) noexcept;
	bool read( SIRRenderFrameHandle handle, uint32_t nUsage ) noexcept;
	SIRRenderFrameHandle write( SIRRenderFrameHandle handle, uint32_t nUsage, bool bPreserve = false ) noexcept;
	bool exportResource( SIRRenderFrameHandle handle ) noexcept;
	// Texture declarations and buffer declarations use the same compiler.
	SIRRenderFrameHandle declareTexture( const SIRRenderFrameResourceDesc& rAllocation, const SIRRenderFrameTextureDesc& rTexture ) noexcept;
	bool describeImportedTexture( SIRRenderFrameHandle handle, const SIRRenderFrameTextureDesc& rTexture ) noexcept;
	bool readTexture( SIRRenderFrameHandle handle, SIRRenderFrameUsage eUsage ) noexcept;
	SIRRenderFrameHandle writeTexture( SIRRenderFrameHandle handle, bool bPreserve = false ) noexcept;
	SIRRenderFrameHandle writeAttachment( SIRRenderFrameHandle handle, const SIRRenderFrameAttachment& rAttachment ) noexcept;
	SIRRenderFrameHandle addTransfer( SIRRenderFrameHandle source, SIRRenderFrameHandle destination, const SIRRenderFrameTransferDesc& rTransfer ) noexcept;
	bool present( SIRRenderFrameHandle handle ) noexcept;
	bool setQueuePreference( SIRRenderFrameQueuePreference eQueue ) noexcept;
	SIRRenderFramePlanStats planStats( void ) const noexcept;
	bool compile( const SIRRenderFrameCapabilities& rCapabilities ) noexcept;

	bool hasAsyncCompute() const noexcept
	{
		return m_bCompiled && m_nAsyncPasses;
	}

	SIRSpan<const SIRRenderFrameQueueBatch> queueBatches( void ) const noexcept;
	bool executeQueued(
		SIRRenderFrameQueueBegin pBegin,
		SIRRenderFrameQueueEnd pEnd,
		SIRRenderFrameInstructionFunction pInstruction,
		void *pBackend,
		SIRSpan<const SIRRenderFrameNativeBinding> bindings,
		SIRSpan<const SIRResourceLease> leases = {}
	) noexcept;
	SIRSpan<const SIRRenderFrameInstruction> instructions( void ) const noexcept;
	SIRSpan<const SIRRenderFrameSubresource> barrierRanges( void ) const noexcept;
	SIRSpan<const SIRRenderFrameScope> scopes( void ) const noexcept;
	const SIRRenderFrameTransferPlan *transferPlan( uint16_t iPass ) const noexcept;

	// Record the compiled instruction stream and surviving passes.
	// On failure discard the command stream; recording cannot be retried.
	bool execute(
		void *pCommands,
		SIRRenderFrameInstructionFunction pInstruction,
		void *pBackend,
		SIRSpan<const SIRRenderFrameNativeBinding> bindings,
		SIRSpan<const SIRResourceLease> leases = {}
	) noexcept;
	uint32_t liveMask( void ) const noexcept;
	const SIRRenderFrameResource *resource( SIRRenderFrameHandle handle ) const noexcept;
	SIRSpan<const SIRRenderFrameResource> resources( void ) const noexcept;
	SIRSpan<const SIRRenderFrameSlot> slots( void ) const noexcept;

private:
	bool beginRecording( SIRSpan<const SIRResourceLease> leases, SIRSpan<const SIRRenderFrameNativeBinding> bindings ) noexcept;
	SIRRenderFrameHandle declareImport( SIRRenderFrameImportMode eMode ) noexcept;
	bool recordRange(
		SIRSpan<const SIRRenderFrameInstruction> instructions,
		SIRRenderFrameContext& rContext,
		SIRRenderFrameInstructionFunction pInstruction,
		void *pBackend
	) noexcept;

	// SSA-like version token; all versions of a logical resource share its
	// backing. Only the current version can be declared for a new access.
	struct Version
	{
		uint16_t m_iResource = SIR_RENDER_FRAME_INVALID;
		uint16_t m_iProducer = SIR_RENDER_FRAME_INVALID;
	};

	bool isCurrent( SIRRenderFrameHandle handle ) const noexcept;
	bool hasContents( SIRRenderFrameHandle handle ) const noexcept;
	bool canAccess( uint16_t iResource, uint32_t nUsage ) const noexcept;
	void addInput( SIRRenderFrameHandle handle ) noexcept;
	void addAccess( SIRRenderFrameHandle handle, uint32_t nUsage, SIRRenderFrameAccessMode eMode ) noexcept;
	void assignSlots( void ) noexcept;
	bool compileLogical( void ) noexcept;
	bool validatePhysicalPlan( const SIRRenderFrameCapabilities& rCapabilities ) noexcept;
	bool selectTransfers( const SIRRenderFrameCapabilities& rCapabilities ) noexcept;
	bool selectTransfer( uint16_t iPass, const SIRRenderFrameCapabilities& rCapabilities ) noexcept;
	bool canForward( uint16_t iPass ) const noexcept;
	bool canForwardSubresource( uint16_t iPass ) const noexcept;
	bool canAttachResolve( uint16_t iPass ) const noexcept;
	bool buildScopes( const SIRRenderFrameCapabilities& rCapabilities ) noexcept;
	bool configureQueues( const SIRRenderFrameCapabilities& rCapabilities ) noexcept;
	bool buildQueueBatches( void ) noexcept;
	void configureSubresourceBarriers( const SIRRenderFrameCapabilities& rCapabilities ) noexcept;
	bool exactAccessRange( uint16_t iPass, const SIRRenderFrameAccess& rAccess, SIRRenderFrameSubresource& rRange ) const noexcept;
	bool buildInstructions( void ) noexcept;

	SIR_FORCEINLINE bool emit( const SIRRenderFrameInstruction& rInstruction ) noexcept
	{
		if ( m_nInstructions == SIR_RENDER_FRAME_MAX_INSTRUCTIONS ) {
			return false;
		}
		m_szInstructions[m_nInstructions++] = rInstruction;
		return true;
	}

	SIR_FORCEINLINE bool passLive( uint16_t iPass ) const noexcept
	{
		return ( m_nLive & ( uint32_t( 1 ) << iPass ) ) != 0;
	}

	bool needsStore( uint16_t iResource, uint16_t iLast, uint16_t iResolve ) const noexcept;

	SIRRenderFramePass m_szPasses[SIR_RENDER_FRAME_MAX_PASSES];
	SIRRenderFrameResource m_szResources[SIR_RENDER_FRAME_MAX_RESOURCES];
	Version m_szVersions[SIR_RENDER_FRAME_MAX_VERSIONS];
	SIRRenderFrameAccess m_szAccesses[SIR_RENDER_FRAME_MAX_ACCESSES];
	SIRRenderFrameSlot m_szSlots[SIR_RENDER_FRAME_MAX_RESOURCES];
	SIRRenderFrameTransferPlan m_szTransfers[SIR_RENDER_FRAME_MAX_PASSES];
	SIRRenderFrameScope m_szScopes[SIR_RENDER_FRAME_MAX_PASSES];
	SIRRenderFrameInstruction m_szInstructions[SIR_RENDER_FRAME_MAX_INSTRUCTIONS];
	uint16_t m_szPassScopes[SIR_RENDER_FRAME_MAX_PASSES];
	SIRRenderFrameQueueBatch m_szQueueBatches[SIR_RENDER_FRAME_MAX_PASSES + 1];
	uint16_t m_nQueueBatches = 0;
	uint32_t m_nAsyncRequested = 0;
	uint32_t m_nAsyncPasses = 0;
	uint32_t m_nSideEffects = 0;
	uint64_t m_nAsyncResources = 0;
	uint64_t m_nSubresourceRoots = 0;
	SIRRenderFrameSubresource m_szBarrierRanges[SIR_RENDER_FRAME_MAX_ACCESSES];
	uint16_t m_nBarrierRanges = 0;
	// Setup and compile masks are bounded by the fixed graph capacities.
	uint32_t m_szAccessPasses[SIR_RENDER_FRAME_MAX_RESOURCES];
	uint32_t m_szReadPasses[SIR_RENDER_FRAME_MAX_RESOURCES];
	uint64_t m_nCurrentPassResources = 0;
	SIRResourceGraph *m_pResourceGraph = nullptr;
	using ImportKeys = SIRFlatHashSet<uint64_t, SIRTypedHash<uint64_t>, std::equal_to<uint64_t>, false, false, 128>;
	ImportKeys m_externalKeys{ nullptr };
	ImportKeys m_resourceKeys{ nullptr };
	uint64_t m_nImportedMask = 0;
	uint64_t m_nTextureMask = 0;
	uint64_t m_nPresentResources = 0;
	uint32_t m_nTransferPasses = 0;
	uint16_t m_nInstructions = 0;
	uint16_t m_nScopes = 0;
	bool m_bCompileFailed = false;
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
