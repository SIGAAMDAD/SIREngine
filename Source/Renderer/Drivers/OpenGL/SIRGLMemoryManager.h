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

#ifndef __SIR_GL_MEMORY_MANAGER_H__
#define __SIR_GL_MEMORY_MANAGER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRGLShared.h"
#include "SIRGLDevice.h"
#include <Renderer/RHI/SIRRenderMemoryManager.h>
#include <Core/Containers/Associative/Hashed/SIRFlatHashMap.h>

class SIRGLMemoryManager final : public SIRRenderMemoryManager
{
public:
	explicit SIRGLMemoryManager( const SIRGLDevice& glDevice ) noexcept;

	virtual SIRRenderMemoryStorage *allocate( const SIRRenderMemoryBudget eBudget, const uint64_t nSizeBytes ) noexcept override;
	virtual void deallocate( const SIRRenderMemoryBudget eBudget, SIRRenderMemoryStorage *pStorage ) noexcept override;

	virtual uint64_t getAvailableBytes( const SIRRenderMemoryBudget eBudget ) const noexcept override;
	virtual uint64_t getTotalBudgetBytes( const SIRRenderMemoryBudget eBudget ) const noexcept override;
	virtual const SIRRenderMemoryBudgetInfo& getBudgetInfo( const SIRRenderMemoryBudget eBudget ) const noexcept override;

private:
	SIRFlatHashMap<SIRRenderMemoryBudget, SIRRenderMemoryStorage> m_Allocations;

	const SIRGLDevice& m_GLDevice;

	using SIRRenderMemoryManager::SIRRenderMemoryManager;
};

#endif // __SIR_GL_MEMORY_MANAGER_H__
