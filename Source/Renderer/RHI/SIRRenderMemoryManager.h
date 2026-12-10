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

#ifndef __SIR_RENDER_MEMORY_MANAGER_H__
#define __SIR_RENDER_MEMORY_MANAGER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Sequences/SIRArray.h>

enum class SIRRenderMemoryBudget : uint8_t
{
	Geometry,
	Lighting,
	Shadows,
	Animation,
	FrameData,
	DeviceScratch,
	VirtualTextures,
	Upload,
	Readback,
	RenderTargets,

	Count
};

struct SIRRenderMemoryStorage
{
	void *pNativeHandle;
	void *pMapping;
	uint64_t nSizeBytes;
};

struct SIRRenderMemoryBudgetInfo
{
	uint64_t nTotalBudgetBytes;
	uint64_t nUsedBytes;
};

/**
 * @brief
 */
class SIRRenderMemoryManager
{
public:
	SIRRenderMemoryManager( const SIRRenderMemoryManager& ) noexcept = delete;
	SIRRenderMemoryManager( SIRRenderMemoryManager&& ) noexcept = delete;
	virtual ~SIRRenderMemoryManager() noexcept = default;

	virtual SIRRenderMemoryStorage *allocate( const SIRRenderMemoryBudget eBudget, const uint64_t nSizeBytes ) noexcept = 0;
	virtual void deallocate( const SIRRenderMemoryBudget eBudget, SIRRenderMemoryStorage *pStorage ) noexcept = 0;

	virtual uint64_t getAvailableBytes( const SIRRenderMemoryBudget eBudget ) const noexcept = 0;
	virtual uint64_t getTotalBudgetBytes( const SIRRenderMemoryBudget eBudget ) const noexcept = 0;
	virtual const SIRRenderMemoryBudgetInfo& getBudgetInfo( const SIRRenderMemoryBudget eBudget ) const noexcept = 0;

protected:
	explicit SIRRenderMemoryManager( void ) noexcept = default;

	SIRArray<SIRRenderMemoryStorage, SIRRenderMemoryBudget::Count> m_Budgets;
};

#endif // __SIR_RENDER_MEMORY_MANAGER_H__
