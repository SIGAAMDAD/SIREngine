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

#include <Audio/FMOD/SIRFMODContext.h>

#include <atomic>
#include <stdlib.h>
#include <limits.h>

static std::atomic<uint64_t> s_nFMODEpoch = std::atomic<uint64_t>( 1 );

SIRFMODContext::~SIRFMODContext( void ) noexcept
{
	if ( shutdown() != SIRFMODContextResult::FmodOk ) {
		// The caller must resolve release failure before destroying the owner.
		abort();
	}
}

SIRFMODContextResult SIRFMODContext::rollback( SIRFMODContextResult eOriginalError, int32_t nNativeError ) noexcept
{
	const SIRFMODContextResult eShutdown = shutdown();
	if ( eShutdown != SIRFMODContextResult::FmodOk ) {
		return eShutdown;
	}
	m_nLastNativeResult = nNativeError;
	return eOriginalError;
}

SIRFMODContextResult SIRFMODContext::initialize( const SIRFMODContextConfig& config, const SIRFMODNativeOps& ops ) noexcept
{
	if ( m_eState != SIRFMODContextState::FmodContextEmpty ) {
		return SIRFMODContextResult::FmodBadState;
	}
	if ( config.nMaxChannels <= 0 || config.nMaxChannels > 4095 || config.iOutputDriver < -1 || ( config.bNoSound != 0 && config.iOutputDriver >= 0 ) ||
		 config.nReserved != 0 || ops.nAbiVersion != 3 || ops.nSDKVersion == 0 || ops.createStudio == nullptr || ops.getCore == nullptr ||
		 ops.getVersion == nullptr || ops.getDriverCount == nullptr || ops.setDriver == nullptr || ops.queryOutputDevice == nullptr ||
		 ops.setNoSound == nullptr || ops.initializeStudio == nullptr || ops.updateStudio == nullptr || ops.releaseStudio == nullptr ||
		 ops.registerDeviceLoss == nullptr ) {
		return SIRFMODContextResult::FmodInvalidArgument;
	}

	m_Ops = ops;
	m_nLastNativeResult = 0;
	m_nRuntimeVersion = 0;
	m_nDeviceLossSignals.store( 0, std::memory_order_relaxed );
	m_nAcknowledgedDeviceLoss = 0;
	m_nRecoveryAttempts = 0;
	m_nSuccessfulRecoveries = 0;
	m_bNoSound = config.bNoSound != 0;
	void *pStudio = nullptr;
	const int32_t nCreateResult = m_Ops.createStudio( m_Ops.pUserData, &pStudio );
	if ( pStudio == nullptr ) {
		m_Ops = {};
		m_nLastNativeResult = nCreateResult;
		return SIRFMODContextResult::FmodNativeError;
	}
	m_pStudio = pStudio;
	m_eState = SIRFMODContextState::FmodContextCreated;
	if ( nCreateResult != 0 ) {
		return rollback( SIRFMODContextResult::FmodNativeError, nCreateResult );
	}

	void *pCore = nullptr;
	const int32_t nCoreResult = m_Ops.getCore( m_Ops.pUserData, m_pStudio, &pCore );
	if ( nCoreResult != 0 || pCore == nullptr ) {
		return rollback( SIRFMODContextResult::FmodNativeError, nCoreResult );
	}
	m_pCoreBorrowed = pCore;
	uint32_t nRuntimeVersion = 0;
	const int32_t nVersionResult = m_Ops.getVersion( m_Ops.pUserData, m_pCoreBorrowed, &nRuntimeVersion );
	if ( nVersionResult != 0 ) {
		return rollback( SIRFMODContextResult::FmodNativeError, nVersionResult );
	}
	if ( nRuntimeVersion != m_Ops.nSDKVersion ) {
		return rollback( SIRFMODContextResult::FmodVersionMismatch, 0 );
	}
	const int32_t nCallbackResult = m_Ops.registerDeviceLoss( m_Ops.pUserData, m_pCoreBorrowed, this, notifyDeviceLoss );
	if ( nCallbackResult != 0 ) {
		return rollback( SIRFMODContextResult::FmodNativeError, nCallbackResult );
	}

	if ( config.bNoSound != 0 ) {
		const int32_t nOutputResult = m_Ops.setNoSound( m_Ops.pUserData, m_pCoreBorrowed );
		if ( nOutputResult != 0 ) {
			return rollback( SIRFMODContextResult::FmodNativeError, nOutputResult );
		}
	} else if ( config.iOutputDriver >= 0 ) {
		int32_t nDriverCount = 0;
		const int32_t nCountResult = m_Ops.getDriverCount( m_Ops.pUserData, m_pCoreBorrowed, &nDriverCount );
		if ( nCountResult != 0 ) {
			return rollback( SIRFMODContextResult::FmodNativeError, nCountResult );
		}
		if ( config.iOutputDriver >= nDriverCount ) {
			return rollback( SIRFMODContextResult::FmodInvalidDriver, 0 );
		}
		const int32_t nDriverResult = m_Ops.setDriver( m_Ops.pUserData, m_pCoreBorrowed, config.iOutputDriver );
		if ( nDriverResult != 0 ) {
			return rollback( SIRFMODContextResult::FmodNativeError, nDriverResult );
		}
	}

	const int32_t nInitializeResult = m_Ops.initializeStudio( m_Ops.pUserData, m_pStudio, &config );
	if ( nInitializeResult != 0 ) {
		return rollback( SIRFMODContextResult::FmodNativeError, nInitializeResult );
	}
	m_eState = SIRFMODContextState::FmodContextReady;
	m_nRuntimeVersion = nRuntimeVersion;
	m_nEpoch = s_nFMODEpoch.fetch_add( 1, std::memory_order_relaxed );
	m_nOutputGeneration = m_nEpoch;
	m_iOutputDriver = config.iOutputDriver;
	m_nOutputPhysicalId = 0;
	if ( !m_bNoSound ) {
		int32_t iSelected = -1;
		uint64_t nPhysical = 0;
		const int32_t nQueryResult = m_Ops.queryOutputDevice( m_Ops.pUserData, m_pCoreBorrowed, &iSelected, &nPhysical );
		if ( nQueryResult != 0 || iSelected < 0 ) {
			return rollback( SIRFMODContextResult::FmodNativeError, nQueryResult == 0 ? -1 : nQueryResult );
		}
		m_iOutputDriver = iSelected;
		m_nOutputPhysicalId = nPhysical;
	}
	return SIRFMODContextResult::FmodOk;
}

