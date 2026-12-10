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

#include <Scripting/Core/SIRScriptOptimizerWorker.h>

#include <stdlib.h>
#include <string.h>

SIRScriptOptimizerWorker::SIRScriptOptimizerWorker( void ) noexcept
	: m_pInputs( nullptr ),
	  m_pCache( nullptr ),
	  m_Backend{},
	  m_nMaximumOutputBytes( 0 ),
	  m_bProcessing( false )
{
}

SIRScriptResult SIRScriptOptimizerWorker::configure(
	SIRScriptOptimizerInputStore *pInputs,
	SIRScriptArtifactCache *pCache,
	const SIRScriptOptimizerBackendAPI& backend,
	uint64_t nMaximumOutputBytes
) noexcept
{
	if ( m_pInputs != nullptr ) {
		return SIRScriptResult::ScriptWrongState;
	}
	if ( pInputs == nullptr || pCache == nullptr || backend.nABIRevision != SIR_SCRIPT_OPT_BACKEND_ABI_REVISION || backend.pCompile == nullptr ||
		 backend.pRelease == nullptr || nMaximumOutputBytes == 0 || nMaximumOutputBytes > UINT32_MAX ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	m_pInputs = pInputs;
	m_pCache = pCache;
	m_Backend = backend;
	m_nMaximumOutputBytes = nMaximumOutputBytes;
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptOptimizerWorker::process( const SIRScriptOptimizationRequest& request, SIRScriptOptimizationReply *pReply ) noexcept
{
	if ( m_pInputs == nullptr || m_pCache == nullptr ) {
		return SIRScriptResult::ScriptWrongState;
	}
	if ( pReply == nullptr || m_bProcessing ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	uint8_t szWire[SIRScriptOptimizationProtocol::REQUEST_BYTES];
	memset( szWire, 0, sizeof( szWire ) );
	if ( SIRScriptOptimizationProtocol::encodeRequest( request, szWire ) != SIRScriptResult::ScriptOk ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	m_bProcessing = true;
	SIRScriptOptimizationReply reply{};
	reply.nJobId = request.nJobId;
	reply.eResult = SIRScriptResult::ScriptBackendFailure;
	uint64_t nRecipeBytes = 0;
	SIRScriptResult eResult = m_pInputs->inspect( request, &nRecipeBytes );
	if ( eResult != SIRScriptResult::ScriptOk ) {
		reply.eResult = eResult;
		*pReply = reply;
		m_bProcessing = false;
		return SIRScriptResult::ScriptOk;
	}
	if ( nRecipeBytes > SIZE_MAX || request.nInputBytes > SIZE_MAX ) {
		reply.eResult = SIRScriptResult::ScriptCapacityExceeded;
		*pReply = reply;
		m_bProcessing = false;
		return SIRScriptResult::ScriptOk;
	}
	void *pRecipe = malloc( static_cast<size_t>( nRecipeBytes ) );
	void *pInput = malloc( static_cast<size_t>( request.nInputBytes ) );
	if ( pRecipe == nullptr || pInput == nullptr ) {
		free( pRecipe );
		free( pInput );
		reply.eResult = SIRScriptResult::ScriptCapacityExceeded;
		*pReply = reply;
		m_bProcessing = false;
		return SIRScriptResult::ScriptOk;
	}
	SIRScriptOptimizerInputBuffers buffers = { pRecipe, nRecipeBytes, pInput, request.nInputBytes, 0 };
	eResult = m_pInputs->fetch( request, &buffers );
	if ( eResult == SIRScriptResult::ScriptOk ) {
		const SIRScriptOptimizerWorkView view = { &request, pRecipe, buffers.nRecipeBytes, pInput, request.nInputBytes };
		SIRScriptOptimizerOutput output{};
		eResult = m_Backend.pCompile( m_Backend.pUser, &view, &output );
		if ( eResult == SIRScriptResult::ScriptOk ) {
			if ( output.pBytes == nullptr || output.nBytes == 0 || output.nBytes > m_nMaximumOutputBytes || output.nAlignment == 0 ||
				 output.nAlignment > 4096 || ( output.nAlignment & ( output.nAlignment - 1 ) ) != 0 ||
				 ( reinterpret_cast<uintptr_t>( output.pBytes ) & ( output.nAlignment - 1 ) ) != 0 ) {
				eResult = SIRScriptResult::ScriptCapacityExceeded;
			} else {
				eResult = m_pCache->store( request.artifact, request.key, output.pBytes, output.nBytes, output.nAlignment, &reply.cached );
				if ( eResult == SIRScriptResult::ScriptDuplicate ) {
					eResult = SIRScriptResult::ScriptOk;
				}
			}
		}
		// The backend must be able to reclaim partial output after failure.
		m_Backend.pRelease( m_Backend.pUser, &output );
	}
	free( pRecipe );
	free( pInput );
	reply.eResult = eResult;
	if ( eResult != SIRScriptResult::ScriptOk ) {
		memset( &reply.cached, 0, sizeof( reply.cached ) );
	}
	*pReply = reply;
	m_bProcessing = false;
	return SIRScriptResult::ScriptOk;
}
