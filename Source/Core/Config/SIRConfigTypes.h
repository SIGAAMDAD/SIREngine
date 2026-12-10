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

#ifndef __SIR_CONFIG_TYPES_H__
#define __SIR_CONFIG_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Storage/SIRStorageTypes.h>
#include <Core/Strings/SIRString.h>

enum class SIRConfigResult : uint8_t
{
	ConfigOk = 0,
	ConfigEnd,
	ConfigNotFound,
	ConfigInvalidArgument,
	ConfigInvalidEncoding,
	ConfigSyntaxError,
	ConfigTypeMismatch,
	ConfigDuplicateKey,
	ConfigInvalidHandle,
	ConfigLimitExceeded,
	ConfigOutOfMemory,
	ConfigIoError,
	ConfigResolutionError,
	ConfigCancelled,
	ConfigUnsupportedFeature,
	ConfigUnsupportedVersion,
	ConfigInternalError
};

struct SIRConfigInput
{
	const uint8_t *pBytes;
	uint64_t nBytes;
	SIRStringView sourceName;
};

struct SIRConfigSource
{
	void *pContext;
	SIRConfigResult ( *pfnRead )( void *, uint8_t *, uint64_t, uint64_t * );
};

struct SIRConfigSink
{
	void *pContext;
	SIRConfigResult ( *pfnWrite )( void *, const uint8_t *, uint64_t );
};

struct SIRConfigLimits
{
	uint64_t nMaxInputBytes;
	uint64_t nMaxDocumentLiveBytes;
	uint64_t nMaxScratchLiveBytes;
	uint64_t nMaxOutputBytes;
	uint64_t nMaxIncludeBytes;
	uint64_t nMaxExpandedBytes;
	uint32_t nMaxNodes;
	uint32_t nMaxDepth;
	uint32_t nMaxScalarBytes;
	uint32_t nMaxIncludeDepth;
	uint32_t nMaxAliases;
	uint32_t nMaxRowBytes;
	uint32_t nMaxColumns;
	uint32_t nMaxRows;
};

struct SIRConfigParseContext
{
	const SIRContainerAllocator *pDocumentAllocator;
	const SIRContainerAllocator *pScratchAllocator;
	SIRConfigLimits limits;
};

struct SIRConfigDiagnostic
{
	SIRConfigResult eResult;
	uint64_t nByteOffset;
	uint32_t nLine;
	uint32_t nColumn;
	uint32_t nSourceId;
	uint32_t nFormatErrorCode;
};

#endif // __SIR_CONFIG_TYPES_H__
