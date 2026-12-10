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

#ifndef __SIR_SCRIPT_TYPES_H__
#define __SIR_SCRIPT_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <stdint.h>

constexpr uint32_t SIR_SCRIPT_BACKEND_ABI_REVISION = 4;
constexpr uint32_t SIR_SCRIPT_PROGRAM_SOURCE_ABI_REVISION = 1;
constexpr uint32_t SIR_SCRIPT_PAYLOAD_ALLOCATOR_ABI_REVISION = 1;

enum class SIRScriptResult : uint8_t
{
	ScriptOk = 0,
	ScriptInvalidArgument = 1,
	ScriptNotFound = 2,
	ScriptDuplicate = 3,
	ScriptCapacityExceeded = 4,
	ScriptWrongState = 5,
	ScriptInvalidHandle = 6,
	ScriptTypeMismatch = 7,
	ScriptBusy = 8,
	ScriptBackendFailure = 9
};

struct SIRScriptProgramHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
};

struct SIRScriptInstanceHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
};

struct SIRScriptSubscriptionHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
};

// All buffers in the host ABI have explicit byte length and alignment.
// A pointer must satisfy the declared alignment when the byte count is nonzero.
struct SIRScriptReadFrame
{
	const void *pData;
	uint32_t nBytes;
	uint32_t nAlignment;
};

struct SIRScriptWriteFrame
{
	void *pData;
	uint32_t nBytes;
	uint32_t nAlignment;
};

// Borrowed immutable cooked program. A successful source acquisition pins the
// view until the last backend unload finishes. The format ID identifies the
// cooked representation; the backend decides whether it supports that format.
struct SIRScriptProgramView
{
	uint64_t nProgramId;
	uint64_t nRevision;
	uint64_t nFormatId;
	const void *pData;
	uint64_t nBytes;
	uint32_t nAlignment;
};

// Engine-owned resource/GRDG adapter. Source callbacks are invoked on the
// script owner thread and may not reenter runtime lifecycle operations.
// A successful acquire must return a nonzero lease token. Its bytes and
// metadata remain valid until the matching release callback returns.
struct SIRScriptProgramSourceAPI
{
	uint32_t nABIRevision;
	void *pUser;
	SIRScriptResult ( *pAcquire )( void *, uint64_t, uint64_t, uint64_t, SIRScriptProgramView *, uint64_t * ) noexcept;
	void ( *pRelease )( void *, uint64_t ) noexcept;
};

// Backend-private tokens are opaque to the shared host. No VM pointer or
// language-specific object crosses this interface.
// One ABI-stable request keeps individual function signatures bounded.
struct SIRScriptInvokeRequest
{
	uint64_t nInstanceToken;
	uint64_t nMethodId;
	SIRScriptReadFrame arguments;
	SIRScriptWriteFrame result;
};

struct SIRScriptBackendAPI
{
	uint32_t nABIRevision;
	void *pUser;
	SIRScriptResult ( *pStart )( void * ) noexcept;
	void ( *pStop )( void * ) noexcept;
	SIRScriptResult ( *pLoadProgram )( void *, SIRScriptProgramView, uint64_t * ) noexcept;
	void ( *pUnloadProgram )( void *, uint64_t ) noexcept;
	SIRScriptResult ( *pCreateInstance )( void *, uint64_t, uint64_t, uint64_t * ) noexcept;
	SIRScriptResult ( *pInitializeInstance )( void *, uint64_t ) noexcept;
	void ( *pShutdownInstance )( void *, uint64_t ) noexcept;
	void ( *pDestroyInstance )( void *, uint64_t ) noexcept;
	SIRScriptResult ( *pInvoke )( void *, const SIRScriptInvokeRequest * ) noexcept;
};

#endif // __SIR_SCRIPT_TYPES_H__
