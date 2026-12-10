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

#include <Audio/FMOD/SIRFMODSnapshotBackend.h>
#include <Audio/FMOD/SIRFMODBankStore.h>

#include <Core/Containers/Detail/SIRRawStorage.h>
#include <stdlib.h>
#include <string.h>

SIRFMODSnapshotBackend::~SIRFMODSnapshotBackend( void ) noexcept
{
	if ( shutdown() != SIRAudioResult::AudioOk ) {
		abort();
	}
}

bool SIRFMODSnapshotBackend::isReady( void ) const noexcept
{
	return m_bInitialized && m_pContext != nullptr && m_pContext->isReady() && m_pContext->getEpoch() == m_nContextEpoch;
}

SIRAudioResult SIRFMODSnapshotBackend::configure(
	SIRFMODContext *pContext,
	const SIRContainerAllocator *pAllocator,
	const SIRFMODSnapshotNativeOps& ops,
	uint32_t nMaxSnapshots
) noexcept
{
	if ( m_pContext != nullptr || m_bInitialized || pContext == nullptr || !pContext->isReady() || !SIRRawStorage::isValidAllocator( pAllocator ) ||
		 nMaxSnapshots == 0 || ops.nAbiVersion != 1 || ops.resolveSnapshot == nullptr || ops.createInstance == nullptr || ops.startInstance == nullptr ||
		 ops.stopInstance == nullptr || ops.releaseInstance == nullptr ) {
		return SIRAudioResult::AudioInvalidArgument;
	}

	m_pContext = pContext;
	m_pAllocator = pAllocator;
	m_Ops = ops;
	m_nCapacity = nMaxSnapshots;
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODSnapshotBackend::initialize( void ) noexcept
{
	if ( m_pContext == nullptr || m_pAllocator == nullptr || m_bInitialized || m_nCapacity == 0 || !m_pContext->isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}

	size_t nBytes = 0;
	if ( !SIRRawStorage::checkedMultiply( m_nCapacity, sizeof( SIRFMODSnapshotRecord ), &nBytes ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}

	void *pMemory = nullptr;
	if ( SIRRawStorage::tryAllocate( m_pAllocator, nBytes, alignof( SIRFMODSnapshotRecord ), &pMemory ) != SIRContainerResult::Ok ) {
		return SIRAudioResult::AudioCapacity;
	}

	m_pSnapshots = static_cast<SIRFMODSnapshotRecord *>( pMemory );
	memset( m_pSnapshots, 0, nBytes );
	m_nCount = 0;
	m_nContextEpoch = m_pContext->getEpoch();
	m_nLastNativeResult = 0;
	m_bInitialized = true;
	return SIRAudioResult::AudioOk;
}

void SIRFMODSnapshotBackend::releaseStorage( void ) noexcept
{
	if ( m_pSnapshots != nullptr ) {
		SIRRawStorage::deallocate(
			m_pAllocator, m_pSnapshots, static_cast<size_t>( m_nCapacity * sizeof( SIRFMODSnapshotRecord ) ), alignof( SIRFMODSnapshotRecord )
		);
	}
	m_pSnapshots = nullptr;
	m_pContext = nullptr;
	m_pAllocator = nullptr;
	m_Ops = {};
	m_nContextEpoch = 0;
	m_nCapacity = 0;
	m_nCount = 0;
	m_nLastNativeResult = 0;
	m_bInitialized = false;
}

SIRAudioResult SIRFMODSnapshotBackend::releaseInstance( SIRFMODSnapshotRecord& record, bool bStop, SIRAudioStopMode eMode ) noexcept
{
	if ( record.pInstance == nullptr ) {
		return SIRAudioResult::AudioOk;
	}

	if ( bStop && record.bStarted != 0 ) {
		m_nLastNativeResult = m_Ops.stopInstance( m_Ops.pUserData, record.pInstance, eMode );
		if ( m_nLastNativeResult != 0 ) {
			return SIRAudioResult::AudioBackendError;
		}
		record.bStarted = 0;
	}

	m_nLastNativeResult = m_Ops.releaseInstance( m_Ops.pUserData, record.pInstance );
	if ( m_nLastNativeResult != 0 ) {
		return SIRAudioResult::AudioBackendError;
	}
	record.pInstance = nullptr;
	record.bStarted = 0;
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODSnapshotBackend::shutdown( void ) noexcept
{
	if ( m_pSnapshots == nullptr ) {
		releaseStorage();
		return SIRAudioResult::AudioOk;
	}
	if ( !isReady() ) {
		for ( uint32_t iSnapshot = 0; iSnapshot < m_nCount; ++iSnapshot ) {
			if ( m_pSnapshots[iSnapshot].pInstance != nullptr ) {
				return SIRAudioResult::AudioNotInitialized;
			}
		}
	} else {
		for ( uint32_t iSnapshot = 0; iSnapshot < m_nCount; ++iSnapshot ) {
			const SIRAudioResult eResult = releaseInstance( m_pSnapshots[iSnapshot], true, SIRAudioStopMode::AudioStopImmediate );
			if ( eResult != SIRAudioResult::AudioOk ) {
				return eResult;
			}
		}
	}
	for ( uint32_t iSnapshot = 0; iSnapshot < m_nCount; ++iSnapshot ) {
		const SIRFMODSnapshotRecord& record = m_pSnapshots[iSnapshot];
		if ( record.pBankStore != nullptr ) {
			record.pBankStore->unpinBankObject( record.nPackageId );
		}
		m_pContext->unpinBorrowedBankObject( record.pBankStore != nullptr );
	}
	releaseStorage();
	return SIRAudioResult::AudioOk;
}

bool SIRFMODSnapshotBackend::findSnapshot( uint64_t nSnapshotId, uint32_t& iIndex ) const noexcept
{
	uint32_t iLow = 0;
	uint32_t iHigh = m_nCount;
	while ( iLow < iHigh ) {
		const uint32_t iMiddle = iLow + ( iHigh - iLow ) / 2;
		if ( m_pSnapshots[iMiddle].nSnapshotId < nSnapshotId ) {
			iLow = iMiddle + 1;
		} else {
			iHigh = iMiddle;
		}
	}
	iIndex = iLow;
	return iLow < m_nCount && m_pSnapshots[iLow].nSnapshotId == nSnapshotId;
}

SIRAudioResult SIRFMODSnapshotBackend::registerSnapshot( uint64_t nSnapshotId, const char *szPath ) noexcept
{
	return registerSnapshotInternal( nSnapshotId, szPath, nullptr, 0 );
}

SIRAudioResult SIRFMODSnapshotBackend::registerSnapshotFromBank(
	uint64_t nSnapshotId,
	uint64_t nPackageId,
	SIRFMODBankStore *pBankStore,
	const char *szPath
) noexcept
{
	return registerSnapshotInternal( nSnapshotId, szPath, pBankStore, nPackageId );
}

SIRAudioResult SIRFMODSnapshotBackend::registerSnapshotInternal(
	uint64_t nSnapshotId,
	const char *szPath,
	SIRFMODBankStore *pBankStore,
	uint64_t nPackageId
) noexcept
{
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( nSnapshotId == 0 || szPath == nullptr || strncmp( szPath, "snapshot:/", 10 ) != 0 || szPath[10] == '\0' ||
		 ( pBankStore == nullptr && nPackageId != 0 ) || ( pBankStore != nullptr && nPackageId == 0 ) ||
		 ( pBankStore != nullptr && !pBankStore->isBoundTo( m_pContext ) ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}

	uint32_t iInsert = 0;
	if ( findSnapshot( nSnapshotId, iInsert ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	if ( m_nCount >= m_nCapacity ) {
		return SIRAudioResult::AudioCapacity;
	}

	if ( pBankStore != nullptr ) {
		const SIRAudioResult eMembership = pBankStore->containsBankObject( nPackageId, SIRFMODBankObjectKind::FmodBankObjectSnapshot, szPath );
		if ( eMembership != SIRAudioResult::AudioOk ) {
			return eMembership;
		}
	}
	void *pDescription = nullptr;
	m_nLastNativeResult = m_Ops.resolveSnapshot( m_Ops.pUserData, m_pContext->m_pStudio, szPath, &pDescription );
	if ( m_nLastNativeResult != 0 || pDescription == nullptr ) {
		return SIRAudioResult::AudioBackendError;
	}

	if ( pBankStore != nullptr ) {
		const SIRAudioResult ePin = pBankStore->pinBankObject( nPackageId );
		if ( ePin != SIRAudioResult::AudioOk ) {
			return ePin;
		}
	}
	if ( !m_pContext->pinBorrowedBankObject( pBankStore != nullptr ) ) {
		if ( pBankStore != nullptr ) {
			pBankStore->unpinBankObject( nPackageId );
		}
		return SIRAudioResult::AudioCapacity;
	}
	if ( iInsert < m_nCount ) {
		memmove( m_pSnapshots + iInsert + 1, m_pSnapshots + iInsert, static_cast<size_t>( m_nCount - iInsert ) * sizeof( SIRFMODSnapshotRecord ) );
	}
	m_pSnapshots[iInsert] = { nSnapshotId, nPackageId, pDescription, nullptr, pBankStore, 0, {} };
	++m_nCount;
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODSnapshotBackend::unregisterSnapshot( uint64_t nSnapshotId ) noexcept
{
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	uint32_t iIndex = 0;
	if ( !findSnapshot( nSnapshotId, iIndex ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	if ( m_pSnapshots[iIndex].pInstance != nullptr ) {
		return SIRAudioResult::AudioBusy;
	}

	const SIRFMODSnapshotRecord record = m_pSnapshots[iIndex];
	if ( iIndex + 1 < m_nCount ) {
		memmove( m_pSnapshots + iIndex, m_pSnapshots + iIndex + 1, static_cast<size_t>( m_nCount - iIndex - 1 ) * sizeof( SIRFMODSnapshotRecord ) );
	}
	--m_nCount;
	if ( record.pBankStore != nullptr ) {
		record.pBankStore->unpinBankObject( record.nPackageId );
	}
	m_pContext->unpinBorrowedBankObject( record.pBankStore != nullptr );
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODSnapshotBackend::startSnapshot( uint64_t nSnapshotId ) noexcept
{
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	uint32_t iIndex = 0;
	if ( !findSnapshot( nSnapshotId, iIndex ) ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	SIRFMODSnapshotRecord& record = m_pSnapshots[iIndex];
	if ( record.pInstance != nullptr ) {
		return SIRAudioResult::AudioBusy;
	}

	void *pInstance = nullptr;
	m_nLastNativeResult = m_Ops.createInstance( m_Ops.pUserData, record.pDescription, &pInstance );
	const int32_t nCreateResult = m_nLastNativeResult;
	if ( nCreateResult != 0 || pInstance == nullptr ) {
		if ( pInstance != nullptr ) {
			record.pInstance = pInstance;
			const SIRAudioResult eRelease = releaseInstance( record, false, SIRAudioStopMode::AudioStopImmediate );
			if ( eRelease != SIRAudioResult::AudioOk ) {
				return eRelease;
			}
		}
		m_nLastNativeResult = nCreateResult;
		return SIRAudioResult::AudioBackendError;
	}

	record.pInstance = pInstance;
	m_nLastNativeResult = m_Ops.startInstance( m_Ops.pUserData, pInstance );
	if ( m_nLastNativeResult != 0 ) {
		const int32_t nStartResult = m_nLastNativeResult;
		const SIRAudioResult eRelease = releaseInstance( record, false, SIRAudioStopMode::AudioStopImmediate );
		if ( eRelease != SIRAudioResult::AudioOk ) {
			return eRelease;
		}
		m_nLastNativeResult = nStartResult;
		return SIRAudioResult::AudioBackendError;
	}
	record.bStarted = 1;
	return SIRAudioResult::AudioOk;
}

SIRAudioResult SIRFMODSnapshotBackend::stopSnapshot( uint64_t nSnapshotId, SIRAudioStopMode eMode ) noexcept
{
	if ( !isReady() ) {
		return SIRAudioResult::AudioNotInitialized;
	}
	if ( eMode != SIRAudioStopMode::AudioStopAllowFade && eMode != SIRAudioStopMode::AudioStopImmediate ) {
		return SIRAudioResult::AudioInvalidArgument;
	}
	uint32_t iIndex = 0;
	if ( !findSnapshot( nSnapshotId, iIndex ) || m_pSnapshots[iIndex].pInstance == nullptr ) {
		return SIRAudioResult::AudioInvalidHandle;
	}
	return releaseInstance( m_pSnapshots[iIndex], true, eMode );
}

bool SIRFMODSnapshotBackend::isBoundTo( const SIRFMODContext *pContext ) const noexcept
{
	return m_pContext == pContext && isReady();
}

uint32_t SIRFMODSnapshotBackend::getSnapshotCount( void ) const noexcept
{
	return m_nCount;
}

uint32_t SIRFMODSnapshotBackend::getActiveInstanceCount( void ) const noexcept
{
	uint32_t nCount = 0;
	for ( uint32_t iSnapshot = 0; iSnapshot < m_nCount; ++iSnapshot ) {
		if ( m_pSnapshots[iSnapshot].pInstance != nullptr ) {
			++nCount;
		}
	}
	return nCount;
}

int32_t SIRFMODSnapshotBackend::getLastNativeResult( void ) const noexcept
{
	return m_nLastNativeResult;
}
