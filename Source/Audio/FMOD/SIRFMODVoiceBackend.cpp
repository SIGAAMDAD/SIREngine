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

#include <Audio/FMOD/SIRFMODVoiceBackend.h>
#include <Audio/FMOD/SIRFMODMixerBackend.h>
#include <Audio/FMOD/SIRFMODSnapshotBackend.h>
#include <Core/Containers/Detail/SIRRawStorage.h>
#include <cmath>
#include <stdlib.h>
#include <string.h>

SIRFMODVoiceBackend::~SIRFMODVoiceBackend( void ) noexcept
{
	shutdownCallback( this );
}

SIRAudioBackendOps SIRFMODVoiceBackend::getBackendOps( void ) noexcept
{
	return { 2, initializeCallback, shutdownCallback, submitCallback, drainCallback, updateCallback, capabilitiesCallback, submitSpatialCallback };
}

const SIRPlatformContextData& SIRFMODVoiceBackend::platformContext( void ) const noexcept
{
	return m_Platform;
}

SIRAudioResult SIRFMODVoiceBackend::configure(
	SIRFMODContext *pContext,
	const SIRContainerAllocator *pAllocator,
	const SIRFMODVoiceNativeOps& ops,
	uint32_t nMaxRegisteredEvents,
	uint32_t nMaxRegisteredParameters,
	uint32_t nMaxEmitters,
	uint32_t nMaxListeners,
	uint32_t nMaxEmitterParameters
) noexcept
{
	if ( m_bInitialized || m_pVoices != nullptr || pContext == nullptr || !pContext->isReady() || pAllocator == nullptr || pAllocator->pfnAllocate == nullptr ||
		 pAllocator->pfnDeallocate == nullptr || nMaxRegisteredEvents == 0 || ops.nAbiVersion != 4 ||
		 ( nMaxEmitterParameters != 0 && ( nMaxEmitters == 0 || nMaxRegisteredParameters == 0 ) ) || ops.resolveEvent == nullptr ||
		 ops.createInstance == nullptr || ops.startInstance == nullptr || ops.stopInstance == nullptr || ops.isStopped == nullptr ||
		 ops.releaseInstance == nullptr || ( nMaxRegisteredParameters != 0 && ( ops.setInstanceParameter == nullptr || ops.setGlobalParameter == nullptr ) ) ||
		 ( nMaxEmitters != 0 && ops.setInstanceSpatial == nullptr ) ||
		 ( nMaxListeners != 0 && ( ops.setListenerSpatial == nullptr || ops.setListenerCount == nullptr || ops.setListenerWeight == nullptr ) ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	if ( !SIRPlatformContext::capture( &m_Platform ) ) {
		return SIRAudioResult::AudioBackendError;
	}
	m_pContext = pContext;
	m_pAllocator = pAllocator;
	m_Ops = ops;
	m_nEventCapacity = nMaxRegisteredEvents;
	m_nParameterCapacity = nMaxRegisteredParameters;
	m_nEmitterCapacity = nMaxEmitters;
	m_nEmitterParameterCapacity = nMaxEmitterParameters;
	m_nListenerCapacity = nMaxListeners;
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODVoiceBackend::bindControllers( SIRFMODMixerBackend *pMixer, SIRFMODSnapshotBackend *pSnapshots ) noexcept
{
	if ( m_pContext == nullptr || !m_pContext->isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( m_bInitialized ) {
		return SIRAudioResult::AudioBusy;
	}
	if ( ( pMixer != nullptr && !pMixer->isBoundTo( m_pContext ) ) || ( pSnapshots != nullptr && !pSnapshots->isBoundTo( m_pContext ) ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	m_pMixerBackend = pMixer;
	m_pSnapshotBackend = pSnapshots;
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODVoiceBackend::initializeCallback( void *pContext, const SIRAudioBackendConfig *pConfig ) noexcept
{
	SIRFMODVoiceBackend *pBackend = static_cast<SIRFMODVoiceBackend *>( pContext );
	if ( pBackend == nullptr || pConfig == nullptr || pBackend->m_bInitialized || pBackend->m_pVoices != nullptr || pBackend->m_pContext == nullptr ||
		 !pBackend->m_pContext->isReady() || pBackend->m_pAllocator == nullptr || pConfig->nMaxVoices == 0 || pConfig->nCompletionCapacity < 2 ||
		 pConfig->nMaxVoices > UINT32_MAX / 2 || pConfig->nCompletionCapacity < pConfig->nMaxVoices * 2 ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	size_t nVoiceBytes = 0;
	size_t nEventBytes = 0;
	size_t nCompletionBytes = 0;
	size_t nParameterBytes = 0;
	size_t nEmitterBytes = 0;
	size_t nEmitterParameterBytes = 0;
	if ( !SIRRawStorage::checkedMultiply( pConfig->nMaxVoices, sizeof( SIRFMODVoiceSlot ), &nVoiceBytes ) ||
		 !SIRRawStorage::checkedMultiply( pBackend->m_nEventCapacity, sizeof( SIRFMODRegisteredEvent ), &nEventBytes ) ||
		 !SIRRawStorage::checkedMultiply( pConfig->nCompletionCapacity, sizeof( SIRAudioCompletion ), &nCompletionBytes ) ||
		 !SIRRawStorage::checkedMultiply( pBackend->m_nParameterCapacity, sizeof( SIRFMODParameterBinding ), &nParameterBytes ) ||
		 !SIRRawStorage::checkedMultiply( pBackend->m_nEmitterCapacity, sizeof( SIRFMODEmitterSpatial ), &nEmitterBytes ) ||
		 !SIRRawStorage::checkedMultiply( pBackend->m_nEmitterParameterCapacity, sizeof( SIRFMODEmitterParameter ), &nEmitterParameterBytes ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	void *pMemory = nullptr;
	if ( SIRRawStorage::tryAllocate( pBackend->m_pAllocator, nVoiceBytes, alignof( SIRFMODVoiceSlot ), &pMemory ) != SIRContainerResult::Ok ) {
		return SIRAudioResult::AudioCapacity;
	}
	pBackend->m_pVoices = static_cast<SIRFMODVoiceSlot *>( pMemory );
	pBackend->m_nVoiceCapacity = pConfig->nMaxVoices;
	memset( pBackend->m_pVoices, 0, nVoiceBytes );
	pMemory = nullptr;
	if ( SIRRawStorage::tryAllocate( pBackend->m_pAllocator, nEventBytes, alignof( SIRFMODRegisteredEvent ), &pMemory ) != SIRContainerResult::Ok ) {
		pBackend->releaseStorage();
		return SIRAudioResult::AudioCapacity;
	}
	pBackend->m_pEvents = static_cast<SIRFMODRegisteredEvent *>( pMemory );
	pMemory = nullptr;
	if ( SIRRawStorage::tryAllocate( pBackend->m_pAllocator, nCompletionBytes, alignof( SIRAudioCompletion ), &pMemory ) != SIRContainerResult::Ok ) {
		pBackend->releaseStorage();
		return SIRAudioResult::AudioCapacity;
	}
	pBackend->m_pCompletions = static_cast<SIRAudioCompletion *>( pMemory );
	pBackend->m_nCompletionCapacity = pConfig->nCompletionCapacity;
	if ( nParameterBytes != 0 ) {
		pMemory = nullptr;
		if ( SIRRawStorage::tryAllocate( pBackend->m_pAllocator, nParameterBytes, alignof( SIRFMODParameterBinding ), &pMemory ) != SIRContainerResult::Ok ) {
			pBackend->releaseStorage();
			return SIRAudioResult::AudioCapacity;
		}
		pBackend->m_pParameters = static_cast<SIRFMODParameterBinding *>( pMemory );
	}
	pBackend->m_nParameterCount = 0;
	if ( nEmitterBytes != 0 ) {
		pMemory = nullptr;
		if ( SIRRawStorage::tryAllocate( pBackend->m_pAllocator, nEmitterBytes, alignof( SIRFMODEmitterSpatial ), &pMemory ) != SIRContainerResult::Ok ) {
			pBackend->releaseStorage();
			return SIRAudioResult::AudioCapacity;
		}
		pBackend->m_pEmitters = static_cast<SIRFMODEmitterSpatial *>( pMemory );
		memset( pBackend->m_pEmitters, 0, nEmitterBytes );
	}
	if ( nEmitterParameterBytes != 0 ) {
		pMemory = nullptr;
		if ( SIRRawStorage::tryAllocate( pBackend->m_pAllocator, nEmitterParameterBytes, alignof( SIRFMODEmitterParameter ), &pMemory ) !=
			 SIRContainerResult::Ok ) {
			pBackend->releaseStorage();
			return SIRAudioResult::AudioCapacity;
		}
		pBackend->m_pEmitterParameters = static_cast<SIRFMODEmitterParameter *>( pMemory );
		memset( pBackend->m_pEmitterParameters, 0, nEmitterParameterBytes );
	}
	pBackend->m_nEmitterParameterCount = 0;
	if ( pBackend->m_nListenerCapacity != 0 ) {
		pBackend->m_nLastNativeResult =
			pBackend->m_Ops.setListenerCount( pBackend->m_Ops.pUserData, pBackend->m_pContext->m_pStudio, pBackend->m_nListenerCapacity );
		if ( pBackend->m_nLastNativeResult != 0 ) {
			pBackend->releaseStorage();
			return SIRAudioResult::AudioBackendError;
		}
		for ( uint32_t iListener = 0; iListener < pBackend->m_nListenerCapacity; ++iListener ) {
			pBackend->m_nLastNativeResult = pBackend->m_Ops.setListenerWeight( pBackend->m_Ops.pUserData, pBackend->m_pContext->m_pStudio, iListener, 0.0f );
			if ( pBackend->m_nLastNativeResult != 0 ) {
				pBackend->releaseStorage();
				return SIRAudioResult::AudioBackendError;
			}
		}
	}
	pBackend->m_iCompletionRead = 0;
	pBackend->m_iCompletionWrite = 0;
	pBackend->m_nCompletions = 0;
	pBackend->m_nReservedCompletions = 0;
	pBackend->m_nEventCount = 0;
	pBackend->m_nContextEpoch = pBackend->m_pContext->getEpoch();
	pBackend->m_nLastNativeResult = 0;
	pBackend->m_bInitialized = true;
	return SIRAudioResult::AudioOk;
}

void SIRFMODVoiceBackend::releaseStorage( void ) noexcept
{
	if ( m_pVoices != nullptr ) {
		SIRRawStorage::deallocate( m_pAllocator, m_pVoices, static_cast<size_t>( m_nVoiceCapacity * sizeof( SIRFMODVoiceSlot ) ), alignof( SIRFMODVoiceSlot ) );
	}
	if ( m_pEvents != nullptr ) {
		SIRRawStorage::deallocate(
			m_pAllocator, m_pEvents, static_cast<size_t>( m_nEventCapacity * sizeof( SIRFMODRegisteredEvent ) ), alignof( SIRFMODRegisteredEvent )
		);
	}
	if ( m_pEmitters != nullptr ) {
		SIRRawStorage::deallocate(
			m_pAllocator, m_pEmitters, static_cast<size_t>( m_nEmitterCapacity * sizeof( SIRFMODEmitterSpatial ) ), alignof( SIRFMODEmitterSpatial )
		);
	}
	if ( m_pEmitterParameters != nullptr ) {
		SIRRawStorage::deallocate(
			m_pAllocator,
			m_pEmitterParameters,
			static_cast<size_t>( m_nEmitterParameterCapacity * sizeof( SIRFMODEmitterParameter ) ),
			alignof( SIRFMODEmitterParameter )
		);
	}
	if ( m_pParameters != nullptr ) {
		SIRRawStorage::deallocate(
			m_pAllocator, m_pParameters, static_cast<size_t>( m_nParameterCapacity * sizeof( SIRFMODParameterBinding ) ), alignof( SIRFMODParameterBinding )
		);
	}
	if ( m_pCompletions != nullptr ) {
		SIRRawStorage::deallocate(
			m_pAllocator, m_pCompletions, static_cast<size_t>( m_nCompletionCapacity * sizeof( SIRAudioCompletion ) ), alignof( SIRAudioCompletion )
		);
	}
	m_pVoices = nullptr;
	m_pEvents = nullptr;
	m_pParameters = nullptr;
	m_pEmitters = nullptr;
	m_pEmitterParameters = nullptr;
	m_pCompletions = nullptr;
	m_nVoiceCapacity = 0;
	m_nCompletionCapacity = 0;
	m_nEventCount = 0;
	m_nParameterCount = 0;
	m_nEmitterParameterCount = 0;
	m_nCompletions = 0;
	m_nReservedCompletions = 0;
	m_bInitialized = false;
	m_nContextEpoch = 0;
}

void SIRFMODVoiceBackend::shutdownCallback( void *pContext ) noexcept
{
	SIRFMODVoiceBackend *pBackend = static_cast<SIRFMODVoiceBackend *>( pContext );
	if ( pBackend == nullptr ) {
		return;
	}
	if ( pBackend->m_pVoices != nullptr ) {
		for ( uint32_t iVoice = 0; iVoice < pBackend->m_nVoiceCapacity; ++iVoice ) {
			SIRFMODVoiceSlot& slot = pBackend->m_pVoices[iVoice];
			if ( slot.pInstance == nullptr ) {
				continue;
			}
			// The FMOD native release marks the instance for eventual destruction.
			// The owning Studio context outlives this backend and performs teardown.
			const int32_t nStop =
				slot.bStartFailed != 0 ? 0 : pBackend->m_Ops.stopInstance( pBackend->m_Ops.pUserData, slot.pInstance, SIRAudioStopMode::AudioStopImmediate );
			const int32_t nRelease = pBackend->m_Ops.releaseInstance( pBackend->m_Ops.pUserData, slot.pInstance );
			if ( nStop != 0 || nRelease != 0 ) {
				// BackendOps::shutdown is void. Never free ownership records if a
				// native instance cannot be relinquished safely.
				abort();
			}
			slot.pInstance = nullptr;
		}
	}
	pBackend->releaseStorage();
	pBackend->m_pMixerBackend = nullptr;
	pBackend->m_pSnapshotBackend = nullptr;
}

bool SIRFMODVoiceBackend::findEvent( uint64_t nEventId, uint32_t& iEvent ) const noexcept
{
	uint32_t iLow = 0;
	uint32_t iHigh = m_nEventCount;
	while ( iLow < iHigh ) {
		const uint32_t iMid = iLow + ( iHigh - iLow ) / 2;
		if ( m_pEvents[iMid].nEventId < nEventId ) {
			iLow = iMid + 1;
		} else {
			iHigh = iMid;
		}
	}
	iEvent = iLow;
	return iLow < m_nEventCount && m_pEvents[iLow].nEventId == nEventId;
}

bool SIRFMODVoiceBackend::findParameter( uint64_t nControlId, uint32_t& iParameter ) const noexcept
{
	uint32_t iLow = 0;
	uint32_t iHigh = m_nParameterCount;
	while ( iLow < iHigh ) {
		const uint32_t iMiddle = iLow + ( iHigh - iLow ) / 2;
		if ( m_pParameters[iMiddle].nControlId < nControlId ) {
			iLow = iMiddle + 1;
		} else {
			iHigh = iMiddle;
		}
	}
	iParameter = iLow;
	return iLow < m_nParameterCount && m_pParameters[iLow].nControlId == nControlId;
}

SIRAudioResult SIRFMODVoiceBackend::registerParameter( uint64_t nControlId, uint64_t nNativeId, SIRAudioControlScope eScope ) noexcept
{
	if ( !m_bInitialized || !m_pContext->isReady() || m_pContext->getEpoch() != m_nContextEpoch ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( nControlId == 0 || nNativeId == 0 ||
		 ( eScope != SIRAudioControlScope::AudioControlPlaying && eScope != SIRAudioControlScope::AudioControlGlobal &&
			 eScope != SIRAudioControlScope::AudioControlEmitter ) ||
		 ( eScope == SIRAudioControlScope::AudioControlEmitter && m_nEmitterParameterCapacity == 0 ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	uint32_t iInsert = 0;
	if ( findParameter( nControlId, iInsert ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	if ( m_nParameterCount >= m_nParameterCapacity ) {
		return SIRAudioResult::AudioCapacity;
	}
	if ( iInsert < m_nParameterCount ) {
		memmove( m_pParameters + iInsert + 1, m_pParameters + iInsert, static_cast<size_t>( m_nParameterCount - iInsert ) * sizeof( SIRFMODParameterBinding ) );
	}
	m_pParameters[iInsert] = { nControlId, nNativeId, eScope, {} };
	++m_nParameterCount;
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODVoiceBackend::unregisterParameter( uint64_t nControlId ) noexcept
{
	if ( !m_bInitialized ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	uint32_t iParameter = 0;
	if ( !findParameter( nControlId, iParameter ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	if ( iParameter + 1 < m_nParameterCount ) {
		memmove(
			m_pParameters + iParameter,
			m_pParameters + iParameter + 1,
			static_cast<size_t>( m_nParameterCount - iParameter - 1 ) * sizeof( SIRFMODParameterBinding )
		);
	}
	--m_nParameterCount;
	uint32_t iEmitterParameter = 0;
	while ( iEmitterParameter < m_nEmitterParameterCount ) {
		if ( m_pEmitterParameters[iEmitterParameter].nControlId != nControlId ) {
			++iEmitterParameter;
			continue;
		}
		if ( iEmitterParameter + 1 < m_nEmitterParameterCount ) {
			memmove(
				m_pEmitterParameters + iEmitterParameter,
				m_pEmitterParameters + iEmitterParameter + 1,
				static_cast<size_t>( m_nEmitterParameterCount - iEmitterParameter - 1 ) * sizeof( SIRFMODEmitterParameter )
			);
		}
		--m_nEmitterParameterCount;
	}
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODVoiceBackend::registerEvent( uint64_t nEventId, const char *szPath ) noexcept
{
	if ( !m_bInitialized || !m_pContext->isReady() || m_pContext->getEpoch() != m_nContextEpoch ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( nEventId == 0 || szPath == nullptr || szPath[0] == '\0' ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	uint32_t iInsert = 0;
	if ( findEvent( nEventId, iInsert ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	if ( m_nEventCount >= m_nEventCapacity ) {
		return SIRAudioResult::AudioCapacity;
	}
	void *pDescription = nullptr;
	m_nLastNativeResult = m_Ops.resolveEvent( m_Ops.pUserData, m_pContext->m_pStudio, szPath, &pDescription );
	if ( m_nLastNativeResult != 0 || pDescription == nullptr ) {
		return SIRAudioResult::AudioBackendError;
	}
	if ( iInsert < m_nEventCount ) {
		memmove( m_pEvents + iInsert + 1, m_pEvents + iInsert, static_cast<size_t>( m_nEventCount - iInsert ) * sizeof( SIRFMODRegisteredEvent ) );
	}
	m_pEvents[iInsert] = { nEventId, pDescription };
	++m_nEventCount;
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODVoiceBackend::unregisterEvent( uint64_t nEventId ) noexcept
{
	if ( !m_bInitialized ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	uint32_t iEvent = 0;
	if ( !findEvent( nEventId, iEvent ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	for ( uint32_t iVoice = 0; iVoice < m_nVoiceCapacity; ++iVoice ) {
		if ( m_pVoices[iVoice].pInstance != nullptr && m_pVoices[iVoice].nEventId == nEventId ) {
			return SIRAudioResult::AudioBusy;
		}
	}
	if ( iEvent + 1 < m_nEventCount ) {
		memmove( m_pEvents + iEvent, m_pEvents + iEvent + 1, static_cast<size_t>( m_nEventCount - iEvent - 1 ) * sizeof( SIRFMODRegisteredEvent ) );
	}
	--m_nEventCount;
	return SIRAudioResult::AudioOk;
}

bool SIRFMODVoiceBackend::writeCompletion( const SIRAudioCompletion& completion ) noexcept
{
	if ( m_nCompletions >= m_nCompletionCapacity ) {
		return false;
	}
	m_pCompletions[m_iCompletionWrite] = completion;
	m_iCompletionWrite = ( m_iCompletionWrite + 1 ) % m_nCompletionCapacity;
	++m_nCompletions;
	return true;
}

void SIRFMODVoiceBackend::clearEmitterParameters( SIRAudioEmitterHandle hEmitter ) noexcept
{
	uint32_t iParameter = 0;
	while ( iParameter < m_nEmitterParameterCount ) {
		const SIRAudioEmitterHandle hStored = m_pEmitterParameters[iParameter].hEmitter;
		if ( hStored.nSlot != hEmitter.nSlot || hStored.nGeneration != hEmitter.nGeneration || hStored.nEpoch != hEmitter.nEpoch ) {
			++iParameter;
			continue;
		}
		if ( iParameter + 1 < m_nEmitterParameterCount ) {
			memmove(
				m_pEmitterParameters + iParameter,
				m_pEmitterParameters + iParameter + 1,
				static_cast<size_t>( m_nEmitterParameterCount - iParameter - 1 ) * sizeof( SIRFMODEmitterParameter )
			);
		}
		--m_nEmitterParameterCount;
	}
}

SIRAudioResult SIRFMODVoiceBackend::applyEmitterParametersToNewInstance( void *pInstance, SIRAudioEmitterHandle hEmitter ) noexcept
{
	if ( hEmitter.nEpoch == 0 ) {
		return SIRAudioResult::AudioOk;
	}
	for ( uint32_t iParameter = 0; iParameter < m_nEmitterParameterCount; ++iParameter ) {
		const SIRFMODEmitterParameter& entry = m_pEmitterParameters[iParameter];
		if ( entry.hEmitter.nSlot != hEmitter.nSlot || entry.hEmitter.nGeneration != hEmitter.nGeneration || entry.hEmitter.nEpoch != hEmitter.nEpoch ) {
			continue;
		}
		uint32_t iBinding = 0;
		if ( !findParameter( entry.nControlId, iBinding ) || m_pParameters[iBinding].eScope != SIRAudioControlScope::AudioControlEmitter ) {
			continue;
		}
		m_nLastNativeResult = m_Ops.setInstanceParameter( m_Ops.pUserData, pInstance, m_pParameters[iBinding].nNativeId, entry.fValue );
		if ( m_nLastNativeResult != 0 ) {
			return SIRAudioResult::AudioBackendError;
		}
	}
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODVoiceBackend::updateEmitterParameter( const SIRAudioCommand& command ) noexcept
{
	const SIRAudioEmitterHandle hEmitter = command.hEmitter;
	if ( hEmitter.nEpoch == 0 || hEmitter.nGeneration == 0 || hEmitter.nSlot >= m_nEmitterCapacity ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	uint32_t iBinding = 0;
	if ( !findParameter( command.nControlId, iBinding ) || m_pParameters[iBinding].eScope != SIRAudioControlScope::AudioControlEmitter ) {
		return SIRAudioResult::AudioUnsupported;
	}
	uint32_t iEntry = 0;
	for ( ; iEntry < m_nEmitterParameterCount; ++iEntry ) {
		const SIRFMODEmitterParameter& entry = m_pEmitterParameters[iEntry];
		if ( entry.nControlId == command.nControlId && entry.hEmitter.nSlot == hEmitter.nSlot && entry.hEmitter.nGeneration == hEmitter.nGeneration &&
			 entry.hEmitter.nEpoch == hEmitter.nEpoch ) {
			break;
		}
	}
	if ( iEntry == m_nEmitterParameterCount ) {
		if ( m_nEmitterParameterCount >= m_nEmitterParameterCapacity ) {
			return SIRAudioResult::AudioCapacity;
		}
		++m_nEmitterParameterCount;
	}
	SIRFMODEmitterParameter& entry = m_pEmitterParameters[iEntry];
	entry.hEmitter = hEmitter;
	entry.nControlId = command.nControlId;
	entry.fValue = command.fValue;
	entry.bDirty = 0;
	SIRAudioResult eResult = SIRAudioResult::AudioOk;
	for ( uint32_t iVoice = 0; iVoice < m_nVoiceCapacity; ++iVoice ) {
		const SIRFMODVoiceSlot& slot = m_pVoices[iVoice];
		if ( slot.pInstance == nullptr || slot.bStartFailed != 0 || slot.hEmitter.nSlot != hEmitter.nSlot ||
			 slot.hEmitter.nGeneration != hEmitter.nGeneration || slot.hEmitter.nEpoch != hEmitter.nEpoch ) {
			continue;
		}
		m_nLastNativeResult = m_Ops.setInstanceParameter( m_Ops.pUserData, slot.pInstance, m_pParameters[iBinding].nNativeId, entry.fValue );
		if ( m_nLastNativeResult != 0 ) {
			entry.bDirty = 1;
			eResult = SIRAudioResult::AudioBackendError;
		}
	}
	return eResult;
}

SIRAudioResult SIRFMODVoiceBackend::submitOne( const SIRAudioCommand& command ) noexcept
{
	if ( command.eType == SIRAudioCommandType::AudioCommandSetBusVolume || command.eType == SIRAudioCommandType::AudioCommandSetBusMute ||
		 command.eType == SIRAudioCommandType::AudioCommandSetVcaVolume ) {
		if ( m_pMixerBackend == nullptr ) {
			return SIRAudioResult::AudioUnsupported;
		}
		SIRAudioResult eResult = SIRAudioResult::AudioUnsupported;
		if ( command.eType == SIRAudioCommandType::AudioCommandSetBusVolume ) {
			eResult = m_pMixerBackend->setBusVolume( command.nControlId, command.fValue );
		} else if ( command.eType == SIRAudioCommandType::AudioCommandSetBusMute ) {
			eResult = m_pMixerBackend->setBusMute( command.nControlId, command.fValue != 0.0f );
		} else {
			eResult = m_pMixerBackend->setVCAVolume( command.nControlId, command.fValue );
		}
		m_nLastNativeResult = m_pMixerBackend->getLastNativeResult();
		return eResult;
	}
	if ( command.eType == SIRAudioCommandType::AudioCommandStartSnapshot || command.eType == SIRAudioCommandType::AudioCommandStopSnapshot ) {
		if ( m_pSnapshotBackend == nullptr ) {
			return SIRAudioResult::AudioUnsupported;
		}
		const SIRAudioResult eResult = command.eType == SIRAudioCommandType::AudioCommandStartSnapshot
										   ? m_pSnapshotBackend->startSnapshot( command.nEventId )
										   : m_pSnapshotBackend->stopSnapshot( command.nEventId, command.eStopMode );
		m_nLastNativeResult = m_pSnapshotBackend->getLastNativeResult();
		return eResult;
	}
	if ( command.eType == SIRAudioCommandType::AudioCommandReleaseEmitter ) {
		if ( command.hEmitter.nSlot >= m_nEmitterCapacity || command.hEmitter.nGeneration == 0 || command.hEmitter.nEpoch == 0 ) {
			return SIRAudioResult::AudioInvalidHandle;
		}
		SIRFMODEmitterSpatial& emitter = m_pEmitters[command.hEmitter.nSlot];
		if ( emitter.bHasAttributes != 0 && emitter.hEmitter.nEpoch == command.hEmitter.nEpoch &&
			 emitter.hEmitter.nGeneration == command.hEmitter.nGeneration ) {
			emitter = {};
		}
		clearEmitterParameters( command.hEmitter );
		return SIRAudioResult::AudioOk;
	}
	if ( command.eType == SIRAudioCommandType::AudioCommandReleaseListener ) {
		if ( command.hEmitter.nSlot >= m_nListenerCapacity || command.hEmitter.nGeneration == 0 || command.hEmitter.nEpoch == 0 ) {
			return SIRAudioResult::AudioInvalidHandle;
		}
		m_nLastNativeResult = m_Ops.setListenerWeight( m_Ops.pUserData, m_pContext->m_pStudio, command.hEmitter.nSlot, 0.0f );
		return m_nLastNativeResult == 0 ? SIRAudioResult::AudioOk : SIRAudioResult::AudioBackendError;
	}
	if ( command.eType == SIRAudioCommandType::AudioCommandSetEmitterParameter ) {
		return updateEmitterParameter( command );
	}
	if ( command.eType == SIRAudioCommandType::AudioCommandSetGlobalParameter ) {
		uint32_t iParameter = 0;
		if ( !findParameter( command.nControlId, iParameter ) || m_pParameters[iParameter].eScope != SIRAudioControlScope::AudioControlGlobal ||
			 m_Ops.setGlobalParameter == nullptr ) {
			return SIRAudioResult::AudioUnsupported;
		}
		m_nLastNativeResult = m_Ops.setGlobalParameter( m_Ops.pUserData, m_pContext->m_pStudio, m_pParameters[iParameter].nNativeId, command.fValue );
		return m_nLastNativeResult == 0 ? SIRAudioResult::AudioOk : SIRAudioResult::AudioBackendError;
	}
	if ( command.eType == SIRAudioCommandType::AudioCommandPlay ) {
		if ( command.hPlaying.nSlot >= m_nVoiceCapacity || command.hPlaying.nGeneration == 0 || command.hPlaying.nEpoch == 0 ) {
			return SIRAudioResult::AudioInvalidHandle;
		}
		SIRFMODVoiceSlot& slot = m_pVoices[command.hPlaying.nSlot];
		if ( slot.pInstance != nullptr ) {
			return SIRAudioResult::AudioCapacity;
		}
		uint32_t iEvent = 0;
		if ( !findEvent( command.nEventId, iEvent ) ) {
			return SIRAudioResult::AudioInvalidArgument;
		}
		// Reserve both the start and terminal records before creating a voice.
		// Later commands can never consume a live instance's terminal credit.
		if ( static_cast<uint64_t>( m_nCompletions ) + m_nReservedCompletions + 2 > m_nCompletionCapacity ) {
			return SIRAudioResult::AudioCapacity;
		}
		void *pInstance = nullptr;
		m_nLastNativeResult = m_Ops.createInstance( m_Ops.pUserData, m_pEvents[iEvent].pDescription, &pInstance );
		if ( m_nLastNativeResult != 0 || pInstance == nullptr ) {
			if ( pInstance != nullptr ) {
				// On a failed create with a nonnull native instance, retain ownership
				// until release has succeeded. Do not discard the slot on failure.
				slot.pInstance = pInstance;
				slot.bStartFailed = 1;
			}
			return SIRAudioResult::AudioBackendError;
		}
		slot.pInstance = pInstance;
		slot.hPlaying = command.hPlaying;
		slot.hEmitter = command.hEmitter;
		slot.bSpatialDirty = 0;
		slot.nEventId = command.nEventId;
		slot.nStartSequence = command.nSequence;
		slot.nStopSequence = 0;
		slot.bStopRequested = 0;
		slot.bStartFailed = 0;
		if ( command.hEmitter.nEpoch != 0 ) {
			if ( command.hEmitter.nSlot >= m_nEmitterCapacity ) {
				slot.bStartFailed = 1;
				const int32_t nRelease = m_Ops.releaseInstance( m_Ops.pUserData, pInstance );
				if ( nRelease == 0 ) {
					slot = {};
				} else {
					m_nLastNativeResult = nRelease;
				}
				return SIRAudioResult::AudioInvalidHandle;
			}
			const SIRFMODEmitterSpatial& emitter = m_pEmitters[command.hEmitter.nSlot];
			if ( emitter.bHasAttributes != 0 && emitter.hEmitter.nGeneration == command.hEmitter.nGeneration &&
				 emitter.hEmitter.nEpoch == command.hEmitter.nEpoch ) {
				m_nLastNativeResult = m_Ops.setInstanceSpatial( m_Ops.pUserData, pInstance, &emitter.attributes );
				if ( m_nLastNativeResult != 0 ) {
					slot.bStartFailed = 1;
					const int32_t nRelease = m_Ops.releaseInstance( m_Ops.pUserData, pInstance );
					if ( nRelease == 0 ) {
						slot = {};
					} else {
						m_nLastNativeResult = nRelease;
					}
					return SIRAudioResult::AudioBackendError;
				}
			}
		}
		const SIRAudioResult eParameters = applyEmitterParametersToNewInstance( pInstance, command.hEmitter );
		if ( eParameters != SIRAudioResult::AudioOk ) {
			slot.bStartFailed = 1;
			const int32_t nRelease = m_Ops.releaseInstance( m_Ops.pUserData, pInstance );
			if ( nRelease == 0 ) {
				slot = {};
			} else {
				m_nLastNativeResult = nRelease;
			}
			return eParameters;
		}
		m_nLastNativeResult = m_Ops.startInstance( m_Ops.pUserData, pInstance );
		if ( m_nLastNativeResult != 0 ) {
			slot.bStartFailed = 1;
			const int32_t nRelease = m_Ops.releaseInstance( m_Ops.pUserData, pInstance );
			if ( nRelease == 0 ) {
				slot = {};
			} else {
				m_nLastNativeResult = nRelease;
			}
			return SIRAudioResult::AudioBackendError;
		}
		++m_nReservedCompletions;
		SIRAudioCompletion completion{};
		completion.hPlaying = command.hPlaying;
		completion.nSequence = command.nSequence;
		completion.eResult = SIRAudioResult::AudioOk;
		completion.eType = SIRAudioCompletionType::AudioCompletionStarted;
		if ( !writeCompletion( completion ) ) {
			abort();
		}
		return SIRAudioResult::AudioOk;
	}
	if ( command.eType == SIRAudioCommandType::AudioCommandStop || command.eType == SIRAudioCommandType::AudioCommandSetParameter ||
		 command.eType == SIRAudioCommandType::AudioCommandSetPlayingVolume || command.eType == SIRAudioCommandType::AudioCommandSetPlayingPitch ||
		 command.eType == SIRAudioCommandType::AudioCommandSetPlayingPaused || command.eType == SIRAudioCommandType::AudioCommandSeekPlayingTimeline ) {
		if ( command.hPlaying.nSlot >= m_nVoiceCapacity ) {
			return SIRAudioResult::AudioInvalidHandle;
		}
		SIRFMODVoiceSlot& slot = m_pVoices[command.hPlaying.nSlot];
		if ( slot.pInstance == nullptr || slot.bStartFailed != 0 || slot.hPlaying.nGeneration != command.hPlaying.nGeneration ||
			 slot.hPlaying.nEpoch != command.hPlaying.nEpoch ) {
			return SIRAudioResult::AudioInvalidHandle;
		}
		if ( command.eType == SIRAudioCommandType::AudioCommandSetParameter ) {
			uint32_t iParameter = 0;
			if ( !findParameter( command.nControlId, iParameter ) || m_pParameters[iParameter].eScope != SIRAudioControlScope::AudioControlPlaying ||
				 m_Ops.setInstanceParameter == nullptr ) {
				return SIRAudioResult::AudioUnsupported;
			}
			m_nLastNativeResult = m_Ops.setInstanceParameter( m_Ops.pUserData, slot.pInstance, m_pParameters[iParameter].nNativeId, command.fValue );
			return m_nLastNativeResult == 0 ? SIRAudioResult::AudioOk : SIRAudioResult::AudioBackendError;
		}
		if ( command.eType != SIRAudioCommandType::AudioCommandStop ) {
			if ( command.eType == SIRAudioCommandType::AudioCommandSetPlayingVolume ) {
				if ( m_Ops.setInstanceVolume == nullptr ) {
					return SIRAudioResult::AudioUnsupported;
				}
				m_nLastNativeResult = m_Ops.setInstanceVolume( m_Ops.pUserData, slot.pInstance, command.fValue );
			} else if ( command.eType == SIRAudioCommandType::AudioCommandSetPlayingPitch ) {
				if ( m_Ops.setInstancePitch == nullptr ) {
					return SIRAudioResult::AudioUnsupported;
				}
				m_nLastNativeResult = m_Ops.setInstancePitch( m_Ops.pUserData, slot.pInstance, command.fValue );
			} else if ( command.eType == SIRAudioCommandType::AudioCommandSetPlayingPaused ) {
				if ( m_Ops.setInstancePaused == nullptr ) {
					return SIRAudioResult::AudioUnsupported;
				}
				m_nLastNativeResult = m_Ops.setInstancePaused( m_Ops.pUserData, slot.pInstance, command.fValue != 0.0f ? 1 : 0 );
			} else {
				if ( m_Ops.setInstanceTimeline == nullptr ) {
					return SIRAudioResult::AudioUnsupported;
				}
				m_nLastNativeResult = m_Ops.setInstanceTimeline( m_Ops.pUserData, slot.pInstance, static_cast<int32_t>( command.nControlId ) );
			}
			return m_nLastNativeResult == 0 ? SIRAudioResult::AudioOk : SIRAudioResult::AudioBackendError;
		}
		if ( slot.bStopRequested != 0 ) {
			return SIRAudioResult::AudioInvalidHandle;
		}
		m_nLastNativeResult = m_Ops.stopInstance( m_Ops.pUserData, slot.pInstance, command.eStopMode );
		if ( m_nLastNativeResult != 0 ) {
			return SIRAudioResult::AudioBackendError;
		}
		slot.nStopSequence = command.nSequence;
		slot.bStopRequested = 1;
		return SIRAudioResult::AudioPending;
	}
	return SIRAudioResult::AudioUnsupported;
}

SIRAudioResult SIRFMODVoiceBackend::submitCallback( void *pContext, const SIRAudioCommand *pCommands, uint32_t nCount ) noexcept
{
	SIRFMODVoiceBackend *pBackend = static_cast<SIRFMODVoiceBackend *>( pContext );
	if ( pBackend == nullptr || !pBackend->m_bInitialized || pBackend->m_pContext == nullptr || !pBackend->m_pContext->isReady() ||
		 pBackend->m_pContext->getEpoch() != pBackend->m_nContextEpoch || ( nCount != 0 && pCommands == nullptr ) ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	// The portable engine currently submits exactly one command at a time.
	// Refuse batches to preserve a single result per command, with no partial success.
	if ( nCount != 1 ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	return pBackend->submitOne( pCommands[0] );
}

uint32_t SIRFMODVoiceBackend::drainCallback( void *pContext, SIRAudioCompletion *pOutput, uint32_t nCapacity ) noexcept
{
	SIRFMODVoiceBackend *pBackend = static_cast<SIRFMODVoiceBackend *>( pContext );
	if ( pBackend == nullptr || !pBackend->m_bInitialized || ( nCapacity != 0 && pOutput == nullptr ) ) {
		return 0;
	}
	uint32_t nOut = 0;
	while ( nOut < nCapacity && pBackend->m_nCompletions != 0 ) {
		pOutput[nOut] = pBackend->m_pCompletions[pBackend->m_iCompletionRead];
		pBackend->m_iCompletionRead = ( pBackend->m_iCompletionRead + 1 ) % pBackend->m_nCompletionCapacity;
		--pBackend->m_nCompletions;
		++nOut;
	}
	return nOut;
}

void SIRFMODVoiceBackend::pollVoices( void ) noexcept
{
	for ( uint32_t iVoice = 0; iVoice < m_nVoiceCapacity; ++iVoice ) {
		SIRFMODVoiceSlot& slot = m_pVoices[iVoice];
		if ( slot.pInstance == nullptr ) {
			continue;
		}
		if ( slot.bStartFailed != 0 ) {
			m_nLastNativeResult = m_Ops.releaseInstance( m_Ops.pUserData, slot.pInstance );
			if ( m_nLastNativeResult == 0 ) {
				slot = {};
			}
			continue;
		}
		uint8_t bStopped = 0;
		m_nLastNativeResult = m_Ops.isStopped( m_Ops.pUserData, slot.pInstance, &bStopped );
		if ( m_nLastNativeResult != 0 || bStopped == 0 ) {
			continue;
		}
		m_nLastNativeResult = m_Ops.releaseInstance( m_Ops.pUserData, slot.pInstance );
		if ( m_nLastNativeResult != 0 ) {
			continue;
		}
		SIRAudioCompletion completion{};
		completion.hPlaying = slot.hPlaying;
		completion.nSequence = slot.bStopRequested != 0 ? slot.nStopSequence : slot.nStartSequence;
		completion.eResult = SIRAudioResult::AudioOk;
		completion.eType = slot.bStopRequested != 0 ? SIRAudioCompletionType::AudioCompletionStopped : SIRAudioCompletionType::AudioCompletionFinished;
		--m_nReservedCompletions;
		if ( !writeCompletion( completion ) ) {
			abort();
		}
		slot = {};
	}
}

void SIRFMODVoiceBackend::retryEmitterParameters( void ) noexcept
{
	for ( uint32_t iParameter = 0; iParameter < m_nEmitterParameterCount; ++iParameter ) {
		SIRFMODEmitterParameter& entry = m_pEmitterParameters[iParameter];
		if ( entry.bDirty == 0 ) {
			continue;
		}
		uint32_t iBinding = 0;
		if ( !findParameter( entry.nControlId, iBinding ) || m_pParameters[iBinding].eScope != SIRAudioControlScope::AudioControlEmitter ) {
			entry.bDirty = 0;
			continue;
		}
		entry.bDirty = 0;
		for ( uint32_t iVoice = 0; iVoice < m_nVoiceCapacity; ++iVoice ) {
			const SIRFMODVoiceSlot& slot = m_pVoices[iVoice];
			if ( slot.pInstance == nullptr || slot.bStartFailed != 0 || slot.hEmitter.nSlot != entry.hEmitter.nSlot ||
				 slot.hEmitter.nGeneration != entry.hEmitter.nGeneration || slot.hEmitter.nEpoch != entry.hEmitter.nEpoch ) {
				continue;
			}
			m_nLastNativeResult = m_Ops.setInstanceParameter( m_Ops.pUserData, slot.pInstance, m_pParameters[iBinding].nNativeId, entry.fValue );
			if ( m_nLastNativeResult != 0 ) {
				entry.bDirty = 1;
			}
		}
	}
}

void SIRFMODVoiceBackend::retrySpatial( void ) noexcept
{
	for ( uint32_t iVoice = 0; iVoice < m_nVoiceCapacity; ++iVoice ) {
		SIRFMODVoiceSlot& slot = m_pVoices[iVoice];
		if ( slot.pInstance == nullptr || slot.bStartFailed != 0 || slot.bSpatialDirty == 0 || slot.hEmitter.nSlot >= m_nEmitterCapacity ) {
			continue;
		}
		const SIRFMODEmitterSpatial& emitter = m_pEmitters[slot.hEmitter.nSlot];
		if ( emitter.bHasAttributes == 0 || emitter.hEmitter.nGeneration != slot.hEmitter.nGeneration || emitter.hEmitter.nEpoch != slot.hEmitter.nEpoch ) {
			continue;
		}
		m_nLastNativeResult = m_Ops.setInstanceSpatial( m_Ops.pUserData, slot.pInstance, &emitter.attributes );
		if ( m_nLastNativeResult == 0 ) {
			slot.bSpatialDirty = 0;
		}
	}
}

void SIRFMODVoiceBackend::updateCallback( void *pContext ) noexcept
{
	SIRFMODVoiceBackend *pBackend = static_cast<SIRFMODVoiceBackend *>( pContext );
	if ( pBackend == nullptr || !pBackend->m_bInitialized || !pBackend->m_pContext->isReady() ||
		 pBackend->m_pContext->getEpoch() != pBackend->m_nContextEpoch ) {
		return;
	}
	const SIRFMODContextResult eResult = pBackend->m_pContext->update();
	if ( eResult != SIRFMODContextResult::FmodOk ) {
		pBackend->m_nLastNativeResult = pBackend->m_pContext->getLastNativeResult();
		return;
	}
	pBackend->retrySpatial();
	pBackend->retryEmitterParameters();
	pBackend->pollVoices();
}

uint64_t SIRFMODVoiceBackend::capabilitiesCallback( const void * ) noexcept
{
	return 0;
}

SIRAudioResult SIRFMODVoiceBackend::submitSpatialCallback( void *pContext, const SIRAudioCommand *pCommand, const SIRAudioAttributes *pAttributes ) noexcept
{
	SIRFMODVoiceBackend *pBackend = static_cast<SIRFMODVoiceBackend *>( pContext );
	if ( pBackend == nullptr || !pBackend->m_bInitialized || pBackend->m_pContext == nullptr || !pBackend->m_pContext->isReady() ||
		 pBackend->m_pContext->getEpoch() != pBackend->m_nContextEpoch ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( pCommand == nullptr || pAttributes == nullptr ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	const float *pVectors[4] = { pAttributes->fPosition, pAttributes->fVelocity, pAttributes->fForward, pAttributes->fUp };
	for ( uint32_t iVector = 0; iVector < 4; ++iVector ) {
		for ( uint32_t iComponent = 0; iComponent < 3; ++iComponent ) {
			if ( !std::isfinite( pVectors[iVector][iComponent] ) ) {
				return SIRAudioResult::AudioInvalidArgument;
			}
		}
	}
	if ( pCommand->hEmitter.nGeneration == 0 || pCommand->hEmitter.nEpoch == 0 ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	if ( pCommand->eType == SIRAudioCommandType::AudioCommandSetListenerAttributes ) {
		if ( pCommand->hEmitter.nSlot >= pBackend->m_nListenerCapacity ) {
			return SIRAudioResult::AudioInvalidHandle;
		}
		pBackend->m_nLastNativeResult =
			pBackend->m_Ops.setListenerSpatial( pBackend->m_Ops.pUserData, pBackend->m_pContext->m_pStudio, pCommand->hEmitter.nSlot, pAttributes );
		if ( pBackend->m_nLastNativeResult != 0 ) {
			return SIRAudioResult::AudioBackendError;
		}
		pBackend->m_nLastNativeResult =
			pBackend->m_Ops.setListenerWeight( pBackend->m_Ops.pUserData, pBackend->m_pContext->m_pStudio, pCommand->hEmitter.nSlot, 1.0f );
		return pBackend->m_nLastNativeResult == 0 ? SIRAudioResult::AudioOk : SIRAudioResult::AudioBackendError;
	}
	if ( pCommand->eType != SIRAudioCommandType::AudioCommandSetAttributes || pCommand->hEmitter.nSlot >= pBackend->m_nEmitterCapacity ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	SIRFMODEmitterSpatial& emitter = pBackend->m_pEmitters[pCommand->hEmitter.nSlot];
	emitter.hEmitter = pCommand->hEmitter;
	emitter.attributes = *pAttributes;
	emitter.bHasAttributes = 1;
	SIRAudioResult eResult = SIRAudioResult::AudioOk;
	for ( uint32_t iVoice = 0; iVoice < pBackend->m_nVoiceCapacity; ++iVoice ) {
		SIRFMODVoiceSlot& slot = pBackend->m_pVoices[iVoice];
		if ( slot.pInstance == nullptr || slot.bStartFailed != 0 || slot.hEmitter.nSlot != pCommand->hEmitter.nSlot ||
			 slot.hEmitter.nGeneration != pCommand->hEmitter.nGeneration || slot.hEmitter.nEpoch != pCommand->hEmitter.nEpoch ) {
			continue;
		}
		pBackend->m_nLastNativeResult = pBackend->m_Ops.setInstanceSpatial( pBackend->m_Ops.pUserData, slot.pInstance, pAttributes );
		slot.bSpatialDirty = pBackend->m_nLastNativeResult != 0 ? 1 : 0;
		if ( pBackend->m_nLastNativeResult != 0 ) {
			eResult = SIRAudioResult::AudioBackendError;
		}
	}
	return eResult;
}

bool SIRFMODVoiceBackend::isInitialized( void ) const noexcept
{
	return m_bInitialized;
}

bool SIRFMODVoiceBackend::isEventInUse( uint64_t nEventId ) const noexcept
{
	for ( uint32_t iVoice = 0; iVoice < m_nVoiceCapacity; ++iVoice ) {
		if ( m_pVoices[iVoice].pInstance != nullptr && m_pVoices[iVoice].nEventId == nEventId ) {
			return true;
		}
	}
	return false;
}

uint32_t SIRFMODVoiceBackend::getActiveVoiceCount( void ) const noexcept
{
	uint32_t nCount = 0;
	for ( uint32_t iVoice = 0; iVoice < m_nVoiceCapacity; ++iVoice ) {
		if ( m_pVoices[iVoice].pInstance != nullptr ) {
			++nCount;
		}
	}
	return nCount;
}

SIRAudioResult SIRFMODVoiceBackend::getPlayingTimeline( SIRAudioPlayingHandle hPlaying, uint32_t& nMilliseconds ) noexcept
{
	nMilliseconds = 0;
	if ( !m_bInitialized || m_pContext == nullptr || !m_pContext->isReady() || m_pContext->getEpoch() != m_nContextEpoch ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( hPlaying.nSlot >= m_nVoiceCapacity || m_Ops.getInstanceTimeline == nullptr ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	const SIRFMODVoiceSlot& slot = m_pVoices[hPlaying.nSlot];
	if ( slot.pInstance == nullptr || slot.bStartFailed != 0 || slot.hPlaying.nEpoch != hPlaying.nEpoch || slot.hPlaying.nGeneration != hPlaying.nGeneration ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	int32_t nPosition = 0;
	m_nLastNativeResult = m_Ops.getInstanceTimeline( m_Ops.pUserData, slot.pInstance, &nPosition );
	if ( m_nLastNativeResult != 0 ) {
		return SIRAudioResult::AudioBackendError;
	}
	nMilliseconds = static_cast<uint32_t>( nPosition < 0 ? 0 : nPosition );
	return SIRAudioResult::AudioOk;
}

int32_t SIRFMODVoiceBackend::getLastNativeResult( void ) const noexcept
{
	return m_nLastNativeResult;
}