SIRFMODContextResult SIRFMODContext::shutdown( void ) noexcept
{
	// Borrowed Studio object pointers become invalid when a bank or Studio
	// releases their descriptions. Preserve the owner for explicit cleanup.
	if ( m_nBorrowedBankObjects != 0 ) {
		return SIRFMODContextResult::FmodBadState;
	}
	if ( m_pStudio == nullptr ) {
		m_Ops = {};
		m_eState = SIRFMODContextState::FmodContextEmpty;
		m_pCoreBorrowed = nullptr;
		m_nRuntimeVersion = 0;
		m_nEpoch = 0;
		m_nOutputGeneration = 0;
		m_iOutputDriver = -1;
		m_nOutputPhysicalId = 0;
		return SIRFMODContextResult::FmodOk;
	}
	const int32_t nResult = m_Ops.releaseStudio( m_Ops.pUserData, m_pStudio );
	if ( nResult != 0 ) {
		m_eState = SIRFMODContextState::FmodContextReleaseFailed;
		m_nLastNativeResult = nResult;
		return SIRFMODContextResult::FmodReleaseError;
	}
	m_pStudio = nullptr;
	m_pCoreBorrowed = nullptr;
	m_Ops = {};
	m_eState = SIRFMODContextState::FmodContextEmpty;
	m_nLastNativeResult = 0;
	m_nRuntimeVersion = 0;
	m_nEpoch = 0;
	m_nOutputGeneration = 0;
	m_iOutputDriver = -1;
	m_nOutputPhysicalId = 0;
	m_nBorrowedBankObjects = 0;
	m_nUnscopedBankObjects = 0;
	m_nDeviceLossSignals.store( 0, std::memory_order_relaxed );
	m_nAcknowledgedDeviceLoss = 0;
	m_bNoSound = false;
	return SIRFMODContextResult::FmodOk;
}

