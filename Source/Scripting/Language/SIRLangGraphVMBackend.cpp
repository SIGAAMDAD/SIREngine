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

#include <Scripting/Language/SIRLangGraphVMBackend.h>

#include <string.h>

static SIRLangGraphVMProgramSlot *sirLangBackendProgram( SIRLangGraphVMBackend *pBackend, uint64_t nToken ) noexcept
{
	if ( pBackend == nullptr || pBackend->pPrograms == nullptr || nToken == 0 ) {
		return nullptr;
	}
	for ( uint32_t iProgram = 0; iProgram < pBackend->nProgramCapacity; ++iProgram ) {
		SIRLangGraphVMProgramSlot *pProgram = &pBackend->pPrograms[iProgram];
		if ( pProgram->bLoaded && pProgram->nToken == nToken ) {
			return pProgram;
		}
	}
	return nullptr;
}

static SIRLangGraphVMInstanceSlot *sirLangBackendInstance( SIRLangGraphVMBackend *pBackend, uint64_t nToken ) noexcept
{
	if ( pBackend == nullptr || pBackend->pInstances == nullptr || nToken == 0 ) {
		return nullptr;
	}
	for ( uint32_t iInstance = 0; iInstance < pBackend->nInstanceCapacity; ++iInstance ) {
		SIRLangGraphVMInstanceSlot *pInstance = &pBackend->pInstances[iInstance];
		if ( pInstance->bActive && pInstance->nToken == nToken ) {
			return pInstance;
		}
	}
	return nullptr;
}

static bool sirLangBackendNextToken( SIRLangGraphVMBackend *pBackend, uint64_t *pToken ) noexcept
{
	if ( pBackend->nTokenSequence == UINT64_MAX ) {
		return false;
	}
	*pToken = ++pBackend->nTokenSequence;
	return true;
}

