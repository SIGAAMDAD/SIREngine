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

#include <Audio/FMOD/SIRFMODPackageLoader.h>
#include <Core/Containers/Detail/SIRRawStorage.h>
#include <stdlib.h>
#include <string.h>

SIRFMODPackageLoader::~SIRFMODPackageLoader( void ) noexcept
{
	if ( shutdown() != SIRAudioResult::AudioOk ) {
		// Native bank handles cannot be discarded without a completed unload.
		abort();
	}
}

bool SIRFMODPackageLoader::findIndex( uint64_t nPackageId, uint32_t& iPackage ) const noexcept
{
	uint32_t iFirst = 0;
	uint32_t iEnd = m_nPackageCount;
	while ( iFirst < iEnd ) {
		const uint32_t iMiddle = iFirst + ( iEnd - iFirst ) / 2;
		if ( m_pEntries[iMiddle].nPackageId < nPackageId ) {
			iFirst = iMiddle + 1;
		} else {
			iEnd = iMiddle;
		}
	}
	iPackage = iFirst;
	return iFirst < m_nPackageCount && m_pEntries[iFirst].nPackageId == nPackageId;
}

SIRAudioResult SIRFMODPackageLoader::buildPlan( uint32_t iRoot, uint32_t& nPlanCount ) noexcept
{
	nPlanCount = 0;
	for ( uint32_t iPackage = 0; iPackage < m_nPackageCount; ++iPackage ) {
		m_pEntries[iPackage].bVisited = 0;
	}
	m_pEntries[iRoot].bVisited = 1;
	m_pFrames[0] = { iRoot, 0 };
	uint32_t nDepth = 1;

	while ( nDepth != 0 ) {
		SIRFMODPackageFrame& frame = m_pFrames[nDepth - 1];
		SIRAudioPackageRecord package{};
		if ( !m_pManifest->getPackageAt( frame.iPackage, package ) ) {
			return SIRAudioResult::AudioInvalidHandle;
		}
		if ( frame.iNextDependency < package.nDependencyCount ) {
			uint64_t nDependencyId = 0;
			if ( !m_pManifest->getPackageDependency( package.nPackageId, frame.iNextDependency, nDependencyId ) ) {
				return SIRAudioResult::AudioInvalidHandle;
			}
			++frame.iNextDependency;
			uint32_t iDependency = 0;
			if ( !findIndex( nDependencyId, iDependency ) ) {
				return SIRAudioResult::AudioInvalidHandle;
			}
			if ( m_pEntries[iDependency].bVisited == 1 ) {
				return SIRAudioResult::AudioInvalidArgument;
			}
			if ( m_pEntries[iDependency].bVisited == 0 ) {
				m_pEntries[iDependency].bVisited = 1;
				m_pFrames[nDepth] = { iDependency, 0 };
				++nDepth;
			}
			continue;
		}
		m_pEntries[frame.iPackage].bVisited = 2;
		m_pPlan[nPlanCount++] = frame.iPackage;
		--nDepth;
	}
	return SIRAudioResult::AudioOk;
}

void SIRFMODPackageLoader::releaseStorage( void ) noexcept
{
	if ( m_pEntries != nullptr ) {
		SIRRawStorage::deallocate(
			m_pAllocator, m_pEntries, static_cast<size_t>( m_nPackageCount * sizeof( SIRFMODPackageEntry ) ), alignof( SIRFMODPackageEntry )
		);
	}
	if ( m_pFrames != nullptr ) {
		SIRRawStorage::deallocate(
			m_pAllocator, m_pFrames, static_cast<size_t>( m_nPackageCount * sizeof( SIRFMODPackageFrame ) ), alignof( SIRFMODPackageFrame )
		);
	}
	if ( m_pPlan != nullptr ) {
		SIRRawStorage::deallocate( m_pAllocator, m_pPlan, static_cast<size_t>( m_nPackageCount * sizeof( uint32_t ) ), alignof( uint32_t ) );
	}
	if ( m_pLoadOrder != nullptr ) {
		SIRRawStorage::deallocate( m_pAllocator, m_pLoadOrder, static_cast<size_t>( m_nPackageCount * sizeof( uint32_t ) ), alignof( uint32_t ) );
	}
	m_pEntries = nullptr;
	m_pFrames = nullptr;
	m_pPlan = nullptr;
	m_pLoadOrder = nullptr;
	m_pManifest = nullptr;
	m_pBanks = nullptr;
	m_pAllocator = nullptr;
	m_Resolver = {};
	m_nManifestEpoch = 0;
	m_nPackageCount = 0;
	m_nLoadedCount = 0;
	clearAsync();
}

