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

#ifndef __SIR_RENDER_ACCELERATION_STRUCTURE_H__
#define __SIR_RENDER_ACCELERATION_STRUCTURE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Device/SIRRenderForwardDeclarations.h"
#include "../../Common/Resources/SIRRenderResource.h"
#include "../Types/SIRAdvancedRenderTypes.h"

#include "../../Common/Types/SIRRenderOperations.h"

class SIRRenderAccelerationStructure : public SIRRenderResource
{
public:
	SIRRenderAccelerationStructureDesc getDescription( void ) const noexcept
	{
		return m_Description;
	}

	// Borrowed geometry inputs in the same order as the tagged build descriptions.
	struct GeometryOperand
	{
		const SIRResourceReadPtr<SIRRenderStorageBuffer> *pVertices;
		const SIRResourceReadPtr<SIRRenderStorageBuffer> *pIndices;
		const SIRResourceReadPtr<SIRRenderStorageBuffer> *pTransform;
		const SIRResourceReadPtr<SIRRenderStorageBuffer> *pAABBs;
		SIRSpan<const SIRResourceReadPtr<SIRRenderAccelerationStructure>> instances;
	};

	struct BuildOperands
	{
		const SIRResourceReadPtr<SIRRenderAccelerationStructure> *pSource;
		SIRResourceWritePtr<SIRRenderStorageBuffer> *pScratch;
		SIRRenderBufferRange scratchRange;
		SIRSpan<const GeometryOperand> geometries;
	};

	// Scratch is a byte range, not a mandatory typed shader-buffer view. Validate native alignment,
	// capacity, update compatibility and all dependencies before recording a build.
	virtual SIRRenderResult build( SIRRenderCommandContext& rContext, const SIRRenderAccelerationBuild& rBuild, const BuildOperands& rOperands ) noexcept = 0;
	// Compact requires compatible build flags and queried destination capacity.
	virtual SIRRenderResult copyFrom(
		SIRRenderCommandContext& rContext,
		const SIRResourceReadPtr<SIRRenderAccelerationStructure>& pSource,
		SIRRenderAccelerationCopyMode eMode
	) noexcept = 0;

	// Advertise only implemented optional operations for this object.
	SIRRenderAccelerationStructureOperations getOperations( void ) const noexcept
	{
		return m_eOperations;
	}

	// Actual device address of an addressable resource or logical buffer range; never a fabricated CPU pointer.
	virtual SIRRenderResult getDeviceAddress( uint64_t& nAddress [[maybe_unused]] ) const noexcept
	{
		return SIRRenderResult::Unsupported;
	}

protected:
	SIRRenderAccelerationStructure(
		const SIRSharedPtr<SIRRenderDevice>& pDevice,
		const SIRRenderAccelerationStructureDesc& rDesc,
		SIRRenderAccelerationStructureOperations eOperations = SIRRenderAccelerationStructureOperations::None
	) noexcept
		: SIRRenderResource( pDevice ),
		  m_Description( rDesc ),
		  m_eOperations( eOperations )
	{
	}

private:
	const SIRRenderAccelerationStructureDesc m_Description;
	const SIRRenderAccelerationStructureOperations m_eOperations;
};

#endif // __SIRRENDER_ACCELERATION_STRUCTURE_H__