static SIRScriptResult sirLangBackendStart( void *pContext ) noexcept
{
	SIRLangGraphVMBackend *pBackend = static_cast<SIRLangGraphVMBackend *>( pContext );
	if ( pBackend == nullptr || pBackend->bStarted ) {
		return SIRScriptResult::ScriptWrongState;
	}
	if ( pBackend->pPrograms == nullptr || pBackend->pInstances == nullptr || pBackend->nProgramCapacity == 0 || pBackend->nInstanceCapacity == 0 ||
		 pBackend->nFormatId == 0 || pBackend->nSchemaId == 0 || pBackend->nLayoutDigest == 0 || pBackend->nBindingDigest == 0 ||
		 pBackend->nFuelPerInvoke == 0 ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	for ( uint32_t iProgram = 0; iProgram < pBackend->nProgramCapacity; ++iProgram ) {
		if ( pBackend->pPrograms[iProgram].bLoaded ) {
			return SIRScriptResult::ScriptBusy;
		}
	}
	for ( uint32_t iInstance = 0; iInstance < pBackend->nInstanceCapacity; ++iInstance ) {
		if ( pBackend->pInstances[iInstance].bActive ) {
			return SIRScriptResult::ScriptBusy;
		}
	}
	pBackend->bStarted = true;
	return SIRScriptResult::ScriptOk;
}

static void sirLangBackendStop( void *pContext ) noexcept
{
	SIRLangGraphVMBackend *pBackend = static_cast<SIRLangGraphVMBackend *>( pContext );
	if ( pBackend != nullptr ) {
		pBackend->bStarted = false;
	}
}

static SIRScriptResult sirLangBackendLoad( void *pContext, SIRScriptProgramView view, uint64_t *pToken ) noexcept
{
	SIRLangGraphVMBackend *pBackend = static_cast<SIRLangGraphVMBackend *>( pContext );
	if ( pBackend == nullptr || !pBackend->bStarted ) {
		return SIRScriptResult::ScriptWrongState;
	}
	if ( pToken == nullptr || view.nFormatId != pBackend->nFormatId || view.pData == nullptr || view.nBytes > UINT32_MAX ||
		 view.nBytes < SIR_LANG_BYTECODE_HEADER_BYTES ) {
		return SIRScriptResult::ScriptTypeMismatch;
	}
	*pToken = 0;
	for ( uint32_t iProgram = 0; iProgram < pBackend->nProgramCapacity; ++iProgram ) {
		SIRLangGraphVMProgramSlot& slot = pBackend->pPrograms[iProgram];
		if ( slot.bLoaded ) {
			continue;
		}
		const SIRLangVMError eDecode = SIRLangDecodeGraphVM( static_cast<const uint8_t *>( view.pData ), static_cast<uint32_t>( view.nBytes ), &slot.storage );
		if ( eDecode != SIRLangVMError::LangVmOk ) {
			return SIRScriptResult::ScriptTypeMismatch;
		}
		const SIRLangCIRProgram& program = slot.storage.program;
		if ( program.nSchemaId != pBackend->nSchemaId || program.nLayoutDigest != pBackend->nLayoutDigest ||
			 program.nBindingDigest != pBackend->nBindingDigest ) {
			slot.storage.program = {};
			return SIRScriptResult::ScriptTypeMismatch;
		}
		if ( !sirLangBackendNextToken( pBackend, pToken ) ) {
			slot.storage.program = {};
			return SIRScriptResult::ScriptCapacityExceeded;
		}
		slot.nToken = *pToken;
		slot.nInstances = 0;
		slot.bLoaded = true;
		return SIRScriptResult::ScriptOk;
	}
	return SIRScriptResult::ScriptCapacityExceeded;
}

static void sirLangBackendUnload( void *pContext, uint64_t nToken ) noexcept
{
	SIRLangGraphVMBackend *pBackend = static_cast<SIRLangGraphVMBackend *>( pContext );
	SIRLangGraphVMProgramSlot *pProgram = sirLangBackendProgram( pBackend, nToken );
	if ( pProgram == nullptr || pProgram->nInstances != 0 ) {
		return;
	}
	pProgram->bLoaded = false;
	pProgram->nToken = 0;
	pProgram->storage.program = {};
}

static SIRScriptResult sirLangBackendCreate( void *pContext, uint64_t nProgramToken, uint64_t nOwnerId, uint64_t *pInstanceToken ) noexcept
{
	SIRLangGraphVMBackend *pBackend = static_cast<SIRLangGraphVMBackend *>( pContext );
	if ( pBackend == nullptr || !pBackend->bStarted || pInstanceToken == nullptr || nOwnerId == 0 ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	*pInstanceToken = 0;
	SIRLangGraphVMProgramSlot *pProgram = sirLangBackendProgram( pBackend, nProgramToken );
	if ( pProgram == nullptr ) {
		return SIRScriptResult::ScriptInvalidHandle;
	}
	for ( uint32_t iInstance = 0; iInstance < pBackend->nInstanceCapacity; ++iInstance ) {
		SIRLangGraphVMInstanceSlot& slot = pBackend->pInstances[iInstance];
		if ( slot.bActive ) {
			continue;
		}
		if ( !sirLangBackendNextToken( pBackend, pInstanceToken ) ) {
			return SIRScriptResult::ScriptCapacityExceeded;
		}
		slot.nToken = *pInstanceToken;
		slot.nOwnerId = nOwnerId;
		slot.iProgram = static_cast<uint32_t>( pProgram - pBackend->pPrograms );
		slot.bInitialized = false;
		slot.bActive = true;
		++pProgram->nInstances;
		return SIRScriptResult::ScriptOk;
	}
	return SIRScriptResult::ScriptCapacityExceeded;
}

static SIRScriptResult sirLangBackendInitialize( void *pContext, uint64_t nToken ) noexcept
{
	SIRLangGraphVMInstanceSlot *pInstance = sirLangBackendInstance( static_cast<SIRLangGraphVMBackend *>( pContext ), nToken );
	if ( pInstance == nullptr ) {
		return SIRScriptResult::ScriptInvalidHandle;
	}
	if ( pInstance->bInitialized ) {
		return SIRScriptResult::ScriptWrongState;
	}
	pInstance->bInitialized = true;
	return SIRScriptResult::ScriptOk;
}

static void sirLangBackendShutdown( void *pContext, uint64_t nToken ) noexcept
{
	SIRLangGraphVMInstanceSlot *pInstance = sirLangBackendInstance( static_cast<SIRLangGraphVMBackend *>( pContext ), nToken );
	if ( pInstance != nullptr ) {
		pInstance->bInitialized = false;
	}
}

static void sirLangBackendDestroy( void *pContext, uint64_t nToken ) noexcept
{
	SIRLangGraphVMBackend *pBackend = static_cast<SIRLangGraphVMBackend *>( pContext );
	SIRLangGraphVMInstanceSlot *pInstance = sirLangBackendInstance( pBackend, nToken );
	if ( pInstance == nullptr ) {
		return;
	}
	SIRLangGraphVMProgramSlot& program = pBackend->pPrograms[pInstance->iProgram];
	if ( program.nInstances != 0 ) {
		--program.nInstances;
	}
	pInstance->bInitialized = false;
	pInstance->bActive = false;
	pInstance->nToken = 0;
	pInstance->nOwnerId = 0;
}

static SIRScriptResult sirLangBackendInvoke( void *pContext, const SIRScriptInvokeRequest *pRequest ) noexcept
{
	SIRLangGraphVMBackend *pBackend = static_cast<SIRLangGraphVMBackend *>( pContext );
	if ( pBackend == nullptr || !pBackend->bStarted || pRequest == nullptr || pRequest->nMethodId == 0 ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	SIRLangGraphVMInstanceSlot *pInstance = sirLangBackendInstance( pBackend, pRequest->nInstanceToken );
	if ( pInstance == nullptr || !pInstance->bInitialized ) {
		return SIRScriptResult::ScriptInvalidHandle;
	}
	const SIRLangCIRProgram& program = pBackend->pPrograms[pInstance->iProgram].storage.program;
	const SIRLangCIRFunction *pFunction = nullptr;
	for ( uint32_t iFunction = 0; iFunction < program.nFunctionCount; ++iFunction ) {
		if ( program.pFunctions[iFunction].nFunctionId == pRequest->nMethodId ) {
			pFunction = &program.pFunctions[iFunction];
			break;
		}
	}
	if ( pFunction == nullptr ) {
		return SIRScriptResult::ScriptNotFound;
	}

	const uint32_t nExpectedBytes = pFunction->nParameterCount * sizeof( SIRLangVMValue );
	if ( pRequest->arguments.nBytes != nExpectedBytes || ( nExpectedBytes > 0 && pRequest->arguments.pData == nullptr ) ||
		 ( pFunction->eReturnType == SIRLangValueKind::LangValueVoid && pRequest->result.nBytes != 0 ) ||
		 ( pFunction->eReturnType != SIRLangValueKind::LangValueVoid &&
			 ( pRequest->result.nBytes != sizeof( SIRLangVMValue ) || pRequest->result.pData == nullptr ) ) ) {
		return SIRScriptResult::ScriptTypeMismatch;
	}
	SIRLangVMValue szArguments[SIR_LANG_VM_MAX_PARAMETERS];
	memset( szArguments, 0, sizeof( szArguments ) );
	if ( nExpectedBytes > 0 ) {
		memcpy( szArguments, pRequest->arguments.pData, nExpectedBytes );
	}

	SIRLangVMInvocation invocation{};
	invocation.nFunctionId = pRequest->nMethodId;
	invocation.pArguments = szArguments;
	invocation.nArgumentCount = pFunction->nParameterCount;
	invocation.nFuel = pBackend->nFuelPerInvoke;
	invocation.pInvokeNative = pBackend->pNativeCall;
	invocation.pUser = pBackend->pNativeUser;
	invocation.nExpectedLayoutDigest = pBackend->nLayoutDigest;
	invocation.nExpectedBindingDigest = pBackend->nBindingDigest;
	invocation.nOwnerLane = pBackend->nOwnerLane;
	const SIRLangVMRunResult result = SIRLangRunGraphVM( &program, invocation );
	if ( result.eError != SIRLangVMError::LangVmOk ) {
		return result.eError == SIRLangVMError::LangVmFuelExhausted ? SIRScriptResult::ScriptCapacityExceeded : SIRScriptResult::ScriptBackendFailure;
	}
	if ( pFunction->eReturnType != SIRLangValueKind::LangValueVoid ) {
		memcpy( pRequest->result.pData, &result.result, sizeof( result.result ) );
	}
	return SIRScriptResult::ScriptOk;
}

SIRScriptBackendAPI SIRLangGraphVMBackendAPI( SIRLangGraphVMBackend *pBackend ) noexcept
{
	SIRScriptBackendAPI api{};
	api.nABIRevision = SIR_SCRIPT_BACKEND_ABI_REVISION;
	api.pUser = pBackend;
	api.pStart = sirLangBackendStart;
	api.pStop = sirLangBackendStop;
	api.pLoadProgram = sirLangBackendLoad;
	api.pUnloadProgram = sirLangBackendUnload;
	api.pCreateInstance = sirLangBackendCreate;
	api.pInitializeInstance = sirLangBackendInitialize;
	api.pShutdownInstance = sirLangBackendShutdown;
	api.pDestroyInstance = sirLangBackendDestroy;
	api.pInvoke = sirLangBackendInvoke;
	return api;
}
