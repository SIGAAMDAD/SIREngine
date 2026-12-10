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

#include <Scripting/Core/SIRScriptRuntime.h>

#include <string.h>

SIRScriptRuntime::SIRScriptRuntime( const SIRScriptBindingRegistry *pRegistry ) noexcept
	: m_pRegistry( pRegistry ),
	  m_ProgramSource{},
	  m_OwnerThread( SIRThread::currentThreadId() ),
	  m_bDispatching( false ),
	  m_bCallingBackend( false ),
	  m_bPumping( false ),
	  m_bShuttingDown( false )
{
	memset( m_szBackends, 0, sizeof( m_szBackends ) );
	memset( m_szPrograms, 0, sizeof( m_szPrograms ) );
	memset( m_szInstances, 0, sizeof( m_szInstances ) );
	memset( m_szSubscriptions, 0, sizeof( m_szSubscriptions ) );
}

bool SIRScriptRuntime::isOwnerThread( void ) const noexcept
{
	return SIRThread::isCurrentThread( m_OwnerThread );
}

bool SIRScriptRuntime::validFrame( const void *pData, uint32_t nBytes, uint32_t nAlignment ) noexcept
{
	if ( nAlignment == 0 || ( nAlignment & ( nAlignment - 1 ) ) != 0 ) {
		return false;
	}
	if ( nBytes == 0 ) {
		return pData == nullptr;
	}
	return pData != nullptr && ( reinterpret_cast<uintptr_t>( pData ) % nAlignment ) == 0;
}

uint32_t SIRScriptRuntime::nextGeneration( uint32_t nGeneration ) noexcept
{
	++nGeneration;
	return nGeneration == 0 ? 1 : nGeneration;
}

bool SIRScriptRuntime::validAPI( const SIRScriptBackendAPI& api ) noexcept
{
	return api.nABIRevision == SIR_SCRIPT_BACKEND_ABI_REVISION && api.pStart != nullptr && api.pStop != nullptr && api.pLoadProgram != nullptr &&
		   api.pUnloadProgram != nullptr && api.pCreateInstance != nullptr && api.pInitializeInstance != nullptr && api.pShutdownInstance != nullptr &&
		   api.pDestroyInstance != nullptr && api.pInvoke != nullptr;
}

bool SIRScriptRuntime::validProgramView( SIRScriptProgramView view, uint64_t nProgramId, uint64_t nRevision ) noexcept
{
	if ( view.nProgramId != nProgramId || view.nRevision != nRevision || view.nFormatId == 0 ) {
		return false;
	}
	if ( view.nAlignment == 0 || ( view.nAlignment & ( view.nAlignment - 1 ) ) != 0 ) {
		return false;
	}
	if ( view.nBytes == 0 ) {
		return view.pData == nullptr;
	}
	return view.pData != nullptr && ( reinterpret_cast<uintptr_t>( view.pData ) % view.nAlignment ) == 0;
}

