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

#ifndef __SIRRENDER_QUEUE_H__
#define __SIRRENDER_QUEUE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Device/SIRRenderForwardDeclarations.h"
#include "../../Common/Resources/SIRRenderResource.h"
#include "../Types/SIRAdvancedRenderTypes.h"
#include "SIRRenderCommandList.h"

struct SIRRenderTimelinePoint
{
	SIRResourcePtr<SIRRenderTimelineSynchronization> pSynchronization;
	uint64_t nValue;
	SIRRenderPipelineStage eStages;
};

struct SIRRenderBinaryPoint
{
	SIRResourcePtr<SIRRenderBinarySynchronization> pSynchronization;
	SIRRenderPipelineStage eStages;
	// Only a successfully acquired drawable may produce an already-satisfied wait.
	// Such waits are omitted from native submission; signals must have a valid object.
	bool bAlreadySatisfied{};
};

struct SIRRenderQueueDependencies
{
	SIRSpan<const SIRRenderTimelinePoint> timelineWaits;
	SIRSpan<const SIRRenderTimelinePoint> timelineSignals;
	SIRSpan<const SIRRenderBinaryPoint> binaryWaits;
	SIRSpan<const SIRRenderBinaryPoint> binarySignals;
};

struct SIRRenderQueueSubmission
{
	SIRSpan<const SIRResourcePtr<SIRRenderCommandList>> lists;
	SIRRenderQueueDependencies dependencies;
};

#include "../../Common/Types/SIRRenderOperations.h"
#include "../Types/SIRRenderOptionalCommandTypes.h"

class SIRRenderQueue : public SIRRenderResource
{
public:
	// One logical ordered endpoint may support several roles. Serialize admission to it.
	// Graphics/compute/transfer may all resolve to the same OpenGL context owner.
	SIRRenderQueueTypeMask getSupportedTypes( void ) const noexcept
	{
		return m_eTypes;
	}

	virtual SIRRenderResult waitIdle( void ) noexcept = 0;

	// Advertise only implemented optional operations for this object.
	SIRRenderQueueOperations getOperations( void ) const noexcept
	{
		return m_eOperations;
	}

	// Queue-ordered logical commitment. Native allocator owns the physical page mapping.
	// Requires the SparseBinding role, orders all waits/signals, and returns real completion.
	virtual SIRRenderResult bindSparse(
		const SIRRenderResource& rResource [[maybe_unused]],
		SIRSpan<const SIRRenderSparsePage> pages [[maybe_unused]],
		const SIRRenderQueueDependencies& rDependencies [[maybe_unused]],
		SIRResourcePtr<SIRRenderSynchronization>& pCompletion [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Admission is serialized; success means accepted, not complete. Consume borrowed spans
	// before returning. Pending storage cannot be reset until actual retirement.
	// If native admission may have occurred before a failure, keep affected lists pending
	// until completion is observed or device teardown makes further use impossible.
	virtual SIRRenderResult submit( const SIRRenderQueueSubmission& rSubmission, SIRResourcePtr<SIRRenderSynchronization>& pCompletion ) noexcept = 0;
	// Command-capable endpoints must implement this; a sparse/present-only endpoint may reject it.
	virtual SIRRenderResult createCommandList( SIRResourcePtr<SIRRenderCommandList>& pOut ) noexcept = 0;

	// Reports real queue timestamp units and valid bits; not a CPU clock conversion.
	virtual SIRRenderResult queryTimestampProperties( SIRRenderTimestampProperties& rProperties [[maybe_unused]] ) const noexcept
	{
		return SIRRenderResult::Unsupported;
	}

protected:
	// The queue implementation owns list admission and completion observation.
	// Invoke under the same external synchronization as list state access.
	static SIRRenderResult markListSubmitted( SIRRenderCommandList& rList ) noexcept
	{
		return rList.markSubmitted();
	}

	static SIRRenderResult markListRetired( SIRRenderCommandList& rList ) noexcept
	{
		return rList.markRetired();
	}

	SIRRenderQueue(
		const SIRSharedPtr<SIRRenderDevice>& pDevice,
		SIRRenderQueueTypeMask eTypes,
		SIRRenderQueueOperations eOperations = SIRRenderQueueOperations::None
	) noexcept
		: SIRRenderResource( pDevice ),
		  m_eTypes( eTypes ),
		  m_eOperations( eOperations )
	{
	}

private:
	const SIRRenderQueueTypeMask m_eTypes;
	const SIRRenderQueueOperations m_eOperations;
};

#endif // __SIRRENDER_QUEUE_H__
