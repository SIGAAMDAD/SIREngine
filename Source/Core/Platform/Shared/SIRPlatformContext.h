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

#ifndef __SIR_PLATFORM_CONTEXT_H__
#define __SIR_PLATFORM_CONTEXT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

enum class SIRPlatformKind : uint32_t
{
	Windows = 1,
	Linux = 2
};

// SIRSnapshot of the process and the calling thread; no native resources are owned.
struct SIRPlatformContextData
{
	SIRPlatformKind ePlatform;
	uint32_t nProcessId;
	uint64_t nThreadId;
	uint64_t nCapabilities;
};
// SIRDevice identity has no ownership or native pointer. A zero native ID denotes
// an unspecified/default endpoint; providers resolve and own concrete devices.
enum class SIRPlatformDeviceBackend : uint32_t
{
	PlatformDeviceNone = 0,
	PlatformDeviceFmod = 0x10000000,
	PlatformDeviceInputBase = 0x20000000
};

struct SIRPlatformDeviceIdentity
{
	uint64_t nNativeId;
	uint64_t nPhysicalId;
	uint64_t nGeneration;
	uint32_t nBackendId;
	uint32_t nFlags;
};

// SIRSnapshot the current process and calling OS thread. The caller must not
// substitute this thread identity for a different owner lane.
class SIRPlatformContext final
{
public:
	explicit SIRPlatformContext( void ) noexcept = delete;
	explicit SIRPlatformContext( const SIRPlatformContext& ) noexcept = delete;
	explicit SIRPlatformContext( SIRPlatformContext&& ) noexcept = delete;
	~SIRPlatformContext() noexcept = default;

	SIRPlatformContext& operator=( const SIRPlatformContext& ) noexcept = delete;
	SIRPlatformContext& operator=( SIRPlatformContext&& ) noexcept = delete;
	[[nodiscard]] static bool capture( SIRPlatformContextData *pContext ) noexcept;
};

static_assert( sizeof( SIRPlatformDeviceIdentity ) == 32, "Platform device identity ABI" );
static_assert( __is_trivially_copyable( SIRPlatformContextData ), "Platform context must be a POD" );

#endif // __SIR_PLATFORM_CONTEXT_H__
