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

#ifndef __SIR_SCRIPT_BINDING_REGISTRY_H__
#define __SIR_SCRIPT_BINDING_REGISTRY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Public/SIRScriptTypes.h>

enum class SIRScriptTypeFlags : uint32_t
{
	ScriptTypePlainBytes = 1U << 0,
	ScriptTypeNoPointers = 1U << 1
};

struct SIRScriptTypeDescriptor
{
	uint64_t nTypeId;
	uint32_t nBytes;
	uint32_t nAlignment;
	uint32_t nFlags;
};

struct SIRScriptFunctionDescriptor
{
	uint64_t nFunctionId;
	uint64_t nSignatureId;
	uint64_t nArgumentsTypeId; // zero identifies the empty argument frame
	uint64_t nReturnTypeId; // zero identifies the void return frame
	uint32_t nOwnerLane;
	uint32_t nBindingRevision;
	uint32_t nEffects;
};

struct SIRScriptEventDescriptor
{
	uint64_t nEventTypeId;
	uint64_t nPayloadTypeId; // zero identifies an empty event payload
};

typedef SIRScriptResult ( *sirScriptNativeThunk_t )( void *, SIRScriptReadFrame, SIRScriptWriteFrame ) noexcept;

struct SIRScriptFunctionEntry
{
	SIRScriptFunctionDescriptor descriptor;
	sirScriptNativeThunk_t pInvoke;
	void *pUser;
};

// Typed request shared by GraphVM and native host dispatch. Descriptor
// layout, effects and revision remain owned by the published registry.
struct SIRScriptNativeInvocation
{
	uint64_t nFunctionId;
	uint64_t nSignatureId;
	uint32_t nBindingRevision;
	SIRScriptReadFrame arguments;
	SIRScriptWriteFrame result;
};

class SIRScriptBindingRegistry
{
public:
	SIRScriptBindingRegistry( void ) noexcept;

	SIRScriptResult registerType( const SIRScriptTypeDescriptor& descriptor ) noexcept;
	SIRScriptResult registerFunction( const SIRScriptFunctionDescriptor& descriptor, sirScriptNativeThunk_t pInvoke, void *pUser ) noexcept;
	SIRScriptResult registerEvent( const SIRScriptEventDescriptor& descriptor ) noexcept;
	SIRScriptResult publish( void ) noexcept;
	bool isPublished( void ) const noexcept;
	uint64_t schemaFingerprint( void ) const noexcept;
	bool describeFunction( uint64_t nFunctionId, SIRScriptFunctionDescriptor *pDescriptor ) const noexcept;
	bool hasEvent( uint64_t nEventTypeId ) const noexcept;
	SIRScriptResult validateEvent( uint64_t nEventTypeId, SIRScriptReadFrame payload ) const noexcept;
	SIRScriptResult validateQueuedEvent( uint64_t nEventTypeId, SIRScriptReadFrame payload ) const noexcept;
	SIRScriptResult validateQueuedFrame( uint64_t nTypeId, SIRScriptReadFrame frame ) const noexcept;
	SIRScriptResult invokeNative( const SIRScriptNativeInvocation& request ) const noexcept;

private:
	static constexpr uint32_t MAX_TYPES = 64;
	static constexpr uint32_t MAX_FUNCTIONS = 128;
	static constexpr uint32_t MAX_EVENTS = 64;

	const SIRScriptTypeDescriptor *findType( uint64_t nTypeId ) const noexcept;
	static bool isValidAlignment( uint32_t nAlignment ) noexcept;
	static bool checkReadFrame( SIRScriptReadFrame frame, uint32_t nBytes, uint32_t nAlignment ) noexcept;
	static bool checkWriteFrame( SIRScriptWriteFrame frame, uint32_t nBytes, uint32_t nAlignment ) noexcept;

	SIRScriptTypeDescriptor m_szTypes[MAX_TYPES];
	SIRScriptFunctionEntry m_szFunctions[MAX_FUNCTIONS];
	SIRScriptEventDescriptor m_szEvents[MAX_EVENTS];
	uint32_t m_nTypes;
	uint32_t m_nFunctions;
	uint32_t m_nEvents;
	uint64_t m_nSchemaFingerprint;
	bool m_bPublished;
};

#endif // __SIR_SCRIPT_BINDING_REGISTRY_H__