SIRFMODContextResult SIRFMODContext::update( void ) noexcept
{
	if ( m_eState != SIRFMODContextState::FmodContextReady ) {
		return SIRFMODContextResult::FmodBadState;
	}
	const int32_t nResult = m_Ops.updateStudio( m_Ops.pUserData, m_pStudio );
	m_nLastNativeResult = nResult;
	return nResult == 0 ? SIRFMODContextResult::FmodOk : SIRFMODContextResult::FmodNativeError;
}

SIRFMODContextResult SIRFMODContext::getDriverCount( int32_t& nCount ) noexcept
{
	nCount = 0;
	if ( m_eState != SIRFMODContextState::FmodContextReady ) {
		return SIRFMODContextResult::FmodBadState;
	}
	const int32_t nResult = m_Ops.getDriverCount( m_Ops.pUserData, m_pCoreBorrowed, &nCount );
	m_nLastNativeResult = nResult;
	return nResult == 0 ? SIRFMODContextResult::FmodOk : SIRFMODContextResult::FmodNativeError;
}

SIRFMODContextResult SIRFMODContext::changeDriver( int32_t iDriver ) noexcept
{
	if ( m_eState != SIRFMODContextState::FmodContextReady ) {
		return SIRFMODContextResult::FmodBadState;
	}
	int32_t nCount = 0;
	const SIRFMODContextResult eCount = getDriverCount( nCount );
	if ( eCount != SIRFMODContextResult::FmodOk ) {
		return eCount;
	}
	if ( iDriver < 0 || iDriver >= nCount ) {
		return SIRFMODContextResult::FmodInvalidDriver;
	}
	const int32_t nResult = m_Ops.setDriver( m_Ops.pUserData, m_pCoreBorrowed, iDriver );
	m_nLastNativeResult = nResult;
	if ( nResult != 0 ) {
		return SIRFMODContextResult::FmodNativeError;
	}
	// The native change has already happened. Invalidate the prior identity
	// even if querying the new physical endpoint fails.
	++m_nOutputGeneration;
	if ( m_nOutputGeneration == 0 ) {
		m_nOutputGeneration = 1;
	}
	m_iOutputDriver = iDriver;
	m_nOutputPhysicalId = 0;
	int32_t iSelected = -1;
	uint64_t nPhysical = 0;
	const int32_t nQueryResult = m_Ops.queryOutputDevice( m_Ops.pUserData, m_pCoreBorrowed, &iSelected, &nPhysical );
	m_nLastNativeResult = nQueryResult;
	if ( nQueryResult != 0 || iSelected < 0 ) {
		return SIRFMODContextResult::FmodNativeError;
	}
	m_iOutputDriver = iSelected;
	m_nOutputPhysicalId = nPhysical;
	return SIRFMODContextResult::FmodOk;
}

void SIRFMODContext::notifyDeviceLoss( void *pOwner ) noexcept
{
	SIRFMODContext *pContext = static_cast<SIRFMODContext *>( pOwner );
	if ( pContext != nullptr ) {
		pContext->m_nDeviceLossSignals.fetch_add( 1, std::memory_order_release );
	}
}

bool SIRFMODContext::needsDeviceRecovery( void ) const noexcept
{
	return m_nDeviceLossSignals.load( std::memory_order_acquire ) != m_nAcknowledgedDeviceLoss;
}

uint32_t SIRFMODContext::getDeviceLossSignalCount( void ) const noexcept
{
	return m_nDeviceLossSignals.load( std::memory_order_acquire );
}

uint32_t SIRFMODContext::getSuccessfulRecoveryCount( void ) const noexcept
{
	return m_nSuccessfulRecoveries;
}

