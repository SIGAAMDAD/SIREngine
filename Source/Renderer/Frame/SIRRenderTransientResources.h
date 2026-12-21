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

#ifndef __SIR_RENDER_TRANSIENT_RESOURCES_H__
#define __SIR_RENDER_TRANSIENT_RESOURCES_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Renderer/Frame/SIRRenderFrameGraph.h>

// Native requirements are queried after usage derivation. m_nBytes is the
// exact charge for dedicated storage, or the required bound range for placement.
// A heap class identifies one exact provider-compatible memory class.
struct SIRRenderTransientRequirements
{
	uint64_t m_nBytes = 0;
	uint64_t m_nAlignment = 1;
	uint64_t m_nHeapClass = 0;
	uint64_t m_nHeapAlignment = 1;
	uint64_t m_nMinimumHeapBytes = 0;
	bool m_bDedicated = false;
	bool m_bAliasable = false;
};

struct SIRRenderTransientHeapDesc
{
	uint64_t m_nBytes = 0;
	uint64_t m_nAlignment = 1;
	uint64_t m_nHeapClass = 0;
};

struct SIRRenderTransientPlacement
{
	uint64_t m_nHeap = 0; // Zero selects dedicated native storage.
	uint64_t m_nOffset = 0;
	// Zero previous object means an unknown/first occupant. The provider
	// must record a conservative alias activation before first use.
	uint64_t m_nPreviousObject = 0;
	bool m_bAliased = false;
};

using SIRRenderTransientQuery = bool ( * )( const SIRRenderFrameSlot& rSlot, SIRRenderTransientRequirements& rRequirements, void *pBackend ) noexcept;
using SIRRenderTransientCreateHeap = uint64_t ( * )( const SIRRenderTransientHeapDesc& rHeap, void *pBackend ) noexcept;
using SIRRenderTransientDestroyHeap = void ( * )( uint64_t nHeap, void *pBackend ) noexcept;
using SIRRenderTransientCreateObject = uint64_t ( * )(
	const SIRRenderFrameSlot& rSlot,
	const SIRRenderTransientRequirements& rRequirements,
	const SIRRenderTransientPlacement& rPlacement,
	void *pBackend
) noexcept;
using SIRRenderTransientDestroyObject = void ( * )( uint64_t nObject, void *pBackend ) noexcept;

// Provider allocations must charge exactly the queried dedicated bytes or
// heap bytes, not exceed them. Placed objects must not allocate extra backing
// outside that heap. Zero denotes a failed allocation with no retained storage.
// Immutable for the lifetime of the pool; recreate the pool on device changes.
struct SIRRenderTransientAllocationProvider
{
	SIRRenderTransientQuery m_pQuery = nullptr;
	SIRRenderTransientCreateObject m_pCreateObject = nullptr;
	SIRRenderTransientDestroyObject m_pDestroyObject = nullptr;
	SIRRenderTransientCreateHeap m_pCreateHeap = nullptr;
	SIRRenderTransientDestroyHeap m_pDestroyHeap = nullptr;
	bool m_bAliasHeaps = false;
};

// Cold planning storage. Each slot has an independent native object; compatible
// graph lifetimes already reuse slots. Optional cross-slot aliasing uses
// conservative full slot lifetimes and explicitly compatible native classes.
struct SIRRenderTransientAllocationPlan
{
	struct Slot
	{
		SIRRenderTransientRequirements m_requirements;
		uint64_t m_nOffset = 0;
		uint16_t m_iHeap = SIR_RENDER_FRAME_INVALID;
		uint16_t m_iPreviousSlot = SIR_RENDER_FRAME_INVALID;
		bool m_bAliased = false;
	};

	Slot m_szSlots[SIR_RENDER_FRAME_MAX_RESOURCES];
	SIRRenderTransientHeapDesc m_szHeaps[SIR_RENDER_FRAME_MAX_RESOURCES];
	uint64_t m_nBytes = 0;
	uint16_t m_nSlots = 0;
	uint16_t m_nHeaps = 0;

	bool build(
		SIRSpan<const SIRRenderFrameSlot> slots,
		const SIRRenderTransientAllocationProvider& rProvider,
		void *pBackend,
		bool bAllowAlias = false
	) noexcept;
};

constexpr uint16_t SIR_RENDER_TRANSIENT_BANK_COUNT = 3;

