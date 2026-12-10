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

#include <Audio/FMOD/SIRFMODBankStore.h>
#include <Core/Containers/Detail/SIRRawStorage.h>
#include <stdlib.h>
#include <string.h>

SIRFMODBankStore::~SIRFMODBankStore( void ) noexcept
{
	if ( shutdown() != SIRAudioResult::AudioOk ) {
		// A native bank must never be abandoned while its handle is owned.
		abort();
	}
}

bool SIRFMODBankStore::isReady( void ) const noexcept
{
	return m_bInitialized && m_pContext != nullptr && m_pContext->isReady() && m_pContext->getEpoch() == m_nContextEpoch;
}

bool SIRFMODBankStore::findBank( uint64_t nPackageId, uint32_t& iBank ) const noexcept
{
	for ( uint32_t iCurrent = 0; iCurrent < m_nBankCount; ++iCurrent ) {
		if ( m_pBanks[iCurrent].nPackageId == nPackageId ) {
			iBank = iCurrent;
			return true;
		}
	}
	return false;
}

void SIRFMODBankStore::releaseStorage( void ) noexcept
{
	if ( m_pBanks != nullptr ) {
		SIRRawStorage::deallocate( m_pAllocator, m_pBanks, static_cast<size_t>( m_nBankCapacity * sizeof( SIRFMODBankSlot ) ), alignof( SIRFMODBankSlot ) );
	}
	if ( m_pEvents != nullptr ) {
		SIRRawStorage::deallocate( m_pAllocator, m_pEvents, static_cast<size_t>( m_nEventCapacity * sizeof( SIRFMODBankEvent ) ), alignof( SIRFMODBankEvent ) );
	}
	m_pBanks = nullptr;
	m_pEvents = nullptr;
	m_nBankCount = 0;
	m_nEventCount = 0;
	m_nBankCapacity = 0;
	m_nEventCapacity = 0;
	m_pContext = nullptr;
	m_pVoices = nullptr;
	m_pAllocator = nullptr;
	m_Ops = {};
	m_nContextEpoch = 0;
	m_bInitialized = false;
}

