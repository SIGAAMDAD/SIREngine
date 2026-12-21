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
#include <Renderer/Frame/Transient/SIRRenderTransientAllocation.h>

constexpr uint16_t SIR_RENDER_TRANSIENT_BANK_COUNT = 3;

// Create an independent native object for the exact compiled slot. The RHI
// guarantees allocation requirements fit the supplied byte budget, and resets
// native state at first use. No submission may occur inside these callbacks.
using SIRRenderTransientCreate = uint64_t ( * )( const SIRRenderFrameSlot& rSlot, void *pBackend ) noexcept;
using SIRRenderTransientDestroy = void ( * )( uint64_t nNative, void *pBackend ) noexcept;

// Single recording-owner service. A bank is cached only after actual graphics
// completion. No CPU leases or graph pointers survive recording. Exported
// transient objects require an external owner/import and are rejected here.
class SIRRenderTransientResources final
{
public:
	SIRRenderTransientResources( SIRRenderTransientCreate pCreate, SIRRenderTransientDestroy pDestroy, void *pBackend, uint64_t nBudget ) noexcept;
	SIRRenderTransientResources( const SIRRenderTransientAllocationProvider& rProvider, void *pBackend, uint64_t nBudget ) noexcept;
	~SIRRenderTransientResources( void ) noexcept;
	SIRRenderTransientResources( const SIRRenderTransientResources& ) = delete;
	SIRRenderTransientResources& operator=( const SIRRenderTransientResources& ) = delete;

	bool bindTimeline( const void *pTimeline ) noexcept;
	bool collect( uint64_t nObserved ) noexcept;
	bool prepare( const SIRRenderFrameGraph& rGraph, uint64_t nCompletion ) noexcept;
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
		uint64_t m_nPlanIdentity = 0;
		uint64_t m_nImportedBindings = 0;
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
		const SIRRenderTransientAllocationPlan *pPlan
	) noexcept;
	bool realizeObjects(
		Bank& rBank,
		SIRSpan<const SIRRenderFrameSlot> slots,
		SIRSpan<const SIRRenderFrameResource> resources,
		const SIRRenderTransientAllocationPlan *pPlan
	) noexcept;
	bool prepareAllocation( uint16_t iBank, SIRSpan<const SIRRenderFrameSlot> slots, SIRSpan<const SIRRenderFrameResource> resources, bool bAlias ) noexcept;
	void validateObjectIdentity( uint64_t nNative, SIRSpan<const SIRRenderFrameResource> resources ) const noexcept;
	bool bind( const SIRRenderFrameGraph& rGraph, Bank& rBank ) noexcept;
	bool validateImports( const SIRRenderFrameGraph& rGraph ) const noexcept;
	void rebind( const SIRRenderFrameGraph& rGraph, Bank& rBank ) noexcept;

	SIRRenderTransientCreate m_pCreate = nullptr;
	SIRRenderTransientDestroy m_pDestroy = nullptr;
	SIRRenderTransientAllocationProvider m_provider;
	bool m_bQueried = false;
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
