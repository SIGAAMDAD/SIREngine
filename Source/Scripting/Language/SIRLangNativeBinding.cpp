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

#include <Scripting/Language/SIRLangNativeBinding.h>

SIRLangVMError SIRLangInvokeNativeBinding( const SIRLangVMCall& call, SIRLangVMValue *pResult, void *pUser ) noexcept
{
	const SIRLangNativeBindingContext *pContext = static_cast<const SIRLangNativeBindingContext *>( pUser );
	if ( pContext == nullptr || pContext->pRegistry == nullptr || pContext->nBindingDigest == 0 ) {
		return SIRLangVMError::LangVmInvalidCapability;
	}
	const SIRScriptBindingRegistry *pRegistry = pContext->pRegistry;
	if ( !pRegistry->isPublished() || pRegistry->schemaFingerprint() != pContext->nBindingDigest || call.nArgumentCount > SIR_LANG_VM_MAX_PARAMETERS ) {
		return SIRLangVMError::LangVmInvalidCapability;
	}

	SIRScriptFunctionDescriptor descriptor{};
	if ( !pRegistry->describeFunction( call.nFunctionId, &descriptor ) ) {
		return SIRLangVMError::LangVmInvalidCapability;
	}
	if ( descriptor.nSignatureId != call.nSignatureId || descriptor.nBindingRevision != call.nBindingRevision || descriptor.nOwnerLane != call.nOwnerLane ||
		 descriptor.nOwnerLane != pContext->nOwnerLane || descriptor.nEffects != call.nEffects ) {
		return SIRLangVMError::LangVmInvalidCapability;
	}
	if ( call.nArgumentCount > 0 && call.pArguments == nullptr ) {
		return SIRLangVMError::LangVmInvalidArgument;
	}
	if ( descriptor.nReturnTypeId != 0 && pResult == nullptr ) {
		return SIRLangVMError::LangVmInvalidArgument;
	}

	const uint32_t nBytes = call.nArgumentCount * sizeof( SIRLangVMValue );
	const SIRScriptReadFrame arguments = {
		nBytes != 0 ? call.pArguments : nullptr, nBytes, nBytes != 0 ? static_cast<uint32_t>( alignof( SIRLangVMValue ) ) : 1 };
	const SIRScriptWriteFrame result = { descriptor.nReturnTypeId != 0 ? pResult : nullptr,
		descriptor.nReturnTypeId != 0 ? static_cast<uint32_t>( sizeof( SIRLangVMValue ) ) : 0,
		descriptor.nReturnTypeId != 0 ? static_cast<uint32_t>( alignof( SIRLangVMValue ) ) : 1 };
	const SIRScriptNativeInvocation request = { call.nFunctionId, call.nSignatureId, call.nBindingRevision, arguments, result };
	const SIRScriptResult eResult = pRegistry->invokeNative( request );
	return eResult == SIRScriptResult::ScriptOk ? SIRLangVMError::LangVmOk : SIRLangVMError::LangVmInvalidCapability;
}