SIRFMODContextResult SIRFMODContext::recoverOutput( int32_t iPreferredDriver, bool bFallbackToFirst ) noexcept
{
	if ( !isReady() || m_bNoSound ) {
		return SIRFMODContextResult::FmodBadState;
	}
	++m_nRecoveryAttempts;
	int32_t nDrivers = 0;
	const SIRFMODContextResult eCount = getDriverCount( nDrivers );
	if ( eCount != SIRFMODContextResult::FmodOk ) {
		return eCount;
	}
	if ( nDrivers <= 0 ) {
		return SIRFMODContextResult::FmodInvalidDriver;
	}
	int32_t iTarget = iPreferredDriver;
	if ( iTarget < 0 || iTarget >= nDrivers ) {
		if ( !bFallbackToFirst ) {
			return SIRFMODContextResult::FmodInvalidDriver;
		}
		iTarget = 0;
	}
	SIRFMODContextResult eResult = changeDriver( iTarget );
	if ( eResult != SIRFMODContextResult::FmodOk && bFallbackToFirst && iTarget != 0 ) {
		eResult = changeDriver( 0 );
	}
	if ( eResult != SIRFMODContextResult::FmodOk ) {
		return eResult;
	}
	const uint32_t nBeforeUpdate = m_nDeviceLossSignals.load( std::memory_order_acquire );
	eResult = update();
	if ( eResult != SIRFMODContextResult::FmodOk || m_nDeviceLossSignals.load( std::memory_order_acquire ) != nBeforeUpdate ) {
		return SIRFMODContextResult::FmodNativeError;
	}
	m_nAcknowledgedDeviceLoss = nBeforeUpdate;
	++m_nSuccessfulRecoveries;
	return SIRFMODContextResult::FmodOk;
}

bool SIRFMODContext::isReady( void ) const noexcept
{
	return m_eState == SIRFMODContextState::FmodContextReady;
}

SIRFMODContextState SIRFMODContext::getState( void ) const noexcept
{
	return m_eState;
}

int32_t SIRFMODContext::getLastNativeResult( void ) const noexcept
{
	return m_nLastNativeResult;
}

uint32_t SIRFMODContext::getRuntimeVersion( void ) const noexcept
{
	return m_nRuntimeVersion;
}

bool SIRFMODContext::pinBorrowedBankObject( bool bBankScoped ) noexcept
{
	if ( !isReady() || m_nBorrowedBankObjects == UINT32_MAX || ( !bBankScoped && m_nUnscopedBankObjects == UINT32_MAX ) ) {
		return false;
	}
	++m_nBorrowedBankObjects;
	if ( !bBankScoped ) {
		++m_nUnscopedBankObjects;
	}
	return true;
}

void SIRFMODContext::unpinBorrowedBankObject( bool bBankScoped ) noexcept
{
	if ( m_nBorrowedBankObjects == 0 || ( !bBankScoped && m_nUnscopedBankObjects == 0 ) ) {
		abort();
	}
	--m_nBorrowedBankObjects;
	if ( !bBankScoped ) {
		--m_nUnscopedBankObjects;
	}
}

uint32_t SIRFMODContext::getBorrowedBankObjectCount( void ) const noexcept
{
	return m_nBorrowedBankObjects;
}

uint32_t SIRFMODContext::getUnscopedBankObjectCount( void ) const noexcept
{
	return m_nUnscopedBankObjects;
}

uint64_t SIRFMODContext::getEpoch( void ) const noexcept
{
	return m_nEpoch;
}

SIRPlatformDeviceIdentity SIRFMODContext::getOutputDeviceIdentity( void ) const noexcept
{
	if ( !isReady() || m_bNoSound || needsDeviceRecovery() ) {
		return {};
	}
	const uint64_t nNative = m_iOutputDriver < 0 ? 0 : static_cast<uint64_t>( m_iOutputDriver ) + 1;
	return { nNative, m_nOutputPhysicalId, m_nOutputGeneration, SIRPlatformDeviceBackend::PlatformDeviceFmod, 0 };
}
