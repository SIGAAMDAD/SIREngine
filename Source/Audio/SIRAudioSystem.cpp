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

#include <Audio/SIRAudioSystem.h>
#include <atomic>
#include <Audio/SIRAudioResources.h>

#include <Core/Containers/Detail/SIRRawStorage.h>
#include <limits.h>
#include <cmath>

static std::atomic<uint64_t> s_nAudioEpoch = std::atomic<uint64_t>( 1 );

SIRAudioSystem::~SIRAudioSystem( void ) noexcept
{
	shutdown();
}

SIRAudioResult SIRAudioSystem::initialize(
	const SIRAudioSystemConfig& config,
	const SIRContainerAllocator *pAllocator,
	const SIRAudioBackendOps& backend,
	void *pBackendContext,
	const SIRAudioResourceStore *pResources
) noexcept
{
	if ( ( pResources != nullptr && !pResources->isLoaded() ) || m_bInitialized || m_pPlaying != nullptr || backend.nAbiVersion != 2 ||
		 backend.submitSpatial == nullptr || backend.initialize == nullptr || backend.shutdown == nullptr || backend.submit == nullptr ||
		 backend.drainCompletions == nullptr || backend.update == nullptr || backend.getCapabilities == nullptr || pBackendContext == nullptr ||
		 config.nMaxPlaying == 0 || config.nMaxPlaying > std::numeric_limits<uint32_t>::max() / 2 || config.nCommandCapacity < 2 ||
		 config.nCriticalCapacity < 2 || config.nCompletionCapacity < 2 ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	size_t nBytes = 0;
	if ( !SIRRawStorage::checkedMultiply( config.nMaxPlaying, sizeof( SIRAudioPlayingSlot ), &nBytes ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	void *pMemory = nullptr;
	if ( SIRRawStorage::tryAllocate( pAllocator, nBytes, alignof( SIRAudioPlayingSlot ), &pMemory ) != SIRContainerResult::Ok ) {
		return SIRAudioResult::AudioCapacity;
	}
	m_pPlaying = static_cast<SIRAudioPlayingSlot *>( pMemory );
	m_pAllocator = pAllocator;

	m_nPlayingCapacity = config.nMaxPlaying;
	m_nNextSlot = 0;
	memset( m_pPlaying, 0, nBytes );
	if ( config.nMaxEmitters != 0 ) {
		size_t nEmitterBytes = 0;
		void *pEmitters = nullptr;
		if ( !SIRRawStorage::checkedMultiply( config.nMaxEmitters, sizeof( SIRAudioSpatialSlot ), &nEmitterBytes ) ||
			 SIRRawStorage::tryAllocate( pAllocator, nEmitterBytes, alignof( SIRAudioSpatialSlot ), &pEmitters ) != SIRContainerResult::Ok ) {
			shutdown();
			return SIRAudioResult::AudioCapacity;
		}
		m_pEmitters = static_cast<SIRAudioSpatialSlot *>( pEmitters );
		m_nEmitterCapacity = config.nMaxEmitters;
		memset( m_pEmitters, 0, nEmitterBytes );
	}
	if ( config.nMaxListeners != 0 ) {
		size_t nListenerBytes = 0;
		void *pListeners = nullptr;
		if ( !SIRRawStorage::checkedMultiply( config.nMaxListeners, sizeof( SIRAudioSpatialSlot ), &nListenerBytes ) ||
			 SIRRawStorage::tryAllocate( pAllocator, nListenerBytes, alignof( SIRAudioSpatialSlot ), &pListeners ) != SIRContainerResult::Ok ) {
			shutdown();
			return SIRAudioResult::AudioCapacity;
		}
		m_pListeners = static_cast<SIRAudioSpatialSlot *>( pListeners );
		m_nListenerCapacity = config.nMaxListeners;
		memset( m_pListeners, 0, nListenerBytes );
	}
	if ( !m_Commands.initialize( pAllocator, config.nCommandCapacity ) || !m_CriticalCommands.initialize( pAllocator, config.nCriticalCapacity ) ) {
		shutdown();
		return SIRAudioResult::AudioCapacity;
	}
	if ( !SIRPlatformContext::capture( &m_Platform ) ) {
		shutdown();
		return SIRAudioResult::AudioBackendError;
	}
	m_Backend = backend;
	m_pBackendContext = pBackendContext;
	const SIRAudioBackendConfig backendConfig = { config.nMaxPlaying, config.nCompletionCapacity };
	const SIRAudioResult eResult = m_Backend.initialize( m_pBackendContext, &backendConfig );
	if ( eResult != SIRAudioResult::AudioOk ) {
		shutdown();
		return eResult;
	}
	m_pResources = pResources;
	m_nResourceEpoch = pResources == nullptr ? 0 : pResources->getEpoch();
	m_nEpoch = s_nAudioEpoch.fetch_add( 1, std::memory_order_relaxed );
	m_nNextSequence.store( 1, std::memory_order_relaxed );
	m_bInitialized = true;
	return SIRAudioResult::AudioOk;
}

const SIRPlatformContextData& SIRAudioSystem::platformContext( void ) const noexcept
{
	return m_Platform;
}

void SIRAudioSystem::setLifecycleCallback( SIRAudioLifecycleCallback callback ) noexcept
{
	// Only the update owner may replace the callback; producers continue
	// to submit commands without retaining pointers to callback state.
	m_LifecycleCallback = callback;
}

void SIRAudioSystem::shutdown( void ) noexcept
{
	// All producers and the update owner must already be quiesced.
	if ( m_pBackendContext != nullptr && m_Backend.shutdown != nullptr ) {
		m_Backend.shutdown( m_pBackendContext );
	}
	m_Backend = {};
	m_pBackendContext = nullptr;
	m_pResources = nullptr;
	m_LifecycleCallback = {};
	m_nResourceEpoch = 0;
	m_bInitialized = false;
	m_nEpoch = 0;
	m_Platform = {};
	m_Commands.shutdown();
	m_CriticalCommands.shutdown();
	if ( m_pEmitters != nullptr ) {
		SIRRawStorage::deallocate(
			m_pAllocator, m_pEmitters, static_cast<size_t>( m_nEmitterCapacity * sizeof( SIRAudioSpatialSlot ) ), alignof( SIRAudioSpatialSlot )
		);
	}
	if ( m_pListeners != nullptr ) {
		SIRRawStorage::deallocate(
			m_pAllocator, m_pListeners, static_cast<size_t>( m_nListenerCapacity * sizeof( SIRAudioSpatialSlot ) ), alignof( SIRAudioSpatialSlot )
		);
	}
	m_pEmitters = nullptr;
	m_pListeners = nullptr;
	m_nEmitterCapacity = 0;
	m_nListenerCapacity = 0;
	m_nNextEmitterSlot = 0;
	m_nNextListenerSlot = 0;
	if ( m_pPlaying != nullptr ) {
		SIRRawStorage::deallocate(
			m_pAllocator, m_pPlaying, static_cast<size_t>( m_nPlayingCapacity * sizeof( SIRAudioPlayingSlot ) ), alignof( SIRAudioPlayingSlot )
		);
	}
	m_pPlaying = nullptr;
	m_pAllocator = nullptr;
	m_nPlayingCapacity = 0;
	m_nNextSlot = 0;
}

bool SIRAudioSystem::isValid( SIRAudioPlayingHandle hPlaying ) const noexcept
{
	return m_bInitialized && hPlaying.nEpoch == m_nEpoch && hPlaying.nSlot < m_nPlayingCapacity && hPlaying.nGeneration != 0 &&
		   m_pPlaying[hPlaying.nSlot].nGeneration == hPlaying.nGeneration && m_pPlaying[hPlaying.nSlot].eState != SIRAudioPlaybackState::AudioPlaybackFree;
}

bool SIRAudioSystem::isValidEmitter( SIRAudioEmitterHandle hEmitter ) const noexcept
{
	return m_bInitialized && hEmitter.nEpoch == m_nEpoch && hEmitter.nSlot < m_nEmitterCapacity && hEmitter.nGeneration != 0 &&
		   m_pEmitters[hEmitter.nSlot].nGeneration == hEmitter.nGeneration && m_pEmitters[hEmitter.nSlot].eState == SIRAudioSpatialState::AudioSpatialActive;
}

bool SIRAudioSystem::isValidListener( SIRAudioListenerHandle hListener ) const noexcept
{
	return m_bInitialized && hListener.nEpoch == m_nEpoch && hListener.nSlot < m_nListenerCapacity && hListener.nGeneration != 0 &&
		   m_pListeners[hListener.nSlot].nGeneration == hListener.nGeneration &&
		   m_pListeners[hListener.nSlot].eState == SIRAudioSpatialState::AudioSpatialActive;
}

void SIRAudioSystem::markTerminal( SIRAudioPlayingSlot& slot, SIRAudioPlaybackState eState ) noexcept
{
	if ( slot.eState != SIRAudioPlaybackState::AudioPlaybackFinished && slot.eState != SIRAudioPlaybackState::AudioPlaybackFailed &&
		 slot.hEmitter.nEpoch == m_nEpoch && slot.hEmitter.nSlot < m_nEmitterCapacity ) {
		SIRAudioSpatialSlot& emitter = m_pEmitters[slot.hEmitter.nSlot];
		if ( emitter.nGeneration == slot.hEmitter.nGeneration && emitter.nActiveVoices != 0 ) {
			--emitter.nActiveVoices;
		}
	}
	slot.eState = eState;
}

void SIRAudioSystem::applyReleaseResult( const SIRAudioCommand& command, SIRAudioResult eResult ) noexcept
{
	if ( command.eType != SIRAudioCommandType::AudioCommandReleaseEmitter && command.eType != SIRAudioCommandType::AudioCommandReleaseListener ) {
		return;
	}
	const bool bEmitter = command.eType == SIRAudioCommandType::AudioCommandReleaseEmitter;
	SIRAudioSpatialSlot *pSlots = bEmitter ? m_pEmitters : m_pListeners;
	const uint32_t nCapacity = bEmitter ? m_nEmitterCapacity : m_nListenerCapacity;
	if ( command.hEmitter.nEpoch != m_nEpoch || command.hEmitter.nSlot >= nCapacity ) {
		return;
	}
	SIRAudioSpatialSlot& slot = pSlots[command.hEmitter.nSlot];
	if ( slot.nGeneration == command.hEmitter.nGeneration && slot.eState == SIRAudioSpatialState::AudioSpatialReleasing ) {
		slot.eState = ( eResult == SIRAudioResult::AudioOk ) ? SIRAudioSpatialState::AudioSpatialFree : SIRAudioSpatialState::AudioSpatialActive;
	}
}

static bool isValidAudioAttributes( const SIRAudioAttributes& attributes ) noexcept
{
	const float *pVectors[4] = { attributes.fPosition, attributes.fVelocity, attributes.fForward, attributes.fUp };
	for ( uint32_t iVector = 0; iVector < 4; ++iVector ) {
		for ( uint32_t iComponent = 0; iComponent < 3; ++iComponent ) {
			if ( !std::isfinite( pVectors[iVector][iComponent] ) ) {
				return false;
			}
		}
	}
	return true;
}

SIRAudioResult SIRAudioSystem::enqueue( SIRAudioCommand& command, bool bCritical, const SIRAudioAttributes *pAttributes ) noexcept
{
	if ( !m_bInitialized ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	command.nSequence = m_nNextSequence.fetch_add( 1, std::memory_order_relaxed );
	if ( bCritical ) {
		return m_CriticalCommands.tryPush( command ) ? SIRAudioResult::AudioPending : SIRAudioResult::AudioCapacity;
	}
	SIRAudioPacket packet{};
	packet.command = command;
	if ( pAttributes != nullptr ) {
		packet.attributes = *pAttributes;
	}
	return m_Commands.tryPush( packet ) ? SIRAudioResult::AudioPending : SIRAudioResult::AudioCapacity;
}

SIRAudioResult SIRAudioSystem::playEvent( uint64_t nEventId, SIRAudioEmitterHandle hEmitter, SIRAudioPlayingHandle& hPlaying ) noexcept
{
	hPlaying = {};
	if ( !m_bInitialized ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( hEmitter.nEpoch == 0 ) {
		if ( hEmitter.nSlot != 0 || hEmitter.nGeneration != 0 ) {
			return SIRAudioResult::AudioInvalidHandle;
		}
	} else if ( !isValidEmitter( hEmitter ) ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	if ( nEventId == 0 ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	if ( m_pResources != nullptr ) {
		if ( m_pResources->getEpoch() != m_nResourceEpoch ) {
			return SIRAudioResult::AudioInvalidHandle;
		}
		SIRAudioEventRecord event{};
		if ( !m_pResources->findEvent( nEventId, event ) ) {
			return SIRAudioResult::AudioInvalidArgument;
		}
	}
	for ( uint32_t nAttempt = 0; nAttempt < m_nPlayingCapacity; ++nAttempt ) {
		const uint32_t iSlot = ( m_nNextSlot + nAttempt ) % m_nPlayingCapacity;
		SIRAudioPlayingSlot& slot = m_pPlaying[iSlot];
		if ( slot.eState != SIRAudioPlaybackState::AudioPlaybackFree && slot.eState != SIRAudioPlaybackState::AudioPlaybackFinished &&
			 slot.eState != SIRAudioPlaybackState::AudioPlaybackFailed ) {
			continue;
		}
		if ( slot.nGeneration == std::numeric_limits<uint32_t>::max() ) {
			continue;
		}
		const SIRAudioPlayingHandle candidate = { iSlot, slot.nGeneration + 1, m_nEpoch };
		SIRAudioCommand command{};
		command.eType = SIRAudioCommandType::AudioCommandPlay;
		command.nEventId = nEventId;
		command.hEmitter = hEmitter;
		command.hPlaying = candidate;
		const SIRAudioResult eResult = enqueue( command, false );
		if ( eResult != SIRAudioResult::AudioPending ) {
			return eResult;
		}
		slot.hEmitter = hEmitter;
		if ( hEmitter.nEpoch != 0 ) {
			++m_pEmitters[hEmitter.nSlot].nActiveVoices;
		}
		slot.nGeneration = candidate.nGeneration;
		slot.nStartSequence = command.nSequence;
		slot.nStopSequence = 0;
		slot.eState = SIRAudioPlaybackState::AudioPlaybackQueued;
		m_nNextSlot = iSlot + 1 == m_nPlayingCapacity ? 0 : iSlot + 1;
		hPlaying = candidate;
		return SIRAudioResult::AudioPending;
	}
	return SIRAudioResult::AudioCapacity;
}

SIRAudioResult SIRAudioSystem::stopEvent( SIRAudioPlayingHandle hPlaying, SIRAudioStopMode eMode ) noexcept
{
	if ( !isValid( hPlaying ) ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	if ( m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackFinished ||
		 m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackFailed ||
		 m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackStopping ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	SIRAudioCommand command{};
	command.eType = SIRAudioCommandType::AudioCommandStop;
	command.hPlaying = hPlaying;
	command.eStopMode = eMode;
	const SIRAudioResult eResult = enqueue( command, true );
	if ( eResult == SIRAudioResult::AudioPending ) {
		SIRAudioPlayingSlot& slot = m_pPlaying[hPlaying.nSlot];
		slot.nStopSequence = command.nSequence;
		slot.eStateBeforeStop = slot.eState;
		slot.eState = SIRAudioPlaybackState::AudioPlaybackStopping;
	}
	return eResult;
}

SIRAudioResult SIRAudioSystem::setParameter( SIRAudioPlayingHandle hPlaying, uint64_t nParameterId, float fValue ) noexcept
{
	if ( !isValid( hPlaying ) || m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackFinished ||
		 m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackFailed ||
		 m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackStopping ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	if ( nParameterId == 0 ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	if ( m_pResources != nullptr ) {
		if ( m_pResources->getEpoch() != m_nResourceEpoch ) {
			return SIRAudioResult::AudioInvalidHandle;
		}
		const SIRAudioResult eValidation = m_pResources->validateControl( nParameterId, SIRAudioControlScope::AudioControlPlaying, fValue );
		if ( eValidation != SIRAudioResult::AudioOk ) {
			return eValidation;
		}
	}
	SIRAudioCommand command{};
	command.eType = SIRAudioCommandType::AudioCommandSetParameter;
	command.hPlaying = hPlaying;
	command.nControlId = nParameterId;
	command.fValue = fValue;
	return enqueue( command, false );
}

SIRAudioResult SIRAudioSystem::setPlayingVolume( SIRAudioPlayingHandle hPlaying, float fVolume ) noexcept
{
	if ( !isValid( hPlaying ) || m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackFinished ||
		 m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackFailed ||
		 m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackStopping ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	if ( !std::isfinite( fVolume ) || fVolume < 0.0f || fVolume > 4.0f ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	SIRAudioCommand command{};
	command.eType = SIRAudioCommandType::AudioCommandSetPlayingVolume;
	command.hPlaying = hPlaying;
	command.fValue = fVolume;
	return enqueue( command, false );
}

SIRAudioResult SIRAudioSystem::setPlayingPitch( SIRAudioPlayingHandle hPlaying, float fPitch ) noexcept
{
	if ( !isValid( hPlaying ) || m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackFinished ||
		 m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackFailed ||
		 m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackStopping ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	if ( !std::isfinite( fPitch ) || fPitch <= 0.0f || fPitch > 4.0f ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	SIRAudioCommand command{};
	command.eType = SIRAudioCommandType::AudioCommandSetPlayingPitch;
	command.hPlaying = hPlaying;
	command.fValue = fPitch;
	return enqueue( command, false );
}

SIRAudioResult SIRAudioSystem::setPlayingPaused( SIRAudioPlayingHandle hPlaying, bool bPaused ) noexcept
{
	if ( !isValid( hPlaying ) || m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackFinished ||
		 m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackFailed ||
		 m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackStopping ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	SIRAudioCommand command{};
	command.eType = SIRAudioCommandType::AudioCommandSetPlayingPaused;
	command.hPlaying = hPlaying;
	command.fValue = bPaused ? 1.0f : 0.0f;
	return enqueue( command, false );
}

SIRAudioResult SIRAudioSystem::seekPlayingTimeline( SIRAudioPlayingHandle hPlaying, uint32_t nMilliseconds ) noexcept
{
	if ( !isValid( hPlaying ) || m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackFinished ||
		 m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackFailed ||
		 m_pPlaying[hPlaying.nSlot].eState == SIRAudioPlaybackState::AudioPlaybackStopping ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	if ( nMilliseconds > 0x7FFFFFFFU ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	SIRAudioCommand command{};
	command.eType = SIRAudioCommandType::AudioCommandSeekPlayingTimeline;
	command.hPlaying = hPlaying;
	command.nControlId = nMilliseconds;
	return enqueue( command, false );
}

SIRAudioResult SIRAudioSystem::registerEmitter( SIRAudioEmitterHandle& hEmitter ) noexcept
{
	hEmitter = {};
	if ( !m_bInitialized ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	for ( uint32_t nAttempt = 0; nAttempt < m_nEmitterCapacity; ++nAttempt ) {
		const uint32_t iSlot = ( m_nNextEmitterSlot + nAttempt ) % m_nEmitterCapacity;
		SIRAudioSpatialSlot& slot = m_pEmitters[iSlot];
		if ( slot.eState != SIRAudioSpatialState::AudioSpatialFree || slot.nGeneration == UINT32_MAX ) {
			continue;
		}
		++slot.nGeneration;
		slot.nActiveVoices = 0;
		slot.eState = SIRAudioSpatialState::AudioSpatialActive;
		hEmitter = { iSlot, slot.nGeneration, m_nEpoch };
		m_nNextEmitterSlot = iSlot + 1 == m_nEmitterCapacity ? 0 : iSlot + 1;
		return SIRAudioResult::AudioOk;
	}
	return SIRAudioResult::AudioCapacity;
}

SIRAudioResult SIRAudioSystem::releaseEmitter( SIRAudioEmitterHandle hEmitter ) noexcept
{
	if ( !isValidEmitter( hEmitter ) ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	SIRAudioSpatialSlot& slot = m_pEmitters[hEmitter.nSlot];
	if ( slot.nActiveVoices != 0 ) {
		return SIRAudioResult::AudioBusy;
	}
	SIRAudioCommand command{};
	command.eType = SIRAudioCommandType::AudioCommandReleaseEmitter;
	command.hEmitter = hEmitter;
	const SIRAudioResult eResult = enqueue( command, true );
	if ( eResult == SIRAudioResult::AudioPending ) {
		slot.eState = SIRAudioSpatialState::AudioSpatialReleasing;
	}
	return eResult;
}

SIRAudioResult SIRAudioSystem::setEmitterAttributes( SIRAudioEmitterHandle hEmitter, const SIRAudioAttributes& attributes ) noexcept
{
	if ( !isValidEmitter( hEmitter ) ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	if ( !isValidAudioAttributes( attributes ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	SIRAudioCommand command{};
	command.eType = SIRAudioCommandType::AudioCommandSetAttributes;
	command.hEmitter = hEmitter;
	return enqueue( command, false, &attributes );
}

SIRAudioResult SIRAudioSystem::registerListener( SIRAudioListenerHandle& hListener ) noexcept
{
	hListener = {};
	if ( !m_bInitialized ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	for ( uint32_t nAttempt = 0; nAttempt < m_nListenerCapacity; ++nAttempt ) {
		const uint32_t iSlot = ( m_nNextListenerSlot + nAttempt ) % m_nListenerCapacity;
		SIRAudioSpatialSlot& slot = m_pListeners[iSlot];
		if ( slot.eState != SIRAudioSpatialState::AudioSpatialFree || slot.nGeneration == UINT32_MAX ) {
			continue;
		}
		++slot.nGeneration;
		slot.eState = SIRAudioSpatialState::AudioSpatialActive;
		hListener = { iSlot, slot.nGeneration, m_nEpoch };
		m_nNextListenerSlot = iSlot + 1 == m_nListenerCapacity ? 0 : iSlot + 1;
		return SIRAudioResult::AudioOk;
	}
	return SIRAudioResult::AudioCapacity;
}

SIRAudioResult SIRAudioSystem::releaseListener( SIRAudioListenerHandle hListener ) noexcept
{
	if ( !isValidListener( hListener ) ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	SIRAudioCommand command{};
	command.eType = SIRAudioCommandType::AudioCommandReleaseListener;
	command.hEmitter = { hListener.nSlot, hListener.nGeneration, hListener.nEpoch };
	const SIRAudioResult eResult = enqueue( command, true );
	if ( eResult == SIRAudioResult::AudioPending ) {
		m_pListeners[hListener.nSlot].eState = SIRAudioSpatialState::AudioSpatialReleasing;
	}
	return eResult;
}

SIRAudioResult SIRAudioSystem::setListenerAttributes( SIRAudioListenerHandle hListener, const SIRAudioAttributes& attributes ) noexcept
{
	if ( !isValidListener( hListener ) ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	if ( !isValidAudioAttributes( attributes ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	SIRAudioCommand command{};
	command.eType = SIRAudioCommandType::AudioCommandSetListenerAttributes;
	command.hEmitter = { hListener.nSlot, hListener.nGeneration, hListener.nEpoch };
	return enqueue( command, false, &attributes );
}

SIRAudioResult SIRAudioSystem::setEmitterParameter( SIRAudioEmitterHandle hEmitter, uint64_t nParameterId, float fValue ) noexcept
{
	if ( !m_bInitialized ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( !isValidEmitter( hEmitter ) ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	if ( nParameterId == 0 ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	if ( m_pResources != nullptr ) {
		if ( m_pResources->getEpoch() != m_nResourceEpoch ) {
			return SIRAudioResult::AudioInvalidHandle;
		}
		const SIRAudioResult eValidation = m_pResources->validateControl( nParameterId, SIRAudioControlScope::AudioControlEmitter, fValue );
		if ( eValidation != SIRAudioResult::AudioOk ) {
			return eValidation;
		}
	}
	SIRAudioCommand command{};
	command.eType = SIRAudioCommandType::AudioCommandSetEmitterParameter;
	command.hEmitter = hEmitter;
	command.nControlId = nParameterId;
	command.fValue = fValue;
	return enqueue( command, false );
}

SIRAudioResult SIRAudioSystem::setGlobalParameter( uint64_t nParameterId, float fValue ) noexcept
{
	if ( !m_bInitialized ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( nParameterId == 0 ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	if ( m_pResources != nullptr ) {
		if ( m_pResources->getEpoch() != m_nResourceEpoch ) {
			return SIRAudioResult::AudioInvalidHandle;
		}
		const SIRAudioResult eValidation = m_pResources->validateControl( nParameterId, SIRAudioControlScope::AudioControlGlobal, fValue );
		if ( eValidation != SIRAudioResult::AudioOk ) {
			return eValidation;
		}
	}
	SIRAudioCommand command{};
	command.eType = SIRAudioCommandType::AudioCommandSetGlobalParameter;
	command.nControlId = nParameterId;
	command.fValue = fValue;
	return enqueue( command, false );
}

SIRAudioResult SIRAudioSystem::setBusVolume( uint64_t nBusId, float fVolume ) noexcept
{
	if ( !m_bInitialized ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( nBusId == 0 || !std::isfinite( fVolume ) || fVolume < 0.0f || fVolume > 1.0f ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	SIRAudioCommand command{};
	command.eType = SIRAudioCommandType::AudioCommandSetBusVolume;
	command.nControlId = nBusId;
	command.fValue = fVolume;
	return enqueue( command, false );
}

SIRAudioResult SIRAudioSystem::setBusMute( uint64_t nBusId, bool bMute ) noexcept
{
	if ( !m_bInitialized ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( nBusId == 0 ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	SIRAudioCommand command{};
	command.eType = SIRAudioCommandType::AudioCommandSetBusMute;
	command.nControlId = nBusId;
	command.fValue = bMute ? 1.0f : 0.0f;
	return enqueue( command, false );
}

SIRAudioResult SIRAudioSystem::setVCAVolume( uint64_t nVCAId, float fVolume ) noexcept
{
	if ( !m_bInitialized ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( nVCAId == 0 || !std::isfinite( fVolume ) || fVolume < 0.0f || fVolume > 1.0f ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	SIRAudioCommand command{};
	command.eType = SIRAudioCommandType::AudioCommandSetVcaVolume;
	command.nControlId = nVCAId;
	command.fValue = fVolume;
	return enqueue( command, false );
}

SIRAudioResult SIRAudioSystem::startSnapshot( uint64_t nSnapshotId ) noexcept
{
	if ( !m_bInitialized ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( nSnapshotId == 0 ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	SIRAudioCommand command{};
	command.eType = SIRAudioCommandType::AudioCommandStartSnapshot;
	command.nEventId = nSnapshotId;
	return enqueue( command, false );
}

SIRAudioResult SIRAudioSystem::stopSnapshot( uint64_t nSnapshotId, SIRAudioStopMode eMode ) noexcept
{
	if ( !m_bInitialized ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( nSnapshotId == 0 || ( eMode != SIRAudioStopMode::AudioStopAllowFade && eMode != SIRAudioStopMode::AudioStopImmediate ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	SIRAudioCommand command{};
	command.eType = SIRAudioCommandType::AudioCommandStopSnapshot;
	command.nEventId = nSnapshotId;
	command.eStopMode = eMode;
	return enqueue( command, true );
}

SIRAudioResult SIRAudioSystem::getPlaybackState( SIRAudioPlayingHandle hPlaying, SIRAudioPlaybackState& eState ) noexcept
{
	if ( !isValid( hPlaying ) ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	eState = m_pPlaying[hPlaying.nSlot].eState;
	return SIRAudioResult::AudioOk;
}

bool SIRAudioSystem::applyCompletion( const SIRAudioCompletion& completion ) noexcept
{
	if ( !isValid( completion.hPlaying ) ) {
		return false;
	}
	SIRAudioPlayingSlot& slot = m_pPlaying[completion.hPlaying.nSlot];
	if ( completion.eType == SIRAudioCompletionType::AudioCompletionStarted ) {
		if ( completion.nSequence == slot.nStartSequence ) {
			if ( slot.eState == SIRAudioPlaybackState::AudioPlaybackQueued ) {
				slot.eState = SIRAudioPlaybackState::AudioPlaybackPlaying;
				return true;
			}
			if ( slot.eState == SIRAudioPlaybackState::AudioPlaybackStopping && slot.eStateBeforeStop == SIRAudioPlaybackState::AudioPlaybackQueued ) {
				slot.eStateBeforeStop = SIRAudioPlaybackState::AudioPlaybackPlaying;
				return true;
			}
		}
	} else if ( completion.eType == SIRAudioCompletionType::AudioCompletionFailed ) {
		if ( completion.nSequence == slot.nStartSequence &&
			 ( slot.eState == SIRAudioPlaybackState::AudioPlaybackQueued || slot.eState == SIRAudioPlaybackState::AudioPlaybackStopping ) ) {
			markTerminal( slot, SIRAudioPlaybackState::AudioPlaybackFailed );
			return true;
		}
		if ( completion.nSequence == slot.nStopSequence && slot.eState == SIRAudioPlaybackState::AudioPlaybackStopping ) {
			slot.eState = slot.eStateBeforeStop;
			slot.nStopSequence = 0;
			return true;
		}
	} else if ( completion.eType == SIRAudioCompletionType::AudioCompletionStopped ) {
		if ( completion.nSequence == slot.nStopSequence && slot.eState == SIRAudioPlaybackState::AudioPlaybackStopping ) {
			markTerminal( slot, SIRAudioPlaybackState::AudioPlaybackFinished );
			return true;
		}
	} else if ( completion.eType == SIRAudioCompletionType::AudioCompletionFinished ) {
		if ( completion.nSequence == slot.nStartSequence &&
			 ( slot.eState == SIRAudioPlaybackState::AudioPlaybackPlaying || slot.eState == SIRAudioPlaybackState::AudioPlaybackStopping ) ) {
			markTerminal( slot, SIRAudioPlaybackState::AudioPlaybackFinished );
			return true;
		}
	}
	return false;
}

void SIRAudioSystem::failSubmission( const SIRAudioCommand& command ) noexcept
{
	if ( !isValid( command.hPlaying ) ) {
		return;
	}
	SIRAudioPlayingSlot& slot = m_pPlaying[command.hPlaying.nSlot];
	if ( command.eType == SIRAudioCommandType::AudioCommandPlay && slot.nStartSequence == command.nSequence ) {
		markTerminal( slot, SIRAudioPlaybackState::AudioPlaybackFailed );
	} else if ( command.eType == SIRAudioCommandType::AudioCommandStop && slot.eState == SIRAudioPlaybackState::AudioPlaybackStopping &&
				slot.nStopSequence == command.nSequence ) {
		slot.eState = slot.eStateBeforeStop;
		slot.nStopSequence = 0;
	}
}

void SIRAudioSystem::drainCompletions( void ) noexcept
{
	SIRAudioCompletion completions[16];
	memset( completions, 0, sizeof( completions ) );
	uint32_t nCount = 0;
	do {
		nCount = m_Backend.drainCompletions( m_pBackendContext, completions, 16 );
		if ( nCount > 16 ) {
			nCount = 16;
		}
		for ( uint32_t iCompletion = 0; iCompletion < nCount; ++iCompletion ) {
			const SIRAudioCompletion& completion = completions[iCompletion];
			if ( applyCompletion( completion ) && m_LifecycleCallback.pfnNotify != nullptr ) {
				m_LifecycleCallback.pfnNotify( m_LifecycleCallback.pUserData, &completion );
			}
		}
	} while ( nCount == 16 );
}

uint32_t SIRAudioSystem::update( void ) noexcept
{
	if ( !m_bInitialized ) {
		return 0;
	}
	uint32_t nProcessed = 0;
	SIRAudioPacket packet{};
	SIRAudioCommand command{};
	// A finite normal-queue budget prevents continuously producing threads from
	// keeping this update loop alive indefinitely. Play is always dispatched
	// before the critical stop created by the same logical owner.
	for ( uint32_t nIndex = 0; nIndex < m_Commands.getCapacity() && m_Commands.tryPop( packet ); ++nIndex ) {
		command = packet.command;
		const bool bSpatial =
			command.eType == SIRAudioCommandType::AudioCommandSetAttributes || command.eType == SIRAudioCommandType::AudioCommandSetListenerAttributes;
		const SIRAudioResult eResult =
			bSpatial ? m_Backend.submitSpatial( m_pBackendContext, &command, &packet.attributes ) : m_Backend.submit( m_pBackendContext, &command, 1 );
		if ( eResult != SIRAudioResult::AudioOk && eResult != SIRAudioResult::AudioPending ) {
			failSubmission( command );
		}
		// The mock backend and real SDK adapters must never silently drop an
		// accepted completion. Drain between dispatches to bound queue pressure.
		drainCompletions();
		++nProcessed;
	}
	for ( uint32_t nIndex = 0; nIndex < m_CriticalCommands.getCapacity() && m_CriticalCommands.tryPop( command ); ++nIndex ) {
		const SIRAudioResult eResult = m_Backend.submit( m_pBackendContext, &command, 1 );
		if ( eResult != SIRAudioResult::AudioOk && eResult != SIRAudioResult::AudioPending ) {
			failSubmission( command );
		}
		applyReleaseResult( command, eResult );
		drainCompletions();
		++nProcessed;
	}
	m_Backend.update( m_pBackendContext );
	drainCompletions();
	return nProcessed;
}
