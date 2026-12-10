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

#ifndef __SIR_INI_H__
#define __SIR_INI_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Config/SIRConfigTypes.h>

constexpr uint32_t SIR_INI_MAX_KEY_BYTES = 96;
constexpr uint32_t SIR_INI_MAX_SECTION_BYTES = 48;

struct SIRIniEntry
{
	char szSection[SIR_INI_MAX_SECTION_BYTES + 1];
	char szKey[SIR_INI_MAX_KEY_BYTES + 1];
	char *pszValue;
	uint32_t nValueBytes;
	uint32_t nLine;
	bool bQuoted;
};

struct SIRIniParseResult
{
	uint32_t nCount;
	SIRConfigDiagnostic diagnostic;
};

struct SIRIniStorage
{
	SIRIniEntry *pEntries;
	uint32_t nEntryCapacity;
	char *pszValues;
	uint32_t nValueStride;
	size_t nValueCapacity;
};

// Canonical INI format codec owned by Core/Config, never by the console parser.
// Every parsed value is copied into caller-owned storage. Parsing never executes an entry.
class SIRIniCodec
{
public:
	SIRIniCodec( void ) = delete;
	~SIRIniCodec( void ) = delete;

	static SIRConfigResult parse(
		const SIRConfigInput& input,
		const SIRConfigLimits& limits,
		const SIRIniStorage& storage,
		SIRIniParseResult *pResult
	) noexcept;
	static SIRConfigResult write( const SIRIniEntry *pEntries, uint32_t nCount, const SIRConfigSink& sink, uint64_t nMaxBytes ) noexcept;

protected:
private:
};

#endif // __SIR_INI_H__
