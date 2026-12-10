/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include "SIRAudioMockBackend.h"

SIRAudioMockBackend::SIRAudioMockBackend( const SIRContainerAllocator *pAllocator ) noexcept : m_pAllocator( pAllocator )
{
}

SIRAudioBackendOps SIRAudioMockBackend::getOps( void ) noexcept
{
	return { 2,
	         initializeCallback,
	         shutdownCallback,
	         submitCallback,
	         drainCallback,
	         updateCallback,
	         capabilitiesCallback,
	         submitSpatialCallback };
}

sirAudioResult_t SIRAudioMockBackend::initializeCallback( void *pContext, const SIRAudioBackendConfig *pConfig ) noexcept
{
	SIRAudioMockBackend *pBackend = ( SIRAudioMockBackend * )pContext;
	if ( pBackend == nullptr || pConfig == nullptr || pBackend->m_bInitialized ||
	     !pBackend->m_Completions.initialize( pBackend->m_pAllocator, pConfig->nCompletionCapacity ) ) {
		return AudioCapacity;
	}
	pBackend->m_bInitialized = true;
	pBackend->m_nSubmitted = 0;
	pBackend->m_nSpatialUpdates = 0;
	return AudioOk;
}

void SIRAudioMockBackend::shutdownCallback( void *pContext ) noexcept
{
	SIRAudioMockBackend *pBackend = ( SIRAudioMockBackend * )pContext;
	if ( pBackend != nullptr ) {
		pBackend->m_bInitialized = false;
		pBackend->m_bFailNextPlay = false;
		pBackend->m_bFailNextStop = false;
		pBackend->m_bFailNextRelease = false;
		pBackend->m_Completions.shutdown();
	}
}

sirAudioResult_t SIRAudioMockBackend::submitCallback( void *pContext, const SIRAudioCommand *pCommands, uint32_t nCount ) noexcept
{
	SIRAudioMockBackend *pBackend = ( SIRAudioMockBackend * )pContext;
	if ( pBackend == nullptr || !pBackend->m_bInitialized || ( pCommands == nullptr && nCount != 0 ) ) {
		return AudioInvalidArgument;
	}
	for ( uint32_t iCommand = 0; iCommand < nCount; ++iCommand ) {
		const SIRAudioCommand& command = pCommands[iCommand];
		++pBackend->m_nSubmitted;
		if ( ( command.eType == AudioCommandReleaseEmitter || command.eType == AudioCommandReleaseListener ) &&
		     pBackend->m_bFailNextRelease ) {
			pBackend->m_bFailNextRelease = false;
			return AudioBackendError;
		}
		if ( command.eType != AudioCommandPlay && command.eType != AudioCommandStop ) {
			continue;
		}
		if ( command.eType == AudioCommandStop && pBackend->m_bFailNextStop ) {
			pBackend->m_bFailNextStop = false;
			return AudioBackendError;
		}
		SIRAudioCompletion completion = {};
		completion.hPlaying = command.hPlaying;
		completion.nSequence = command.nSequence;
		if ( command.eType == AudioCommandStop ) {
			completion.eType = AudioCompletionStopped;
			completion.eResult = AudioOk;
		} else if ( pBackend->m_bFailNextPlay ) {
			pBackend->m_bFailNextPlay = false;
			completion.eType = AudioCompletionFailed;
			completion.eResult = AudioBackendError;
		} else {
			completion.eType = AudioCompletionStarted;
			completion.eResult = AudioOk;
		}
		if ( !pBackend->m_Completions.tryPush( completion ) ) {
			return AudioCapacity;
		}
	}
	return AudioOk;
}

uint32_t SIRAudioMockBackend::drainCallback( void *pContext, SIRAudioCompletion *pOutput, uint32_t nCapacity ) noexcept
{
	SIRAudioMockBackend *pBackend = ( SIRAudioMockBackend * )pContext;
	if ( pBackend == nullptr || pOutput == nullptr ) {
		return 0;
	}
	uint32_t nCount = 0;
	while ( nCount < nCapacity && pBackend->m_Completions.tryPop( pOutput[nCount] ) ) {
		++nCount;
	}
	return nCount;
}

void SIRAudioMockBackend::updateCallback( void * ) noexcept
{
}

uint64_t SIRAudioMockBackend::capabilitiesCallback( const void * ) noexcept
{
	return 0;
}

void SIRAudioMockBackend::failNextPlay( void ) noexcept
{
	m_bFailNextPlay = true;
}

sirAudioResult_t SIRAudioMockBackend::submitSpatialCallback( void *pContext, const SIRAudioCommand *pCommand,
                                                             const SIRAudioAttributes *pAttributes ) noexcept
{
	SIRAudioMockBackend *pBackend = ( SIRAudioMockBackend * )pContext;
	if ( pBackend == nullptr || !pBackend->m_bInitialized || pCommand == nullptr || pAttributes == nullptr ) {
		return AudioInvalidArgument;
	}
	++pBackend->m_nSpatialUpdates;
	pBackend->m_LastAttributes = *pAttributes;
	pBackend->m_eLastSpatialType = pCommand->eType;
	return AudioOk;
}

uint32_t SIRAudioMockBackend::getSpatialUpdateCount( void ) const noexcept
{
	return m_nSpatialUpdates;
}

sirAudioCommandType_t SIRAudioMockBackend::getLastSpatialType( void ) const noexcept
{
	return m_eLastSpatialType;
}

SIRAudioAttributes SIRAudioMockBackend::getLastAttributes( void ) const noexcept
{
	return m_LastAttributes;
}

void SIRAudioMockBackend::failNextRelease( void ) noexcept
{
	m_bFailNextRelease = true;
}

uint64_t SIRAudioMockBackend::getSubmittedCount( void ) const noexcept
{
	return m_nSubmitted;
}

void SIRAudioMockBackend::failNextStop( void ) noexcept
{
	m_bFailNextStop = true;
}

bool SIRAudioMockBackend::injectCompletion( const SIRAudioCompletion& completion ) noexcept
{
	return m_bInitialized && m_Completions.tryPush( completion );
}
