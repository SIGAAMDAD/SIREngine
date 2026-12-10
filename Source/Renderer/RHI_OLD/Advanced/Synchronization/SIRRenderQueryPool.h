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

#ifndef __SIRRENDER_QUERY_POOL_H__
#define __SIRRENDER_QUERY_POOL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Device/SIRRenderForwardDeclarations.h"
#include "../../Common/Resources/SIRRenderResource.h"
#include "../../Common/Types/SIRRenderCommonExtensions.h"
#include "../Types/SIRRenderOptionalCommandTypes.h"

#include "../../Common/Types/SIRRenderOperations.h"

class SIRRenderQueryPool : public SIRRenderResource
{
public:
	SIRRenderQueryPoolDesc getDescription( void ) const noexcept
	{
		return m_Description;
	}

	virtual SIRRenderResult getResults( const SIRRenderQueryResultsDesc& rDesc, SIRRenderMutableByteView output ) noexcept = 0;
	// Reuse only after the previous query use has retired; a software reset is valid.
	virtual SIRRenderResult reset( SIRRenderCommandContext& rContext, const SIRRenderQueryRangeDesc& rRange ) noexcept = 0;

	// Advertise only implemented optional operations for this object.
	SIRRenderQueryPoolOperations getOperations( void ) const noexcept
	{
		return m_eOperations;
	}

	// Begins/ends an interval query. Timestamp and event queries never use this interface.
	virtual SIRRenderResult begin( SIRRenderCommandContext& rContext [[maybe_unused]], const SIRRenderQueryCommand& rQuery [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult end( SIRRenderCommandContext& rContext [[maybe_unused]], const SIRRenderQueryCommand& rQuery [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Writes a device timestamp at the ordered command point; CPU clock substitution is forbidden.
	virtual SIRRenderResult writeTimestamp( SIRRenderCommandContext& rContext [[maybe_unused]], uint32_t nQuery [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Resolves query results into GPU-visible buffer storage when the exact format and ordering are supported.
	virtual SIRRenderResult resolve(
		SIRRenderCommandContext& rContext [[maybe_unused]],
		SIRRenderStorageBuffer& rDestination [[maybe_unused]],
		const SIRRenderQueryResultsDesc& rDesc [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Writes a native completion/event marker; no begin operation is required.
	virtual SIRRenderResult writeEvent( SIRRenderCommandContext& rContext [[maybe_unused]], uint32_t nQuery [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Writes actual compacted-size results for built structures; requires the matching query type and legal build flags.
	virtual SIRRenderResult writeAccelerationCompactedSize(
		SIRRenderCommandContext& rContext [[maybe_unused]],
		SIRSpan<const SIRResourceReadPtr<SIRRenderAccelerationStructure>> structures [[maybe_unused]],
		uint32_t nFirstQuery [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

protected:
	SIRRenderQueryPool(
		const SIRSharedPtr<SIRRenderDevice>& pDevice,
		const SIRRenderQueryPoolDesc& rDesc,
		SIRRenderQueryPoolOperations eOperations = SIRRenderQueryPoolOperations::None
	) noexcept
		: SIRRenderResource( pDevice ),
		  m_Description( rDesc ),
		  m_eOperations( eOperations )
	{
	}

private:
	const SIRRenderQueryPoolDesc m_Description;
	const SIRRenderQueryPoolOperations m_eOperations;
};

#endif // __SIRRENDER_QUERY_POOL_H__
