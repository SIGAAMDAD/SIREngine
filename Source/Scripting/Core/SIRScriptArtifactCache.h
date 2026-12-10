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

#ifndef __SIR_SCRIPT_ARTIFACT_CACHE_H__
#define __SIR_SCRIPT_ARTIFACT_CACHE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Core/SIRScriptCodeManager.h>
#include <Core/Platform/Shared/SIRThread.h>

// SHA-256 of a canonical, versioned build recipe: source/dependencies, schema,
// frontend/compiler version, platform ABI, target CPU and optimizer switches.
// The caller owns canonical recipe serialization; no raw pointer values.
struct SIRScriptCacheKey
{
	uint8_t szDigest[32];
};

struct SIRScriptCachedArtifact
{
	SIRScriptCodeArtifact artifact;
	SIRScriptCacheKey key;
	uint8_t szPayloadDigest[32];
	uint64_t nBytes;
	uint32_t nAlignment;
};

// Single-owner persistent blob store. The directory must be provisioned by
// the host. Writes commit through a uniquely named temporary file and rename;
// reads validate all header fields and the complete SHA-256 payload digest.
// Bytes remain owned by the caller; this class never allocates executable pages.
class SIRScriptArtifactCache
{
public:
	SIRScriptArtifactCache( void ) noexcept;
	SIRScriptArtifactCache( const SIRScriptArtifactCache& ) = delete;
	SIRScriptArtifactCache& operator=( const SIRScriptArtifactCache& ) = delete;

	// Bound the size of each accepted cache entry (caller-selected budget).
	SIRScriptResult configure( const char *szRoot, uint64_t nMaximumArtifactBytes ) noexcept;
	static SIRScriptResult makeKey( const void *pCanonicalRecipe, uint64_t nRecipeBytes, SIRScriptCacheKey *pKey ) noexcept;
	SIRScriptResult store(
		const SIRScriptCodeArtifact& artifact,
		SIRScriptCacheKey key,
		const void *pBytes,
		uint64_t nBytes,
		uint32_t nAlignment,
		SIRScriptCachedArtifact *pDescriptor
	) noexcept;
	SIRScriptResult fetch( const SIRScriptCachedArtifact& descriptor, void *pOutput, uint64_t nCapacity ) const noexcept;
	SIRScriptResult erase( SIRScriptCacheKey key ) noexcept;

private:
	static constexpr uint32_t MAX_PATH_BYTES = 1024;
	static constexpr uint32_t HEADER_BYTES = 152;

	bool isOwnerThread( void ) const noexcept;
	bool validKey( const SIRScriptCacheKey& key ) const noexcept;
	bool formatPath( const SIRScriptCacheKey& key, char szPath[MAX_PATH_BYTES] ) const noexcept;
	bool formatVfsPath( const SIRScriptCacheKey& key, char szPath[MAX_PATH_BYTES] ) const noexcept;
	bool validDescriptor( const SIRScriptCachedArtifact& descriptor ) const noexcept;
	static void encodeHeader( const SIRScriptCachedArtifact& descriptor, uint8_t szHeader[HEADER_BYTES] ) noexcept;
	static bool decodeHeader( const uint8_t szHeader[HEADER_BYTES], SIRScriptCachedArtifact *pDescriptor ) noexcept;
	static bool sameDescriptor( const SIRScriptCachedArtifact& a, const SIRScriptCachedArtifact& b ) noexcept;

	char m_szRoot[MAX_PATH_BYTES];
	char m_szVfsRoot[MAX_PATH_BYTES];
	uint64_t m_nMaximumArtifactBytes;
	const SIRThreadId m_OwnerThread;
};

#endif // __SIR_SCRIPT_ARTIFACT_CACHE_H__