SIRAudioResult SIRFMODPackageLoader::initialize(
	const SIRAudioResourceStore *pManifest,
	SIRFMODBankStore *pBanks,
	const SIRContainerAllocator *pAllocator,
	SIRFMODPackagePathResolver resolver
) noexcept
{
	if ( m_pEntries != nullptr || pManifest == nullptr || !pManifest->isLoaded() || pManifest->getProvider() != SIRAudioProvider::AudioProviderFmod ||
		 pBanks == nullptr || !pBanks->isReady() || pBanks->getLoadedBankCount() != 0 || pBanks->getBoundEventCount() != 0 ||
		 !SIRRawStorage::isValidAllocator( pAllocator ) || resolver.resolve == nullptr ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	const uint32_t nPackageCount = pManifest->getPackageCount();
	if ( nPackageCount == 0 ) {
		return SIRAudioResult::AudioInvalidArgument;
	}

	m_pAllocator = pAllocator;
	m_nPackageCount = nPackageCount;
	void *pMemory = nullptr;
	if ( SIRRawStorage::tryAllocate(
			 pAllocator, static_cast<size_t>( nPackageCount * sizeof( SIRFMODPackageEntry ) ), alignof( SIRFMODPackageEntry ), &pMemory
		 ) != SIRContainerResult::Ok ) {
		releaseStorage();
		return SIRAudioResult::AudioCapacity;
	}
	m_pEntries = static_cast<SIRFMODPackageEntry *>( pMemory );
	pMemory = nullptr;
	if ( SIRRawStorage::tryAllocate(
			 pAllocator, static_cast<size_t>( nPackageCount * sizeof( SIRFMODPackageFrame ) ), alignof( SIRFMODPackageFrame ), &pMemory
		 ) != SIRContainerResult::Ok ) {
		releaseStorage();
		return SIRAudioResult::AudioCapacity;
	}
	m_pFrames = static_cast<SIRFMODPackageFrame *>( pMemory );
	pMemory = nullptr;
	if ( SIRRawStorage::tryAllocate( pAllocator, static_cast<size_t>( nPackageCount * sizeof( uint32_t ) ), alignof( uint32_t ), &pMemory ) !=
		 SIRContainerResult::Ok ) {
		releaseStorage();
		return SIRAudioResult::AudioCapacity;
	}
	m_pPlan = static_cast<uint32_t *>( pMemory );
	pMemory = nullptr;
	if ( SIRRawStorage::tryAllocate( pAllocator, static_cast<size_t>( nPackageCount * sizeof( uint32_t ) ), alignof( uint32_t ), &pMemory ) !=
		 SIRContainerResult::Ok ) {
		releaseStorage();
		return SIRAudioResult::AudioCapacity;
	}
	m_pLoadOrder = static_cast<uint32_t *>( pMemory );
	memset( m_pEntries, 0, static_cast<size_t>( nPackageCount * sizeof( SIRFMODPackageEntry ) ) );
	for ( uint32_t iPackage = 0; iPackage < nPackageCount; ++iPackage ) {
		SIRAudioPackageRecord package{};
		if ( !pManifest->getPackageAt( iPackage, package ) ) {
			releaseStorage();
			return SIRAudioResult::AudioInvalidArgument;
		}
		m_pEntries[iPackage].nPackageId = package.nPackageId;
	}
	m_pManifest = pManifest;
	m_pBanks = pBanks;
	m_Resolver = resolver;
	m_nManifestEpoch = pManifest->getEpoch();
	m_nLastFailedPackageId = 0;
	return SIRAudioResult::AudioOk;
}

bool SIRFMODPackageLoader::isReady( void ) const noexcept
{
	return m_pEntries != nullptr && m_pManifest != nullptr && m_pManifest->isLoaded() && m_pManifest->getEpoch() == m_nManifestEpoch && m_pBanks != nullptr &&
		   m_pBanks->isReady();
}

SIRAudioResult SIRFMODPackageLoader::rollbackTo( uint32_t nOldCount ) noexcept
{
	while ( m_nLoadedCount > nOldCount ) {
		const uint32_t iPackage = m_pLoadOrder[m_nLoadedCount - 1];
		const SIRAudioResult eResult = m_pBanks->unloadBank( m_pEntries[iPackage].nPackageId );
		if ( eResult != SIRAudioResult::AudioOk ) {
			m_nLastFailedPackageId = m_pEntries[iPackage].nPackageId;
			return eResult;
		}
		m_pEntries[iPackage].eState = 0;
		m_pEntries[iPackage].nReferences = 0;
		m_pEntries[iPackage].nRootReferences = 0;
		--m_nLoadedCount;
	}
	return SIRAudioResult::AudioOk;
}

void SIRFMODPackageLoader::clearAsync( void ) noexcept
{
	m_nAsyncRootId = 0;
	m_nAsyncPlanCount = 0;
	m_nAsyncStep = 0;
	m_nAsyncOldCount = 0;
	m_bAsyncPreloadSamples = false;
	m_eAsyncTerminalResult = SIRAudioResult::AudioPending;
}

SIRAudioResult SIRFMODPackageLoader::failAsync( SIRAudioResult eError ) noexcept
{
	m_eAsyncTerminalResult = eError;
	const SIRAudioResult eRollback = rollbackTo( m_nAsyncOldCount );
	if ( eRollback != SIRAudioResult::AudioOk ) {
		return eRollback;
	}
	clearAsync();
	return eError;
}

SIRAudioResult SIRFMODPackageLoader::beginLoadPackage( uint64_t nPackageId, bool bPreloadSamples ) noexcept
{
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( m_nAsyncRootId != 0 || m_pBanks->getLoadedBankCount() != m_nLoadedCount ) {
		return SIRAudioResult::AudioBusy;
	}
	uint32_t iRoot = 0;
	if ( !findIndex( nPackageId, iRoot ) ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	uint32_t nPlanCount = 0;
	const SIRAudioResult ePlan = buildPlan( iRoot, nPlanCount );
	if ( ePlan != SIRAudioResult::AudioOk ) {
		return ePlan;
	}
	if ( m_pEntries[iRoot].nRootReferences == UINT32_MAX ) {
		return SIRAudioResult::AudioCapacity;
	}
	for ( uint32_t iOrder = 0; iOrder < nPlanCount; ++iOrder ) {
		const SIRFMODPackageEntry& entry = m_pEntries[m_pPlan[iOrder]];
		if ( entry.eState == 2 || entry.eState == 3 ) {
			return SIRAudioResult::AudioBusy;
		}
		if ( entry.nReferences == UINT32_MAX ) {
			return SIRAudioResult::AudioCapacity;
		}
	}
	m_nAsyncRootId = nPackageId;
	m_nAsyncPlanCount = nPlanCount;
	m_nAsyncStep = 0;
	m_nAsyncOldCount = m_nLoadedCount;
	m_bAsyncPreloadSamples = bPreloadSamples;
	m_eAsyncTerminalResult = SIRAudioResult::AudioPending;
	m_nLastFailedPackageId = 0;
	return SIRAudioResult::AudioPending;
}

SIRAudioResult SIRFMODPackageLoader::pollLoadPackage( void ) noexcept
{
	if ( m_nAsyncRootId == 0 ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( m_eAsyncTerminalResult != SIRAudioResult::AudioPending ) {
		return failAsync( m_eAsyncTerminalResult );
	}
	if ( m_nAsyncStep < m_nAsyncPlanCount ) {
		const uint32_t iPackage = m_pPlan[m_nAsyncStep];
		SIRFMODPackageEntry& entry = m_pEntries[iPackage];
		SIRAudioResult eResult = SIRAudioResult::AudioOk;
		if ( entry.eState == 0 ) {
			SIRAudioPackageRecord package{};
			if ( !m_pManifest->getPackageAt( iPackage, package ) ) {
				m_nLastFailedPackageId = entry.nPackageId;
				return failAsync( SIRAudioResult::AudioInvalidHandle );
			}
			const char *szPath = nullptr;
			eResult = m_Resolver.resolve( m_Resolver.pUserData, package.nPackageId, package.nProviderPackageKey, &szPath );
			if ( eResult != SIRAudioResult::AudioOk ) {
				m_nLastFailedPackageId = entry.nPackageId;
				return failAsync( eResult );
			}
			if ( szPath == nullptr || szPath[0] == '\0' ) {
				m_nLastFailedPackageId = entry.nPackageId;
				return failAsync( SIRAudioResult::AudioInvalidArgument );
			}
			const uint32_t nPreviousBanks = m_pBanks->getLoadedBankCount();
			eResult = m_pBanks->beginLoadBank( entry.nPackageId, szPath );
			if ( m_pBanks->getLoadedBankCount() != nPreviousBanks ) {
				entry.eState = eResult == SIRAudioResult::AudioPending ? 3 : eResult == SIRAudioResult::AudioOk ? 1 : 2;
				m_pLoadOrder[m_nLoadedCount++] = iPackage;
			}
			if ( eResult != SIRAudioResult::AudioPending && eResult != SIRAudioResult::AudioOk ) {
				m_nLastFailedPackageId = entry.nPackageId;
				return failAsync( eResult );
			}
			if ( eResult == SIRAudioResult::AudioPending ) {
				return SIRAudioResult::AudioPending;
			}
		}
		if ( entry.eState == 3 ) {
			eResult = m_pBanks->pollBankLoad( entry.nPackageId );
			if ( eResult == SIRAudioResult::AudioPending ) {
				return SIRAudioResult::AudioPending;
			}
			if ( eResult != SIRAudioResult::AudioOk ) {
				entry.eState = 2;
				m_nLastFailedPackageId = entry.nPackageId;
				return failAsync( eResult );
			}
			entry.eState = 1;
		}
		if ( m_bAsyncPreloadSamples ) {
			eResult = m_pBanks->preloadSamples( entry.nPackageId );
			if ( eResult != SIRAudioResult::AudioOk ) {
				m_nLastFailedPackageId = entry.nPackageId;
				return failAsync( eResult );
			}
		}
		++m_nAsyncStep;
		if ( m_nAsyncStep < m_nAsyncPlanCount ) {
			return SIRAudioResult::AudioPending;
		}
	}
	uint32_t iRoot = 0;
	if ( !findIndex( m_nAsyncRootId, iRoot ) ) {
		return failAsync( SIRAudioResult::AudioInvalidHandle );
	}
	for ( uint32_t iOrder = 0; iOrder < m_nAsyncPlanCount; ++iOrder ) {
		++m_pEntries[m_pPlan[iOrder]].nReferences;
	}
	++m_pEntries[iRoot].nRootReferences;
	clearAsync();
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODPackageLoader::cancelLoadPackage( void ) noexcept
{
	if ( m_nAsyncRootId == 0 ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	return failAsync( SIRAudioResult::AudioCancelled );
}

uint64_t SIRFMODPackageLoader::getPendingPackageId( void ) const noexcept
{
	return m_nAsyncRootId;
}

SIRAudioResult SIRFMODPackageLoader::loadPackage( uint64_t nPackageId, bool bPreloadSamples ) noexcept
{
	if ( m_nAsyncRootId != 0 ) {
		return SIRAudioResult::AudioBusy;
	}
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	uint32_t iRoot = 0;
	if ( !findIndex( nPackageId, iRoot ) ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	if ( m_pBanks->getLoadedBankCount() != m_nLoadedCount ) {
		return SIRAudioResult::AudioBusy;
	}

	uint32_t nPlanCount = 0;
	SIRAudioResult eResult = buildPlan( iRoot, nPlanCount );
	if ( eResult != SIRAudioResult::AudioOk ) {
		return eResult;
	}
	if ( m_pEntries[iRoot].nRootReferences == UINT32_MAX ) {
		return SIRAudioResult::AudioCapacity;
	}
	for ( uint32_t iOrder = 0; iOrder < nPlanCount; ++iOrder ) {
		const SIRFMODPackageEntry& entry = m_pEntries[m_pPlan[iOrder]];
		if ( entry.eState == 2 ) {
			return SIRAudioResult::AudioBusy;
		}
		if ( entry.nReferences == UINT32_MAX ) {
			return SIRAudioResult::AudioCapacity;
		}
	}
	const uint32_t nPreviousLoaded = m_nLoadedCount;
	m_nLastFailedPackageId = 0;
	uint64_t nFailedPackageId = 0;
	for ( uint32_t iOrder = 0; iOrder < nPlanCount; ++iOrder ) {
		const uint32_t iPackage = m_pPlan[iOrder];
		SIRFMODPackageEntry& entry = m_pEntries[iPackage];
		nFailedPackageId = entry.nPackageId;
		if ( entry.eState == 0 ) {
			SIRAudioPackageRecord package{};
			if ( !m_pManifest->getPackageAt( iPackage, package ) ) {
				eResult = SIRAudioResult::AudioInvalidHandle;
				break;
			}
			const char *szPath = nullptr;
			eResult = m_Resolver.resolve( m_Resolver.pUserData, package.nPackageId, package.nProviderPackageKey, &szPath );
			if ( eResult != SIRAudioResult::AudioOk ) {
				break;
			}
			if ( szPath == nullptr || szPath[0] == '\0' ) {
				eResult = SIRAudioResult::AudioInvalidArgument;
				break;
			}
			const uint32_t nBeforeBankLoad = m_pBanks->getLoadedBankCount();
			eResult = m_pBanks->loadBank( entry.nPackageId, szPath );
			if ( m_pBanks->getLoadedBankCount() != nBeforeBankLoad ) {
				entry.eState = eResult == SIRAudioResult::AudioOk ? 1 : 2;
				m_pLoadOrder[m_nLoadedCount++] = iPackage;
			}
			if ( eResult != SIRAudioResult::AudioOk ) {
				break;
			}
		}
		if ( bPreloadSamples ) {
			eResult = m_pBanks->preloadSamples( entry.nPackageId );
			if ( eResult != SIRAudioResult::AudioOk ) {
				break;
			}
		}
	}
	if ( eResult == SIRAudioResult::AudioOk ) {
		for ( uint32_t iOrder = 0; iOrder < nPlanCount; ++iOrder ) {
			++m_pEntries[m_pPlan[iOrder]].nReferences;
		}
		++m_pEntries[iRoot].nRootReferences;
		return SIRAudioResult::AudioOk;
	}
	m_nLastFailedPackageId = nFailedPackageId;
	const SIRAudioResult eRollback = rollbackTo( nPreviousLoaded );
	return eRollback == SIRAudioResult::AudioOk ? eResult : eRollback;
}

bool SIRFMODPackageLoader::getPackageReferences( uint64_t nPackageId, uint32_t& nReferences, uint32_t& nRootReferences ) const noexcept
{
	uint32_t iPackage = 0;
	if ( m_pEntries == nullptr || !findIndex( nPackageId, iPackage ) ) {
		return false;
	}
	nReferences = m_pEntries[iPackage].nReferences;
	nRootReferences = m_pEntries[iPackage].nRootReferences;
	return true;
}

SIRAudioResult SIRFMODPackageLoader::collectUnused( void ) noexcept
{
	if ( m_nAsyncRootId != 0 ) {
		return SIRAudioResult::AudioBusy;
	}
	if ( m_pEntries == nullptr ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( m_pBanks == nullptr || !m_pBanks->isReady() || m_pBanks->getLoadedBankCount() != m_nLoadedCount ) {
		return SIRAudioResult::AudioBusy;
	}
	for ( uint32_t iOrder = m_nLoadedCount; iOrder != 0; ) {
		--iOrder;
		const uint32_t iPackage = m_pLoadOrder[iOrder];
		SIRFMODPackageEntry& entry = m_pEntries[iPackage];
		if ( entry.nReferences != 0 ) {
			continue;
		}
		const SIRAudioResult eResult = m_pBanks->unloadBank( entry.nPackageId );
		if ( eResult != SIRAudioResult::AudioOk ) {
			m_nLastFailedPackageId = entry.nPackageId;
			return eResult;
		}
		entry.eState = 0;
		entry.nRootReferences = 0;
		for ( uint32_t iShift = iOrder + 1; iShift < m_nLoadedCount; ++iShift ) {
			m_pLoadOrder[iShift - 1] = m_pLoadOrder[iShift];
		}
		--m_nLoadedCount;
	}
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODPackageLoader::releasePackage( uint64_t nPackageId ) noexcept
{
	if ( m_nAsyncRootId != 0 ) {
		return SIRAudioResult::AudioBusy;
	}
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	uint32_t iRoot = 0;
	if ( !findIndex( nPackageId, iRoot ) || m_pEntries[iRoot].nRootReferences == 0 ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	if ( m_pBanks->getLoadedBankCount() != m_nLoadedCount ) {
		return SIRAudioResult::AudioBusy;
	}

	uint32_t nPlanCount = 0;
	const SIRAudioResult ePlan = buildPlan( iRoot, nPlanCount );
	if ( ePlan != SIRAudioResult::AudioOk ) {
		return ePlan;
	}
	for ( uint32_t iOrder = 0; iOrder < nPlanCount; ++iOrder ) {
		if ( m_pEntries[m_pPlan[iOrder]].nReferences == 0 ) {
			return SIRAudioResult::AudioInvalidHandle;
		}
	}
	--m_pEntries[iRoot].nRootReferences;
	for ( uint32_t iOrder = 0; iOrder < nPlanCount; ++iOrder ) {
		--m_pEntries[m_pPlan[iOrder]].nReferences;
	}
	return collectUnused();
}

SIRAudioResult SIRFMODPackageLoader::unloadAll( void ) noexcept
{
	if ( m_nAsyncRootId != 0 ) {
		const SIRAudioResult eCancel = cancelLoadPackage();
		if ( eCancel != SIRAudioResult::AudioCancelled ) {
			return eCancel;
		}
	}
	if ( m_pEntries == nullptr ) {
		return SIRAudioResult::AudioOk;
	}
	if ( m_pBanks == nullptr || !m_pBanks->isReady() || m_pBanks->getLoadedBankCount() != m_nLoadedCount ) {
		return SIRAudioResult::AudioBusy;
	}
	for ( uint32_t iPackage = 0; iPackage < m_nPackageCount; ++iPackage ) {
		m_pEntries[iPackage].nReferences = 0;
		m_pEntries[iPackage].nRootReferences = 0;
	}
	return rollbackTo( 0 );
}

SIRAudioResult SIRFMODPackageLoader::shutdown( void ) noexcept
{
	if ( m_pEntries == nullptr ) {
		return SIRAudioResult::AudioOk;
	}
	const SIRAudioResult eResult = unloadAll();
	if ( eResult != SIRAudioResult::AudioOk ) {
		return eResult;
	}
	releaseStorage();
	return SIRAudioResult::AudioOk;
}

uint32_t SIRFMODPackageLoader::getLoadedCount( void ) const noexcept
{
	return m_nLoadedCount;
}

uint64_t SIRFMODPackageLoader::getLastFailedPackageId( void ) const noexcept
{
	return m_nLastFailedPackageId;
}
