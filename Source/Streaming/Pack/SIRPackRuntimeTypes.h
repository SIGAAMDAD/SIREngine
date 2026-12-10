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

#ifndef __SIR_PACK_RUNTIME_TYPES_H__
#define __SIR_PACK_RUNTIME_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Streaming/Pack/SIRPackFormat.h>
#include <Core/VFS/Mounts/SIRVFSMountTable.h>

struct SIRPackSourceId
{
	uint64_t nPackageId;
	uint64_t nPackageGeneration;
	uint64_t nSourceRevision;
	SIRVFSMountHandle mount;
};

struct SIRPackChunkSource
{
	SIRPackSourceId source;
	SIRResourceKey key;
	uint64_t nCookedRevision;
	uint32_t iCatalogChunk;
	SIRPackChunk chunk;
	uint32_t nFormatId;
	uint16_t nSchemaVersion;
	uint8_t nKind;
};
enum class SIRPackRuntimeResult : uint8_t
{
	Ok = 0,
	InvalidArgument,
	Busy,
	IoError,
	Cancelled,
	NotReady,
	Forbidden,
	StaleSource,
	OutOfCapacity,
	NotFound
};

struct SIRPackLookup
{
	SIRVFSPathData nameSpace;
	SIRResourceKey key;
};

#endif // __SIR_PACK_RUNTIME_TYPES_H__