SIRScriptResult SIRScriptRuntime::setProgramSource( const SIRScriptProgramSourceAPI& api ) noexcept
{
	if ( !isOwnerThread() || m_bCallingBackend || m_bDispatching || m_bPumping || m_bShuttingDown ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( api.nABIRevision != SIR_SCRIPT_PROGRAM_SOURCE_ABI_REVISION || api.pAcquire == nullptr || api.pRelease == nullptr ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	for ( uint32_t iProgram = 0; iProgram < MAX_PROGRAMS; ++iProgram ) {
		if ( m_szPrograms[iProgram].bActive ) {
			return SIRScriptResult::ScriptBusy;
		}
	}
	m_ProgramSource = api;
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptRuntime::clearProgramSource( void ) noexcept
{
	if ( !isOwnerThread() || m_bCallingBackend || m_bDispatching || m_bPumping || m_bShuttingDown ) {
		return SIRScriptResult::ScriptBusy;
	}
	for ( uint32_t iProgram = 0; iProgram < MAX_PROGRAMS; ++iProgram ) {
		if ( m_szPrograms[iProgram].bActive ) {
			return SIRScriptResult::ScriptBusy;
		}
	}
	m_ProgramSource = {};
	return SIRScriptResult::ScriptOk;
}

int32_t SIRScriptRuntime::findBackend( uint64_t nBackendId ) const noexcept
{
	for ( uint32_t iBackend = 0; iBackend < MAX_BACKENDS; ++iBackend ) {
		if ( m_szBackends[iBackend].bRegistered && m_szBackends[iBackend].nBackendId == nBackendId ) {
			return static_cast<int32_t>( iBackend );
		}
	}
	return -1;
}

int32_t SIRScriptRuntime::resolveProgram( SIRScriptProgramHandle handle ) const noexcept
{
	if ( handle.nSlot == 0 || handle.nSlot > MAX_PROGRAMS ) {
		return -1;
	}
	const uint32_t iProgram = handle.nSlot - 1;
	const SIRScriptProgramSlot& slot = m_szPrograms[iProgram];
	return slot.bActive && slot.nGeneration == handle.nGeneration ? static_cast<int32_t>( iProgram ) : -1;
}

int32_t SIRScriptRuntime::resolveInstance( SIRScriptInstanceHandle handle ) const noexcept
{
	if ( handle.nSlot == 0 || handle.nSlot > MAX_INSTANCES ) {
		return -1;
	}
	const uint32_t iInstance = handle.nSlot - 1;
	const SIRScriptInstanceSlot& slot = m_szInstances[iInstance];
	return slot.bActive && slot.nGeneration == handle.nGeneration ? static_cast<int32_t>( iInstance ) : -1;
}

bool SIRScriptRuntime::hasLivePrograms( uint32_t iBackend ) const noexcept
{
	for ( uint32_t iProgram = 0; iProgram < MAX_PROGRAMS; ++iProgram ) {
		if ( m_szPrograms[iProgram].bActive && m_szPrograms[iProgram].iBackend == iBackend ) {
			return true;
		}
	}
	return false;
}

SIRScriptResult SIRScriptRuntime::registerBackend( uint64_t nBackendId, const SIRScriptBackendAPI& api ) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( m_bDispatching || m_bCallingBackend ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( nBackendId == 0 || !validAPI( api ) ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	if ( findBackend( nBackendId ) >= 0 ) {
		return SIRScriptResult::ScriptDuplicate;
	}
	for ( uint32_t iBackend = 0; iBackend < MAX_BACKENDS; ++iBackend ) {
		if ( !m_szBackends[iBackend].bRegistered ) {
			m_szBackends[iBackend] = { nBackendId, api, true, false };
			return SIRScriptResult::ScriptOk;
		}
	}
	return SIRScriptResult::ScriptCapacityExceeded;
}

SIRScriptResult SIRScriptRuntime::startBackend( uint64_t nBackendId ) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( m_bDispatching || m_bCallingBackend ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( m_pRegistry == nullptr || !m_pRegistry->isPublished() ) {
		return SIRScriptResult::ScriptWrongState;
	}
	const int32_t iBackend = findBackend( nBackendId );
	if ( iBackend < 0 ) {
		return SIRScriptResult::ScriptNotFound;
	}
	SIRScriptBackendSlot& backend = m_szBackends[iBackend];
	if ( backend.bStarted ) {
		return SIRScriptResult::ScriptWrongState;
	}
	m_bCallingBackend = true;
	const SIRScriptResult eResult = backend.api.pStart( backend.api.pUser );
	m_bCallingBackend = false;
	if ( eResult == SIRScriptResult::ScriptOk ) {
		backend.bStarted = true;
	}
	return eResult;
}

SIRScriptResult SIRScriptRuntime::stopBackend( uint64_t nBackendId ) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( m_bDispatching || m_bCallingBackend ) {
		return SIRScriptResult::ScriptBusy;
	}
	const int32_t iBackend = findBackend( nBackendId );
	if ( iBackend < 0 ) {
		return SIRScriptResult::ScriptNotFound;
	}
	SIRScriptBackendSlot& backend = m_szBackends[iBackend];
	if ( !backend.bStarted ) {
		return SIRScriptResult::ScriptWrongState;
	}
	if ( hasLivePrograms( static_cast<uint32_t>( iBackend ) ) ) {
		return SIRScriptResult::ScriptBusy;
	}
	m_bCallingBackend = true;
	backend.api.pStop( backend.api.pUser );
	m_bCallingBackend = false;
	backend.bStarted = false;
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptRuntime::unregisterBackend( uint64_t nBackendId ) noexcept
{
	if ( !isOwnerThread() || m_bDispatching || m_bCallingBackend || m_bPumping ) {
		return SIRScriptResult::ScriptBusy;
	}
	const int32_t iBackend = findBackend( nBackendId );
	if ( iBackend < 0 ) {
		return SIRScriptResult::ScriptNotFound;
	}
	if ( m_szBackends[iBackend].bStarted || hasLivePrograms( static_cast<uint32_t>( iBackend ) ) ) {
		return SIRScriptResult::ScriptBusy;
	}
	m_szBackends[iBackend] = {};
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptRuntime::shutdownAll( void ) noexcept
{
	if ( !isOwnerThread() || m_bDispatching || m_bCallingBackend || m_bPumping || m_bShuttingDown ) {
		return SIRScriptResult::ScriptBusy;
	}
	m_bShuttingDown = true;
	m_Ingress.close();
	m_Ingress.clear();
	m_Scheduler.clear();
	for ( uint32_t iInstance = 0; iInstance < MAX_INSTANCES; ++iInstance ) {
		if ( !m_szInstances[iInstance].bActive ) {
			continue;
		}
		const SIRScriptInstanceHandle handle = { iInstance + 1, m_szInstances[iInstance].nGeneration };
		const SIRScriptResult eResult = destroyInstance( handle );
		if ( eResult != SIRScriptResult::ScriptOk ) {
			m_bShuttingDown = false;
			return eResult;
		}
	}
	for ( uint32_t iProgram = 0; iProgram < MAX_PROGRAMS; ++iProgram ) {
		if ( !m_szPrograms[iProgram].bActive ) {
			continue;
		}
		const SIRScriptProgramHandle handle = { iProgram + 1, m_szPrograms[iProgram].nGeneration };
		const SIRScriptResult eResult = unloadProgram( handle );
		if ( eResult != SIRScriptResult::ScriptOk ) {
			m_bShuttingDown = false;
			return eResult;
		}
	}
	for ( uint32_t iBackend = 0; iBackend < MAX_BACKENDS; ++iBackend ) {
		if ( !m_szBackends[iBackend].bStarted ) {
			continue;
		}
		const SIRScriptResult eResult = stopBackend( m_szBackends[iBackend].nBackendId );
		if ( eResult != SIRScriptResult::ScriptOk ) {
			m_bShuttingDown = false;
			return eResult;
		}
	}
	m_bShuttingDown = false;
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptRuntime::loadProgram( uint64_t nBackendId, uint64_t nProgramId, uint64_t nRevision, SIRScriptProgramHandle *pHandle ) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( m_bDispatching || m_bCallingBackend ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( pHandle == nullptr || nProgramId == 0 || nRevision == 0 ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	const int32_t iBackend = findBackend( nBackendId );
	if ( iBackend < 0 || !m_szBackends[iBackend].bStarted ) {
		return SIRScriptResult::ScriptWrongState;
	}
	for ( uint32_t iProgram = 0; iProgram < MAX_PROGRAMS; ++iProgram ) {
		const SIRScriptProgramSlot& slot = m_szPrograms[iProgram];
		if ( slot.bActive && slot.nProgramId == nProgramId && slot.nRevision == nRevision && slot.iBackend == iBackend ) {
			return SIRScriptResult::ScriptDuplicate;
		}
	}
	if ( m_ProgramSource.pAcquire == nullptr ) {
		return SIRScriptResult::ScriptWrongState;
	}
	for ( uint32_t iProgram = 0; iProgram < MAX_PROGRAMS; ++iProgram ) {
		SIRScriptProgramSlot& slot = m_szPrograms[iProgram];
		if ( slot.bActive ) {
			continue;
		}

		SIRScriptProgramView view{};
		uint64_t nLeaseToken = 0;
		m_bCallingBackend = true;
		const SIRScriptResult eAcquire = m_ProgramSource.pAcquire( m_ProgramSource.pUser, nBackendId, nProgramId, nRevision, &view, &nLeaseToken );
		m_bCallingBackend = false;
		if ( eAcquire != SIRScriptResult::ScriptOk ) {
			return eAcquire;
		}
		if ( nLeaseToken == 0 ) {
			return SIRScriptResult::ScriptBackendFailure;
		}
		if ( !validProgramView( view, nProgramId, nRevision ) ) {
			m_bCallingBackend = true;
			m_ProgramSource.pRelease( m_ProgramSource.pUser, nLeaseToken );
			m_bCallingBackend = false;
			return SIRScriptResult::ScriptTypeMismatch;
		}

		uint64_t nBackendToken = 0;
		SIRScriptBackendSlot& backend = m_szBackends[iBackend];
		m_bCallingBackend = true;
		const SIRScriptResult eResult = backend.api.pLoadProgram( backend.api.pUser, view, &nBackendToken );
		m_bCallingBackend = false;
		if ( eResult != SIRScriptResult::ScriptOk || nBackendToken == 0 ) {
			m_bCallingBackend = true;
			m_ProgramSource.pRelease( m_ProgramSource.pUser, nLeaseToken );
			m_bCallingBackend = false;
			return eResult == SIRScriptResult::ScriptOk ? SIRScriptResult::ScriptBackendFailure : eResult;
		}

		slot.nGeneration = nextGeneration( slot.nGeneration );
		slot.nProgramId = nProgramId;
		slot.nRevision = nRevision;
		slot.nBackendToken = nBackendToken;
		slot.nLeaseToken = nLeaseToken;
		slot.nReferences = 0;
		slot.iBackend = static_cast<uint8_t>( iBackend );
		slot.bActive = true;
		*pHandle = { iProgram + 1, slot.nGeneration };
		return SIRScriptResult::ScriptOk;
	}
	return SIRScriptResult::ScriptCapacityExceeded;
}

SIRScriptResult SIRScriptRuntime::unloadProgram( SIRScriptProgramHandle handle ) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( m_bDispatching || m_bCallingBackend ) {
		return SIRScriptResult::ScriptBusy;
	}
	const int32_t iProgram = resolveProgram( handle );
	if ( iProgram < 0 ) {
		return SIRScriptResult::ScriptInvalidHandle;
	}
	SIRScriptProgramSlot& slot = m_szPrograms[iProgram];
	if ( slot.nReferences != 0 ) {
		return SIRScriptResult::ScriptBusy;
	}
	SIRScriptBackendSlot& backend = m_szBackends[slot.iBackend];
	m_bCallingBackend = true;
	backend.api.pUnloadProgram( backend.api.pUser, slot.nBackendToken );
	m_ProgramSource.pRelease( m_ProgramSource.pUser, slot.nLeaseToken );
	m_bCallingBackend = false;
	slot.nLeaseToken = 0;
	slot.bActive = false;
	slot.nGeneration = nextGeneration( slot.nGeneration );
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptRuntime::createInstance( SIRScriptProgramHandle program, uint64_t nOwnerId, SIRScriptInstanceHandle *pHandle ) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( m_bDispatching || m_bCallingBackend ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( pHandle == nullptr || nOwnerId == 0 ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	*pHandle = {};
	const int32_t iProgram = resolveProgram( program );
	if ( iProgram < 0 ) {
		return SIRScriptResult::ScriptInvalidHandle;
	}
	for ( uint32_t iInstance = 0; iInstance < MAX_INSTANCES; ++iInstance ) {
		SIRScriptInstanceSlot& slot = m_szInstances[iInstance];
		if ( slot.bActive ) {
			continue;
		}
		SIRScriptProgramSlot& loaded = m_szPrograms[iProgram];
		SIRScriptBackendSlot& backend = m_szBackends[loaded.iBackend];
		uint64_t nBackendToken = 0;
		m_bCallingBackend = true;
		SIRScriptResult eResult = backend.api.pCreateInstance( backend.api.pUser, loaded.nBackendToken, nOwnerId, &nBackendToken );
		m_bCallingBackend = false;
		if ( eResult != SIRScriptResult::ScriptOk ) {
			return eResult;
		}
		if ( nBackendToken == 0 ) {
			return SIRScriptResult::ScriptBackendFailure;
		}
		m_bCallingBackend = true;
		eResult = backend.api.pInitializeInstance( backend.api.pUser, nBackendToken );
		m_bCallingBackend = false;
		if ( eResult != SIRScriptResult::ScriptOk ) {
			m_bCallingBackend = true;
			backend.api.pDestroyInstance( backend.api.pUser, nBackendToken );
			m_bCallingBackend = false;
			slot.nGeneration = nextGeneration( slot.nGeneration );
			return eResult;
		}
		slot.nGeneration = nextGeneration( slot.nGeneration );
		slot.nBackendToken = nBackendToken;
		slot.nOwnerId = nOwnerId;
		slot.iProgram = static_cast<uint32_t>( iProgram );
		slot.bActive = true;
		slot.bInvoking = false;
		++loaded.nReferences;
		*pHandle = { iInstance + 1, slot.nGeneration };
		return SIRScriptResult::ScriptOk;
	}
	return SIRScriptResult::ScriptCapacityExceeded;
}

void SIRScriptRuntime::invalidateSubscriptions( SIRScriptInstanceHandle handle ) noexcept
{
	for ( uint32_t iSubscription = 0; iSubscription < MAX_SUBSCRIPTIONS; ++iSubscription ) {
		SIRScriptSubscriptionSlot& subscription = m_szSubscriptions[iSubscription];
		if ( subscription.bActive && subscription.instance.nSlot == handle.nSlot && subscription.instance.nGeneration == handle.nGeneration ) {
			subscription.bActive = false;
			subscription.nGeneration = nextGeneration( subscription.nGeneration );
		}
	}
}

SIRScriptResult SIRScriptRuntime::destroyInstance( SIRScriptInstanceHandle handle ) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( m_bDispatching || m_bCallingBackend ) {
		return SIRScriptResult::ScriptBusy;
	}
	const int32_t iInstance = resolveInstance( handle );
	if ( iInstance < 0 ) {
		return SIRScriptResult::ScriptInvalidHandle;
	}
	SIRScriptInstanceSlot& slot = m_szInstances[iInstance];
	if ( slot.bInvoking ) {
		return SIRScriptResult::ScriptBusy;
	}
	invalidateSubscriptions( handle );
	SIRScriptProgramSlot& program = m_szPrograms[slot.iProgram];
	SIRScriptBackendSlot& backend = m_szBackends[program.iBackend];
	m_bCallingBackend = true;
	backend.api.pShutdownInstance( backend.api.pUser, slot.nBackendToken );
	backend.api.pDestroyInstance( backend.api.pUser, slot.nBackendToken );
	m_bCallingBackend = false;
	--program.nReferences;
	slot.bActive = false;
	slot.nGeneration = nextGeneration( slot.nGeneration );
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptRuntime::invoke(
	SIRScriptInstanceHandle handle,
	uint64_t nMethodId,
	SIRScriptReadFrame arguments,
	SIRScriptWriteFrame result
) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	const int32_t iInstance = resolveInstance( handle );
	if ( iInstance < 0 ) {
		return SIRScriptResult::ScriptInvalidHandle;
	}
	if ( nMethodId == 0 ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	SIRScriptInstanceSlot& slot = m_szInstances[iInstance];
	if ( slot.bInvoking || m_bCallingBackend ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( !validFrame( arguments.pData, arguments.nBytes, arguments.nAlignment ) || !validFrame( result.pData, result.nBytes, result.nAlignment ) ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	const SIRScriptProgramSlot& program = m_szPrograms[slot.iProgram];
	const SIRScriptBackendSlot& backend = m_szBackends[program.iBackend];
	slot.bInvoking = true;
	m_bCallingBackend = true;
	const SIRScriptInvokeRequest request = { slot.nBackendToken, nMethodId, arguments, result };
	const SIRScriptResult eResult = backend.api.pInvoke( backend.api.pUser, &request );
	slot.bInvoking = false;
	m_bCallingBackend = false;
	return eResult;
}

SIRScriptResult SIRScriptRuntime::subscribe(
	SIRScriptInstanceHandle instance,
	uint64_t nEventTypeId,
	uint64_t nMethodId,
	SIRScriptSubscriptionHandle *pHandle
) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( m_bDispatching || m_bCallingBackend ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( pHandle == nullptr || nMethodId == 0 ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	*pHandle = {};
	if ( resolveInstance( instance ) < 0 ) {
		return SIRScriptResult::ScriptInvalidHandle;
	}
	if ( m_pRegistry == nullptr || !m_pRegistry->isPublished() ) {
		return SIRScriptResult::ScriptWrongState;
	}
	if ( !m_pRegistry->hasEvent( nEventTypeId ) ) {
		return SIRScriptResult::ScriptNotFound;
	}
	// An empty payload is not accepted for nonempty event descriptors here;
	// validateEvent will check actual bytes when the event is published.
	for ( uint32_t iSubscription = 0; iSubscription < MAX_SUBSCRIPTIONS; ++iSubscription ) {
		const SIRScriptSubscriptionSlot& entry = m_szSubscriptions[iSubscription];
		if ( entry.bActive && entry.instance.nSlot == instance.nSlot && entry.instance.nGeneration == instance.nGeneration &&
			 entry.nEventTypeId == nEventTypeId && entry.nMethodId == nMethodId ) {
			return SIRScriptResult::ScriptDuplicate;
		}
	}
	for ( uint32_t iSubscription = 0; iSubscription < MAX_SUBSCRIPTIONS; ++iSubscription ) {
		SIRScriptSubscriptionSlot& slot = m_szSubscriptions[iSubscription];
		if ( slot.bActive ) {
			continue;
		}
		slot.nGeneration = nextGeneration( slot.nGeneration );
		slot.instance = instance;
		slot.nEventTypeId = nEventTypeId;
		slot.nMethodId = nMethodId;
		slot.bActive = true;
		*pHandle = { iSubscription + 1, slot.nGeneration };
		return SIRScriptResult::ScriptOk;
	}
	return SIRScriptResult::ScriptCapacityExceeded;
}

SIRScriptResult SIRScriptRuntime::unsubscribe( SIRScriptSubscriptionHandle handle ) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( handle.nSlot == 0 || handle.nSlot > MAX_SUBSCRIPTIONS ) {
		return SIRScriptResult::ScriptInvalidHandle;
	}
	SIRScriptSubscriptionSlot& slot = m_szSubscriptions[handle.nSlot - 1];
	if ( !slot.bActive || slot.nGeneration != handle.nGeneration ) {
		return SIRScriptResult::ScriptInvalidHandle;
	}
	slot.bActive = false;
	slot.nGeneration = nextGeneration( slot.nGeneration );
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptRuntime::publishEvent( uint64_t nEventTypeId, SIRScriptReadFrame payload ) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( m_bDispatching || m_bCallingBackend ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( m_pRegistry == nullptr ) {
		return SIRScriptResult::ScriptWrongState;
	}
	const SIRScriptResult eValid = m_pRegistry->validateEvent( nEventTypeId, payload );
	if ( eValid != SIRScriptResult::ScriptOk ) {
		return eValid;
	}
	m_bDispatching = true;
	SIRScriptResult eFirstFailure = SIRScriptResult::ScriptOk;
	const SIRScriptWriteFrame emptyResult = { nullptr, 0, 1 };
	for ( uint32_t iSubscription = 0; iSubscription < MAX_SUBSCRIPTIONS; ++iSubscription ) {
		const SIRScriptSubscriptionSlot& slot = m_szSubscriptions[iSubscription];
		if ( !slot.bActive || slot.nEventTypeId != nEventTypeId ) {
			continue;
		}
		const SIRScriptResult eResult = invoke( slot.instance, slot.nMethodId, payload, emptyResult );
		if ( eFirstFailure == SIRScriptResult::ScriptOk && eResult != SIRScriptResult::ScriptOk ) {
			eFirstFailure = eResult;
		}
	}
	m_bDispatching = false;
	return eFirstFailure;
}

SIRScriptResult SIRScriptRuntime::enqueueEvent(
	uint64_t nEventTypeId,
	SIRScriptReadFrame payload,
	SIRScriptPhase ePhase,
	SIRScriptTaskHandle *pHandle
) noexcept
{
	if ( !isOwnerThread() || m_bShuttingDown ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( pHandle == nullptr ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	*pHandle = {};
	if ( m_pRegistry == nullptr ) {
		return SIRScriptResult::ScriptWrongState;
	}
	const SIRScriptResult eValid = m_pRegistry->validateQueuedEvent( nEventTypeId, payload );
	if ( eValid != SIRScriptResult::ScriptOk ) {
		return eValid;
	}
	SIRScriptScheduledCall call{};
	call.nDispatchId = nEventTypeId;
	call.nBytes = payload.nBytes;
	call.nAlignment = payload.nAlignment;
	call.eKind = SIRScriptScheduledKind::ScriptScheduledEvent;
	return m_Scheduler.enqueue( ePhase, call, payload.pData, pHandle );
}

SIRScriptResult SIRScriptRuntime::enqueueInvoke(
	SIRScriptInstanceHandle instance,
	uint64_t nMethodId,
	uint64_t nArgumentsTypeId,
	SIRScriptReadFrame arguments,
	SIRScriptPhase ePhase,
	SIRScriptTaskHandle *pHandle
) noexcept
{
	if ( !isOwnerThread() || m_bShuttingDown ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( pHandle == nullptr || nMethodId == 0 ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	*pHandle = {};
	if ( resolveInstance( instance ) < 0 ) {
		return SIRScriptResult::ScriptInvalidHandle;
	}
	if ( m_pRegistry == nullptr ) {
		return SIRScriptResult::ScriptWrongState;
	}
	const SIRScriptResult eValid = m_pRegistry->validateQueuedFrame( nArgumentsTypeId, arguments );
	if ( eValid != SIRScriptResult::ScriptOk ) {
		return eValid;
	}
	SIRScriptScheduledCall call{};
	call.instance = instance;
	call.nDispatchId = nMethodId;
	call.nBytes = arguments.nBytes;
	call.nAlignment = arguments.nAlignment;
	call.eKind = SIRScriptScheduledKind::ScriptScheduledInvoke;
	return m_Scheduler.enqueue( ePhase, call, arguments.pData, pHandle );
}

SIRScriptResult SIRScriptRuntime::cancelScheduled( SIRScriptTaskHandle handle ) noexcept
{
	if ( !isOwnerThread() ) {
		return SIRScriptResult::ScriptBusy;
	}
	return m_Scheduler.cancel( handle );
}

SIRScriptResult SIRScriptRuntime::setPayloadAllocator( const SIRScriptPayloadAllocatorAPI& api ) noexcept
{
	if ( !isOwnerThread() || m_bDispatching || m_bCallingBackend || m_bPumping || m_bShuttingDown ) {
		return SIRScriptResult::ScriptBusy;
	}
	return m_Scheduler.setPayloadAllocator( api );
}

uint32_t SIRScriptRuntime::pendingCount( SIRScriptPhase ePhase ) const noexcept
{
	return isOwnerThread() ? m_Scheduler.pendingCount( ePhase ) : 0;
}

SIRScriptResult SIRScriptRuntime::pumpPhase( SIRScriptPhase ePhase, uint32_t nBudget, uint32_t *pProcessed, uint32_t *pStale ) noexcept
{
	if ( !isOwnerThread() || m_bCallingBackend || m_bDispatching || m_bPumping ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( pProcessed == nullptr || pStale == nullptr || pProcessed == pStale || ePhase >= SIRScriptPhase::ScriptPhaseCount ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	*pProcessed = 0;
	*pStale = 0;
	const uint32_t nSnapshot = m_Scheduler.pendingCount( ePhase );
	const uint64_t nLastSequence = m_Scheduler.lastSequence();
	const uint32_t nLimit = nBudget < nSnapshot ? nBudget : nSnapshot;
	m_bPumping = true;
	SIRScriptResult eFirstFailure = SIRScriptResult::ScriptOk;
	for ( uint32_t iTask = 0; iTask < nLimit; ++iTask ) {
		SIRScriptScheduledCall call{};
		if ( !m_Scheduler.dequeue( ePhase, nLastSequence, &call ) ) {
			break;
		}
		++*pProcessed;
		const void *pData = call.allocation.nToken != 0 ? call.allocation.pData : call.szPayload;
		const SIRScriptReadFrame payload = { call.nBytes == 0 ? nullptr : pData, call.nBytes, call.nAlignment };
		const SIRScriptWriteFrame emptyResult = { nullptr, 0, 1 };
		SIRScriptResult eResult = SIRScriptResult::ScriptOk;
		if ( call.eKind == SIRScriptScheduledKind::ScriptScheduledEvent ) {
			eResult = publishEvent( call.nDispatchId, payload );
		} else if ( resolveInstance( call.instance ) < 0 ) {
			++*pStale;
		} else {
			eResult = invoke( call.instance, call.nDispatchId, payload, emptyResult );
		}
		if ( eFirstFailure == SIRScriptResult::ScriptOk && eResult != SIRScriptResult::ScriptOk ) {
			eFirstFailure = eResult;
		}
		m_Scheduler.releasePayload( &call );
	}
	m_bPumping = false;
	return eFirstFailure;
}

// Called by producer threads only after the registry has been published. The
// immutable schema is safe to read concurrently after publication.
SIRScriptResult SIRScriptRuntime::postEvent( uint64_t nEventTypeId, SIRScriptReadFrame payload, SIRScriptPhase ePhase ) noexcept
{
	if ( ePhase >= SIRScriptPhase::ScriptPhaseCount ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	if ( m_pRegistry == nullptr ) {
		return SIRScriptResult::ScriptWrongState;
	}
	const SIRScriptResult eResult = m_pRegistry->validateQueuedEvent( nEventTypeId, payload );
	if ( eResult != SIRScriptResult::ScriptOk ) {
		return eResult;
	}
	if ( payload.nBytes > sizeof( SIRScriptIngressPacket::szPayload ) || payload.nAlignment > alignof( SIRScriptIngressPacket ) ) {
		return SIRScriptResult::ScriptCapacityExceeded;
	}

	SIRScriptIngressPacket packet{};
	packet.nEventTypeId = nEventTypeId;
	packet.nBytes = payload.nBytes;
	packet.nAlignment = payload.nAlignment;
	if ( payload.nBytes != 0 ) {
		memcpy( packet.szPayload, payload.pData, payload.nBytes );
	}
	return m_Ingress.tryPost( ePhase, packet );
}

SIRScriptResult SIRScriptRuntime::pumpIngress( SIRScriptPhase ePhase, uint32_t nBudget, uint32_t *pProcessed ) noexcept
{
	if ( !isOwnerThread() || m_bCallingBackend || m_bDispatching || m_bPumping || m_bShuttingDown ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( pProcessed == nullptr || ePhase >= SIRScriptPhase::ScriptPhaseCount ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	*pProcessed = 0;
	const uint64_t nEndTicket = m_Ingress.snapshotTail( ePhase );
	m_bPumping = true;
	SIRScriptResult eFirstFailure = SIRScriptResult::ScriptOk;
	for ( uint32_t iTask = 0; iTask < nBudget; ++iTask ) {
		SIRScriptIngressPacket packet{};
		if ( !m_Ingress.tryPop( ePhase, nEndTicket, &packet ) ) {
			break;
		}
		++*pProcessed;
		const SIRScriptReadFrame payload = { packet.nBytes == 0 ? nullptr : packet.szPayload, packet.nBytes, packet.nAlignment };
		const SIRScriptResult eResult = publishEvent( packet.nEventTypeId, payload );
		if ( eFirstFailure == SIRScriptResult::ScriptOk && eResult != SIRScriptResult::ScriptOk ) {
			eFirstFailure = eResult;
		}
	}
	m_bPumping = false;
	return eFirstFailure;
}

SIRScriptRuntimeFootprint SIRScriptRuntime::queryMemoryFootprint( void ) const noexcept
{
	if ( !isOwnerThread() ) {
		return {};
	}
	const uint32_t nScheduled = m_Scheduler.pendingCount( SIRScriptPhase::ScriptPhaseEarly ) + m_Scheduler.pendingCount( SIRScriptPhase::ScriptPhaseLate );
	const uint32_t nIngress = m_Ingress.pendingCount( SIRScriptPhase::ScriptPhaseEarly ) + m_Ingress.pendingCount( SIRScriptPhase::ScriptPhaseLate );
	return { sizeof( *this ),
		sizeof( m_Scheduler ),
		sizeof( m_Ingress ),
		m_Scheduler.allocatedPayloadBytes(),
		m_Scheduler.peakPayloadBytes(),
		m_Scheduler.livePayloadCount(),
		nScheduled,
		nIngress };
}
