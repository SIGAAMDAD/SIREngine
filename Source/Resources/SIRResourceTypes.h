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

#ifndef __SIR_RESOURCE_TYPES_H__
#define __SIR_RESOURCE_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdint>
#include <cstring>

// Resource kind classification.
enum class SIRResourceKind : uint8_t
{
	ResourceKindBlob = 0,
	ResourceKindImage,
	ResourceKindGeometry,
	ResourceKindField,
	ResourceKindTable,
	ResourceKindGraph,
	ResourceKindHierarchy,
	ResourceKindTimeSeries,
	ResourceKindSampleStream,
	ResourceKindComposition
};

// Dependency edge classification.
enum class SIRResourceEdgeKind : uint8_t
{
	ResourceEdgeKindRequired = 0,
	ResourceEdgeKindOptional,
	ResourceEdgeKindStreamed
};

// A stable cooked identity.
struct SIRResourceKey
{
	uint64_t nAssetId;
	uint32_t nTypeId;
	uint32_t nVariantId;
};

// Per-resource permission masks for up to 32 subsystem identities.
struct SIRResourcePermissions
{
	uint32_t m_nReadMask = 0;
	uint32_t m_nWriteMask = 0;
};

// Identifies a particular reservation, not a reusable physical slot alone.
struct SIRResourceReservation
{
	uint32_t m_iVersion = UINT32_MAX;
	uint32_t m_nGeneration = 0;
	explicit operator bool( void ) const noexcept
	{
		return m_iVersion != UINT32_MAX && m_nGeneration != 0;
	}
};

struct SIRResourceChunkId
{
	uint32_t nValue;
};

struct SIRResourcePinHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
};

static_assert( sizeof( SIRResourceKey ) == 16, "Resource keys must remain compact" );

// Access mode bitmask used by the resource graph for permission checks.
enum class SIRResourceAccess : uint8_t
{
	None = 0,
	Read = 1,
	Write = 2,
	ReadWrite = Read | Write
};

// The GRDG execution context groups passes into independent sets.
using SIRResourceGroup = uint32_t;

// Invalid group sentinel.
static constexpr SIRResourceGroup SIRResourceGroupInvalid = UINT32_MAX;

// Version identifier for a published resource representation.
using SIRResourceVersion = uint64_t;

// Invalid version sentinel.
static constexpr SIRResourceVersion SIRResourceVersionInvalid = UINT64_MAX;

// Result codes returned by graph access operations.
enum class SIRResourceResult : uint8_t
{
	Ok,
	Invalid,
	Capacity,
	Denied,
	Busy,
	Failed
};

// Separate monotonic completion timelines; CPU completion is implicit in task retirement.
enum class SIRCompletionDomain : uint8_t
{
	Graphics,
	Compute,
	Transfer,
	Physics,
	Streaming,
	Audio,
	Count
};

// Representation state within the shared version pool.
enum class SIRResourceVersionState : uint8_t
{
	Available, // Slot is free for a writer to reserve
	Writing,   // A writer exclusively owns this slot
	Published, // Slot is published and readable
	Retired,   // Slot no longer published but retained by leases
	Preparing, // Factory is constructing backing outside the registry lock
	Destroying // Destruction callback is executing outside the registry lock
};

#endif // __SIR_RESOURCE_TYPES_H__