// Single recording-owner service. A bank is cached only after actual graphics
// completion. No CPU leases or graph pointers survive recording. Exported
// transient objects require an external owner/import and are rejected here.
class SIRRenderTransientResources final
{
public:
	SIRRenderTransientResources( const SIRRenderTransientAllocationProvider& rProvider, void *pBackend, uint64_t nBudget ) noexcept;
	~SIRRenderTransientResources( void ) noexcept;
	SIRRenderTransientResources( const SIRRenderTransientResources& ) = delete;
	SIRRenderTransientResources& operator=( const SIRRenderTransientResources& ) = delete;

	bool bindTimeline( const void *pTimeline ) noexcept;
	bool collect( uint64_t nObserved ) noexcept;
	bool prepare( const SIRRenderFrameGraph& rGraph, uint64_t nCompletion, SIRSpan<const SIRResourceLease> leases = {} ) noexcept;
	SIRSpan<const SIRRenderFrameNativeBinding> bindings( void ) const noexcept;
	// Zero completion means no work was queued. All submitted failures must
	// retain their bank through the reserved completion value as well.
	bool finish( uint64_t nCompletion ) noexcept;
	bool shutdown( void ) noexcept;
	// Evict completed banks only; a target below in-flight charges is rejected.
	bool trimIdle( uint64_t nTargetBytes ) noexcept;
	bool slotPlacement( uint16_t iSlot, SIRRenderTransientPlacement& rPlacement, uint64_t& rBytes ) const noexcept;
	bool hasAliasedPlacements( void ) const noexcept;

	uint64_t committedBytes( void ) const noexcept
	{
		return m_nBytes;
	}

private:
	struct Object
	{
		SIRRenderFrameSlot m_slot;
		SIRRenderTransientPlacement m_placement;
		uint64_t m_nRequiredBytes = 0;
		uint64_t m_nChargedBytes = 0;
	};

	struct Heap
	{
		uint64_t m_nNative = 0;
		uint64_t m_nBytes = 0;
	};

	struct Bank
	{
		uint64_t m_nCompletion = 0;
		uint64_t m_nBytes = 0;
		uint16_t m_nBindings = 0;
		uint16_t m_nObjects = 0;
		uint16_t m_nHeaps = 0;
		bool m_bAliasLayout = false;
		bool m_bHasAliases = false;
		// Hot identity and binding planes. Placement and allocation metadata
		// are cold and must not be fetched during import ownership validation.
		uint64_t m_szNativeObjects[SIR_RENDER_FRAME_MAX_RESOURCES];
		SIRRenderFrameNativeBinding m_szBindings[SIR_RENDER_FRAME_MAX_RESOURCES];
		Object m_szObjects[SIR_RENDER_FRAME_MAX_RESOURCES];
		Heap m_szHeaps[SIR_RENDER_FRAME_MAX_RESOURCES];
	};

	void clear( Bank& rBank ) noexcept;
	bool matches( const Bank& rBank, SIRSpan<const SIRRenderFrameSlot> slots, bool bAlias ) const noexcept;
	bool realize(
		Bank& rBank,
		SIRSpan<const SIRRenderFrameSlot> slots,
		SIRSpan<const SIRRenderFrameResource> resources,
		const SIRRenderTransientAllocationPlan& rAllocation
	) noexcept;
	bool realizeObjects(
		Bank& rBank,
		SIRSpan<const SIRRenderFrameSlot> slots,
		SIRSpan<const SIRRenderFrameResource> resources,
		const SIRRenderTransientAllocationPlan& rAllocation
	) noexcept;
	bool prepareAllocation( uint16_t iBank, SIRSpan<const SIRRenderFrameSlot> slots, SIRSpan<const SIRRenderFrameResource> resources, bool bAlias ) noexcept;
	void validateObjectIdentity( uint64_t nNative, SIRSpan<const SIRRenderFrameResource> resources ) const noexcept;
	bool bind( const SIRRenderFrameGraph& rGraph, Bank& rBank ) noexcept;
	bool validateImports( const SIRRenderFrameGraph& rGraph ) const noexcept;

	SIRRenderTransientAllocationProvider m_provider;
	void *m_pBackend;
	const void *m_pTimeline = nullptr;
	uint64_t m_nBudget;
	uint64_t m_nBytes = 0;
	uint64_t m_nObserved = 0;
	uint64_t m_nLastSubmission = 0;
	uint64_t m_nRecordingCompletion = 0;
	uint16_t m_iRecording = SIR_RENDER_FRAME_INVALID;
	Bank m_szBanks[SIR_RENDER_TRANSIENT_BANK_COUNT];
};

#endif // __SIR_RENDER_TRANSIENT_RESOURCES_H__