SIRAudioResult SIRFMODBankStore::initialize(
	SIRFMODContext *pContext,
	SIRFMODVoiceBackend *pVoices,
	const SIRContainerAllocator *pAllocator,
	const SIRFMODBankNativeOps& ops,
	uint32_t nMaxBanks,
	uint32_t nMaxEventBindings
) noexcept
{
	if ( m_bInitialized || m_pBanks != nullptr || pContext == nullptr || !pContext->isReady() || pVoices == nullptr || !pVoices->isInitialized() ||
		 !SIRRawStorage::isValidAllocator( pAllocator ) || nMaxBanks == 0 || nMaxEventBindings == 0 || ops.nAbiVersion != 3 || ops.loadFile == nullptr ||
		 ops.unload == nullptr || ops.preloadSamples == nullptr || ops.sampleState == nullptr || ops.containsEvent == nullptr ||
		 ops.containsObject == nullptr || ops.loadFileAsync == nullptr || ops.getLoadState == nullptr ) {
		return SIRAudioResult::AudioInvalidArgument;
	}

	size_t nBankBytes = 0;
	size_t nEventBytes = 0;
	if ( !SIRRawStorage::checkedMultiply( nMaxBanks, sizeof( SIRFMODBankSlot ), &nBankBytes ) ||
		 !SIRRawStorage::checkedMultiply( nMaxEventBindings, sizeof( SIRFMODBankEvent ), &nEventBytes ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}

	void *pBankMemory = nullptr;
	if ( SIRRawStorage::tryAllocate( pAllocator, nBankBytes, alignof( SIRFMODBankSlot ), &pBankMemory ) != SIRContainerResult::Ok ) {
		return SIRAudioResult::AudioCapacity;
	}
	void *pEventMemory = nullptr;
	if ( SIRRawStorage::tryAllocate( pAllocator, nEventBytes, alignof( SIRFMODBankEvent ), &pEventMemory ) != SIRContainerResult::Ok ) {
		SIRRawStorage::deallocate( pAllocator, pBankMemory, nBankBytes, alignof( SIRFMODBankSlot ) );
		return SIRAudioResult::AudioCapacity;
	}

	m_pBanks = static_cast<SIRFMODBankSlot *>( pBankMemory );
	m_pEvents = static_cast<SIRFMODBankEvent *>( pEventMemory );
	memset( m_pBanks, 0, nBankBytes );
	memset( m_pEvents, 0, nEventBytes );
	m_pContext = pContext;
	m_pVoices = pVoices;

	m_pAllocator = pAllocator;
	m_Ops = ops;
	m_nBankCapacity = nMaxBanks;
	m_nEventCapacity = nMaxEventBindings;
	m_nContextEpoch = pContext->getEpoch();
	m_nLastNativeResult = 0;
	m_bInitialized = true;
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODBankStore::loadBank( uint64_t nPackageId, const char *szBankPath ) noexcept
{
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( nPackageId == 0 || szBankPath == nullptr || szBankPath[0] == '\0' ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	uint32_t iBank = 0;
	if ( findBank( nPackageId, iBank ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	if ( m_nBankCount == m_nBankCapacity ) {
		return SIRAudioResult::AudioCapacity;
	}

	void *pBank = nullptr;
	m_nLastNativeResult = m_Ops.loadFile( m_Ops.pUserData, m_pContext->m_pStudio, szBankPath, &pBank );
	if ( m_nLastNativeResult != 0 || pBank == nullptr ) {
		// A native load must return a null handle on failure. A nonnull one
		// is quarantined in a slot so the caller can explicitly unload it.
		if ( pBank != nullptr ) {
			m_pBanks[m_nBankCount++] = { nPackageId, pBank, 0, 0, 0, {} };
		}
		return SIRAudioResult::AudioBackendError;
	}

	m_pBanks[m_nBankCount++] = { nPackageId, pBank, 0, 0, 1, {} };
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODBankStore::beginLoadBank( uint64_t nPackageId, const char *szBankPath ) noexcept
{
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( nPackageId == 0 || szBankPath == nullptr || szBankPath[0] == '\0' ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	uint32_t iBank = 0;
	if ( findBank( nPackageId, iBank ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	if ( m_nBankCount == m_nBankCapacity ) {
		return SIRAudioResult::AudioCapacity;
	}
	void *pBank = nullptr;
	m_nLastNativeResult = m_Ops.loadFileAsync( m_Ops.pUserData, m_pContext->m_pStudio, szBankPath, &pBank );
	if ( m_nLastNativeResult != 0 || pBank == nullptr ) {
		if ( pBank != nullptr ) {
			m_pBanks[m_nBankCount++] = { nPackageId, pBank, 0, 0, 0, {} };
		}
		return SIRAudioResult::AudioBackendError;
	}
	// bUsable==2 is pending metadata. Descriptions cannot resolve yet.
	m_pBanks[m_nBankCount++] = { nPackageId, pBank, 0, 0, 2, {} };
	return SIRAudioResult::AudioPending;
}

SIRAudioResult SIRFMODBankStore::pollBankLoad( uint64_t nPackageId ) noexcept
{
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	uint32_t iBank = 0;
	if ( !findBank( nPackageId, iBank ) ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	SIRFMODBankSlot& bank = m_pBanks[iBank];
	if ( bank.bUsable == 1 ) {
		return SIRAudioResult::AudioOk;
	}
	if ( bank.bUsable != 2 ) {
		return SIRAudioResult::AudioBackendError;
	}
	SIRFMODSampleState eState = SIRFMODSampleState::FmodSampleUnloaded;
	m_nLastNativeResult = m_Ops.getLoadState( m_Ops.pUserData, bank.pBank, &eState );
	if ( m_nLastNativeResult != 0 || eState == SIRFMODSampleState::FmodSampleError || eState == SIRFMODSampleState::FmodSampleUnloaded ) {
		bank.bUsable = 0;
		return SIRAudioResult::AudioBackendError;
	}
	if ( eState == SIRFMODSampleState::FmodSampleLoading ) {
		return SIRAudioResult::AudioPending;
	}
	bank.bUsable = 1;
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODBankStore::bindEvent( uint64_t nPackageId, uint64_t nEventId, const char *szEventPath ) noexcept
{
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( nEventId == 0 || szEventPath == nullptr || szEventPath[0] == '\0' ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	uint32_t iBank = 0;
	if ( !findBank( nPackageId, iBank ) || m_pBanks[iBank].bUsable != 1 ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	if ( m_nEventCount == m_nEventCapacity ) {
		return SIRAudioResult::AudioCapacity;
	}
	for ( uint32_t iEvent = 0; iEvent < m_nEventCount; ++iEvent ) {
		if ( m_pEvents[iEvent].nEventId == nEventId ) {
			return SIRAudioResult::AudioInvalidArgument;
		}
	}

	uint8_t bFound = 0;
	m_nLastNativeResult = m_Ops.containsEvent( m_Ops.pUserData, m_pContext->m_pStudio, m_pBanks[iBank].pBank, szEventPath, m_pAllocator, &bFound );
	if ( m_nLastNativeResult != 0 ) {
		return SIRAudioResult::AudioBackendError;
	}
	if ( bFound == 0 ) {
		return SIRAudioResult::AudioInvalidArgument;
	}

	const SIRAudioResult eResult = m_pVoices->registerEvent( nEventId, szEventPath );
	if ( eResult != SIRAudioResult::AudioOk ) {
		return eResult;
	}
	m_pEvents[m_nEventCount++] = { nPackageId, nEventId };
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODBankStore::unbindEvent( uint64_t nPackageId, uint64_t nEventId ) noexcept
{
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	for ( uint32_t iEvent = 0; iEvent < m_nEventCount; ++iEvent ) {
		if ( m_pEvents[iEvent].nPackageId == nPackageId && m_pEvents[iEvent].nEventId == nEventId ) {
			if ( m_pVoices->isInitialized() ) {
				const SIRAudioResult eResult = m_pVoices->unregisterEvent( nEventId );
				if ( eResult != SIRAudioResult::AudioOk ) {
					return eResult;
				}
			}
			if ( iEvent + 1 < m_nEventCount ) {
				memmove( m_pEvents + iEvent, m_pEvents + iEvent + 1, static_cast<size_t>( m_nEventCount - iEvent - 1 ) * sizeof( SIRFMODBankEvent ) );
			}
			--m_nEventCount;
			return SIRAudioResult::AudioOk;
		}
	}
	return SIRAudioResult::AudioInvalidArgument;
}

SIRAudioResult SIRFMODBankStore::preloadSamples( uint64_t nPackageId ) noexcept
{
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	uint32_t iBank = 0;
	if ( !findBank( nPackageId, iBank ) || m_pBanks[iBank].bUsable != 1 ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	if ( m_pBanks[iBank].bPreloadRequested != 0 ) {
		return SIRAudioResult::AudioOk;
	}
	m_nLastNativeResult = m_Ops.preloadSamples( m_Ops.pUserData, m_pBanks[iBank].pBank );
	if ( m_nLastNativeResult != 0 ) {
		return SIRAudioResult::AudioBackendError;
	}
	m_pBanks[iBank].bPreloadRequested = 1;
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODBankStore::getSampleState( uint64_t nPackageId, SIRFMODSampleState& eState ) noexcept
{
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	uint32_t iBank = 0;
	if ( !findBank( nPackageId, iBank ) || m_pBanks[iBank].bUsable != 1 ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	if ( m_pBanks[iBank].bPreloadRequested == 0 ) {
		eState = SIRFMODSampleState::FmodSampleUnloaded;
		return SIRAudioResult::AudioOk;
	}
	m_nLastNativeResult = m_Ops.sampleState( m_Ops.pUserData, m_pBanks[iBank].pBank, &eState );
	return m_nLastNativeResult == 0 ? SIRAudioResult::AudioOk : SIRAudioResult::AudioBackendError;
}

void SIRFMODBankStore::eraseBindings( uint64_t nPackageId ) noexcept
{
	uint32_t iEvent = 0;
	while ( iEvent < m_nEventCount ) {
		if ( m_pEvents[iEvent].nPackageId != nPackageId ) {
			++iEvent;
			continue;
		}
		if ( m_pVoices->isInitialized() ) {
			// Already checked all live instances before native bank unload.
			const SIRAudioResult eResult = m_pVoices->unregisterEvent( m_pEvents[iEvent].nEventId );
			if ( eResult != SIRAudioResult::AudioOk && eResult != SIRAudioResult::AudioInvalidArgument ) {
				abort();
			}
		}
		if ( iEvent + 1 < m_nEventCount ) {
			memmove( m_pEvents + iEvent, m_pEvents + iEvent + 1, static_cast<size_t>( m_nEventCount - iEvent - 1 ) * sizeof( SIRFMODBankEvent ) );
		}
		--m_nEventCount;
	}
}

SIRAudioResult SIRFMODBankStore::unloadBank( uint64_t nPackageId ) noexcept
{
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	uint32_t iBank = 0;
	if ( !findBank( nPackageId, iBank ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	// Exact bank owners can retire independently. Unscoped registrations
	// retain the conservative context-wide guard until their owner is known.
	if ( m_pContext->getUnscopedBankObjectCount() != 0 || m_pBanks[iBank].nBorrowedObjects != 0 ) {
		return SIRAudioResult::AudioBusy;
	}
	for ( uint32_t iEvent = 0; iEvent < m_nEventCount; ++iEvent ) {
		if ( m_pEvents[iEvent].nPackageId == nPackageId && m_pVoices->isEventInUse( m_pEvents[iEvent].nEventId ) ) {
			return SIRAudioResult::AudioBusy;
		}
	}

	m_nLastNativeResult = m_Ops.unload( m_Ops.pUserData, m_pBanks[iBank].pBank );
	if ( m_nLastNativeResult != 0 ) {
		return SIRAudioResult::AudioBackendError;
	}

	eraseBindings( nPackageId );
	if ( iBank + 1 < m_nBankCount ) {
		memmove( m_pBanks + iBank, m_pBanks + iBank + 1, static_cast<size_t>( m_nBankCount - iBank - 1 ) * sizeof( SIRFMODBankSlot ) );
	}
	--m_nBankCount;
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODBankStore::shutdown( void ) noexcept
{
	if ( m_pBanks == nullptr ) {
		return SIRAudioResult::AudioOk;
	}
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	for ( uint32_t iEvent = 0; iEvent < m_nEventCount; ++iEvent ) {
		if ( m_pVoices->isEventInUse( m_pEvents[iEvent].nEventId ) ) {
			return SIRAudioResult::AudioBusy;
		}
	}

	while ( m_nBankCount != 0 ) {
		const uint64_t nPackageId = m_pBanks[m_nBankCount - 1].nPackageId;
		const SIRAudioResult eResult = unloadBank( nPackageId );
		if ( eResult != SIRAudioResult::AudioOk ) {
			return eResult;
		}
	}
	releaseStorage();
	return SIRAudioResult::AudioOk;
}

bool SIRFMODBankStore::isBoundTo( const SIRFMODContext *pContext ) const noexcept
{
	return m_pContext == pContext && isReady();
}

SIRAudioResult SIRFMODBankStore::containsBankObject( uint64_t nPackageId, SIRFMODBankObjectKind eKind, const char *szPath ) noexcept
{
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( szPath == nullptr || szPath[0] == '\0' ||
		 ( eKind != SIRFMODBankObjectKind::FmodBankObjectBus && eKind != SIRFMODBankObjectKind::FmodBankObjectVca &&
			 eKind != SIRFMODBankObjectKind::FmodBankObjectSnapshot ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	uint32_t iBank = 0;
	if ( !findBank( nPackageId, iBank ) || m_pBanks[iBank].bUsable != 1 ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	uint8_t bFound = 0;
	m_nLastNativeResult = m_Ops.containsObject( m_Ops.pUserData, m_pContext->m_pStudio, m_pBanks[iBank].pBank, eKind, szPath, m_pAllocator, &bFound );
	if ( m_nLastNativeResult != 0 ) {
		return SIRAudioResult::AudioBackendError;
	}
	return bFound != 0 ? SIRAudioResult::AudioOk : SIRAudioResult::AudioInvalidArgument;
}

SIRAudioResult SIRFMODBankStore::pinBankObject( uint64_t nPackageId ) noexcept
{
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	uint32_t iBank = 0;
	if ( !findBank( nPackageId, iBank ) || m_pBanks[iBank].bUsable != 1 ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	if ( m_pBanks[iBank].nBorrowedObjects == UINT32_MAX ) {
		return SIRAudioResult::AudioCapacity;
	}
	++m_pBanks[iBank].nBorrowedObjects;
	return SIRAudioResult::AudioOk;
}

void SIRFMODBankStore::unpinBankObject( uint64_t nPackageId ) noexcept
{
	uint32_t iBank = 0;
	if ( !isReady() || !findBank( nPackageId, iBank ) || m_pBanks[iBank].nBorrowedObjects == 0 ) {
		abort();
	}
	--m_pBanks[iBank].nBorrowedObjects;
}

uint32_t SIRFMODBankStore::getBankObjectPinCount( uint64_t nPackageId ) const noexcept
{
	uint32_t iBank = 0;
	return isReady() && findBank( nPackageId, iBank ) ? m_pBanks[iBank].nBorrowedObjects : 0;
}

bool SIRFMODBankStore::hasLoadedBank( uint64_t nPackageId ) const noexcept
{
	uint32_t iBank = 0;
	return isReady() && findBank( nPackageId, iBank ) && m_pBanks[iBank].bUsable == 1;
}

uint32_t SIRFMODBankStore::getLoadedBankCount( void ) const noexcept
{
	return m_nBankCount;
}

uint32_t SIRFMODBankStore::getBoundEventCount( void ) const noexcept
{
	return m_nEventCount;
}

int32_t SIRFMODBankStore::getLastNativeResult( void ) const noexcept
{
	return m_nLastNativeResult;
}
