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

#include "Core/Systems/SIREngineSystem.h"
#include <Core/Console/SIRConsoleSystem.h>

#include <cmath>
#include <cstdlib>
#include <cstring>

SIRConsoleSystem::SIRConsoleSystem( const SIRConsoleSystemConfig& config ) noexcept
	: m_Config( config )
{
}

SIRConsoleSystem::~SIRConsoleSystem() noexcept = default;

bool SIRConsoleSystem::isInitialized( void ) const noexcept
{
	return m_bInitialized;
}

SIRSystemResult SIRConsoleSystem::initialize( void ) noexcept
{
	if ( m_bInitialized ) {
		return SIRSystemResult::SystemBusy;
	}
	if ( m_Config.pPool == nullptr ) {
		return SIRSystemResult::SystemError;
	}
	if ( m_Config.nCVarCapacity == 0 || m_Config.nCVarCapacity > 256 ) {
		return SIRSystemResult::SystemError;
	}
	if ( m_Config.nCommandCapacity == 0 || m_Config.nCommandCapacity > 64 ) {
		return SIRSystemResult::SystemError;
	}
	if ( m_Config.nCommandBytes == 0 || m_Config.nCommandBytes > 512 || m_Config.nOverrideCapacity > 512 ) {
		return SIRSystemResult::SystemError;
	}

	m_nCVarCapacity = m_Config.nCVarCapacity;
	m_nCommandCapacity = m_Config.nCommandCapacity;
	m_nCommandBytes = m_Config.nCommandBytes;
	m_nOverrideCapacity = m_Config.nOverrideCapacity;
	m_nRevision = 0;
	m_nSerial = 1;
	m_nNextRequest = 1;
	memset( m_bActive, 0, sizeof( m_bActive ) );
	memset( m_bOverrideActive, 0, sizeof( m_bOverrideActive ) );
	memset( m_DefaultNarrowValues, 0, sizeof( m_DefaultNarrowValues ) );
	memset( m_DefaultWideValues, 0, sizeof( m_DefaultWideValues ) );
	m_bStartupSealed = false;
	m_nCommandRead.store( 0, std::memory_order_relaxed );
	m_nCommandWrite.store( 0, std::memory_order_relaxed );
	if ( m_Config.pLogger != nullptr && !m_Config.bHeadless ) {
		if ( !m_LogSink.initialize( m_Config.nLogCapacity, *m_Config.pPool ) || m_Config.pLogger->attachSink( m_LogSink ) != SIRLogSinkResult::LogSinkOk ) {
			m_LogSink.reset();
			return SIRSystemResult::SystemError;
		}
	}
	m_bStopping = false;
	m_bInitialized = true;
	return SIRSystemResult::SystemOk;
}

SIRSystemResult SIRConsoleSystem::shutdown( void ) noexcept
{
	if ( !m_bInitialized ) {
		return SIRSystemResult::SystemOk;
	}
	m_bStopping = true;
	if ( m_Config.pLogger != nullptr && !m_Config.bHeadless && m_Config.pLogger->detachSink( m_LogSink ) == SIRLogSinkResult::LogSinkBusy ) {
		return SIRSystemResult::SystemBusy;
	}
	m_bInitialized = false;
	m_bStopping = false;
	m_LogSink.reset();
	return SIRSystemResult::SystemOk;
}

void SIRConsoleSystem::update( float fDeltaSeconds ) noexcept
{
	static_cast<void>( fDeltaSeconds );
	if ( !m_bInitialized ) {
		return;
	}
	static_cast<void>( pumpCommands( std::numeric_limits<uint32_t>::max() ) );
	for ( uint32_t i = 0; i < m_nCVarCapacity; ++i ) {
		if ( m_bActive[i] && m_nKind[i] == 1 && ( m_nFlags[i] & SIR_CVAR_FLAG_LATCHED ) != 0 ) {
			applyPending( i );
		}
	}
	m_bStartupSealed = true;
	if ( m_Config.pLogger != nullptr && !m_Config.bHeadless ) {
		SIRConsoleLogRecord records[16]{};
		static_cast<void>( m_LogSink.drain( records, 16 ) );
	}
}

uint32_t SIRConsoleSystem::sourcePriority( SIRCVarSource eSource ) const noexcept
{
	return static_cast<uint32_t>( eSource );
}

SIRConsoleResult SIRConsoleSystem::findEntry( SIRStringAtom name, uint32_t& nSlot ) const noexcept
{
	if ( !m_bInitialized || !name.isValid() ) {
		return m_bInitialized ? SIRConsoleResult::Invalid : SIRConsoleResult::NotReady;
	}
	for ( uint32_t i = 0; i < m_nCVarCapacity; ++i ) {
		if ( m_bActive[i] && m_NameAtoms[i] == name ) {
			nSlot = i;
			return SIRConsoleResult::Ok;
		}
	}
	return SIRConsoleResult::NotFound;
}

SIRConsoleResult SIRConsoleSystem::validateCVar( SIRCVarHandle handle, uint32_t& nSlot ) const noexcept
{
	if ( !m_bInitialized ) {
		return SIRConsoleResult::NotReady;
	}
	if ( handle.nSlot >= m_nCVarCapacity || !m_bActive[handle.nSlot] || m_nKind[handle.nSlot] != 1 || m_nGeneration[handle.nSlot] != handle.nGeneration ) {
		return SIRConsoleResult::StaleHandle;
	}
	nSlot = handle.nSlot;
	return SIRConsoleResult::Ok;
}

SIRConsoleResult SIRConsoleSystem::registerScalar(
	SIRStringAtom name,
	const void *pValue,
	SIRScalarType eType,
	uint32_t nFlags,
	SIRCVarHandle& outHandle
) noexcept
{
	if ( !m_bInitialized || !name.isValid() || pValue == nullptr ) {
		return m_bInitialized ? SIRConsoleResult::Invalid : SIRConsoleResult::NotReady;
	}
	uint32_t nExisting = 0;
	if ( findEntry( name, nExisting ) == SIRConsoleResult::Ok ) {
		return SIRConsoleResult::ConsoleBusy;
	}
	uint32_t nSlot = UINT32_MAX;
	for ( uint32_t i = 0; i < m_nCVarCapacity; ++i ) {
		if ( !m_bActive[i] ) {
			nSlot = i;
			break;
		}
	}
	if ( nSlot == UINT32_MAX ) {
		return SIRConsoleResult::Capacity;
	}
	m_bActive[nSlot] = true;
	m_nKind[nSlot] = 1;
	m_nGeneration[nSlot] = m_nGeneration[nSlot] == 0 ? 1 : m_nGeneration[nSlot];
	m_NameAtoms[nSlot] = name;
	m_nFlags[nSlot] = nFlags;
	m_nScalarType[nSlot] = static_cast<uint8_t>( eType );
	if ( eType == SIRScalarType::I64 || eType == SIRScalarType::U64 || eType == SIRScalarType::F64 ) {
		memcpy( &m_WideValues[nSlot], pValue, eType == SIRScalarType::F64 ? sizeof( double ) : sizeof( uint64_t ) );
		m_DefaultWideValues[nSlot] = m_WideValues[nSlot];
	} else {
		memcpy(
			&m_NarrowValues[nSlot],
			pValue,
			eType == SIRScalarType::F32		   ? sizeof( float )
				: eType == SIRScalarType::Bool ? sizeof( bool )
											   : sizeof( uint32_t )
		);
		m_DefaultNarrowValues[nSlot] = m_NarrowValues[nSlot];
	}
	outHandle = { nSlot, m_nGeneration[nSlot] };
	return SIRConsoleResult::Ok;
}

SIRConsoleResult SIRConsoleSystem::getScalar( SIRCVarHandle handle, SIRScalarType eType, void *pValue ) const noexcept
{
	if ( pValue == nullptr ) {
		return SIRConsoleResult::Invalid;
	}
	uint32_t nSlot = 0;
	const SIRConsoleResult eResult = validateCVar( handle, nSlot );
	if ( eResult != SIRConsoleResult::Ok ) {
		return eResult;
	}
	if ( m_nScalarType[nSlot] != static_cast<uint8_t>( eType ) ) {
		return SIRConsoleResult::TypeMismatch;
	}
	if ( eType == SIRScalarType::I64 || eType == SIRScalarType::U64 || eType == SIRScalarType::F64 ) {
		memcpy( pValue, &m_WideValues[nSlot], eType == SIRScalarType::F64 ? sizeof( double ) : sizeof( uint64_t ) );
	} else {
		memcpy(
			pValue,
			&m_NarrowValues[nSlot],
			eType == SIRScalarType::F32		   ? sizeof( float )
				: eType == SIRScalarType::Bool ? sizeof( bool )
											   : sizeof( uint32_t )
		);
	}
	return SIRConsoleResult::Ok;
}

SIRConsoleResult SIRConsoleSystem::stageValue(
	uint32_t nSlot,
	const void *pValue,
	SIRScalarType eType,
	SIRCVarSource eSource,
	uint32_t nIssuerId,
	bool bRemove
) noexcept
{
	if ( ( m_nFlags[nSlot] & SIR_CVAR_FLAG_READ_ONLY ) != 0 || ( ( m_nFlags[nSlot] & SIR_CVAR_FLAG_DEVELOPMENT ) != 0 && nIssuerId == 0 ) ||
		 ( ( m_nFlags[nSlot] & SIR_CVAR_FLAG_CHEAT ) != 0 && nIssuerId == 0 ) ) {
		return SIRConsoleResult::AccessDenied;
	}
	if ( static_cast<uint8_t>( eSource ) > static_cast<uint8_t>( SIRCVarSource::CvarServerAuthority ) ) {
		return SIRConsoleResult::Invalid;
	}
	if ( m_bStartupSealed && ( m_nFlags[nSlot] & SIR_CVAR_FLAG_INIT_ONLY ) != 0 ) {
		return SIRConsoleResult::AccessDenied;
	}
	uint32_t nOverride = findOverride( nSlot, eSource, nIssuerId );
	if ( bRemove ) {
		if ( nOverride != UINT32_MAX ) {
			m_bOverrideActive[nOverride] = false;
		}
	} else {
		if ( nOverride == UINT32_MAX ) {
			nOverride = findFreeOverride();
			if ( nOverride == UINT32_MAX ) {
				return SIRConsoleResult::Capacity;
			}
		}
		m_nOverrideSlots[nOverride] = nSlot;
		m_nOverrideIssuers[nOverride] = nIssuerId;
		m_nOverrideSources[nOverride] = static_cast<uint8_t>( eSource );
		storeOverride( nOverride, pValue, eType );
	}
	if ( ( m_nFlags[nSlot] & SIR_CVAR_FLAG_LATCHED ) == 0 ) {
		applyPending( nSlot );
	}
	++m_nRevision;
	return SIRConsoleResult::Ok;
}

uint32_t SIRConsoleSystem::findOverride( const uint32_t nSlot, const SIRCVarSource eSource, const uint32_t nIssuerId ) const noexcept
{
	for ( uint32_t i = 0; i < m_nOverrideCapacity; ++i ) {
		if ( m_bOverrideActive[i] && m_nOverrideSlots[i] == nSlot && m_nOverrideIssuers[i] == nIssuerId &&
			 m_nOverrideSources[i] == static_cast<uint8_t>( eSource ) ) {
			return i;
		}
	}
	return UINT32_MAX;
}

uint32_t SIRConsoleSystem::findFreeOverride( void ) const noexcept
{
	for ( uint32_t i = 0; i < m_nOverrideCapacity; ++i ) {
		if ( !m_bOverrideActive[i] ) {
			return i;
		}
	}
	return UINT32_MAX;
}

void SIRConsoleSystem::storeOverride( const uint32_t nOverride, const void *pValue, const SIRScalarType eType ) noexcept
{
	m_bOverrideActive[nOverride] = true;
	m_nOverrideTypes[nOverride] = static_cast<uint8_t>( eType );
	m_OverrideWide[nOverride] = 0;
	m_OverrideNarrow[nOverride] = 0;
	if ( eType == SIRScalarType::I64 || eType == SIRScalarType::U64 || eType == SIRScalarType::F64 ) {
		memcpy( &m_OverrideWide[nOverride], pValue, eType == SIRScalarType::F64 ? sizeof( double ) : sizeof( uint64_t ) );
	} else {
		memcpy(
			&m_OverrideNarrow[nOverride],
			pValue,
			eType == SIRScalarType::F32		   ? sizeof( float )
				: eType == SIRScalarType::Bool ? sizeof( bool )
											   : sizeof( uint32_t )
		);
	}
}

void SIRConsoleSystem::applyPending( uint32_t nSlot ) noexcept
{
	uint32_t nWinner = UINT32_MAX;
	for ( uint32_t i = 0; i < m_nOverrideCapacity; ++i ) {
		if ( !m_bOverrideActive[i] || m_nOverrideSlots[i] != nSlot || m_nOverrideTypes[i] != m_nScalarType[nSlot] ) {
			continue;
		}
		if ( nWinner == UINT32_MAX ||
			 sourcePriority( static_cast<SIRCVarSource>( m_nOverrideSources[i] ) ) >=
				 sourcePriority( static_cast<SIRCVarSource>( m_nOverrideSources[nWinner] ) ) ) {
			nWinner = i;
		}
	}
	const bool bWide = m_nScalarType[nSlot] == static_cast<uint8_t>( SIRScalarType::I64 ) ||
		m_nScalarType[nSlot] == static_cast<uint8_t>( SIRScalarType::U64 ) || m_nScalarType[nSlot] == static_cast<uint8_t>( SIRScalarType::F64 );
	if ( nWinner == UINT32_MAX ) {
		if ( bWide ) {
			m_WideValues[nSlot] = m_DefaultWideValues[nSlot];
		} else {
			m_NarrowValues[nSlot] = m_DefaultNarrowValues[nSlot];
		}
		return;
	}
	if ( m_nOverrideTypes[nWinner] == static_cast<uint8_t>( SIRScalarType::I64 ) || m_nOverrideTypes[nWinner] == static_cast<uint8_t>( SIRScalarType::U64 ) ||
		 m_nOverrideTypes[nWinner] == static_cast<uint8_t>( SIRScalarType::F64 ) ) {
		m_WideValues[nSlot] = m_OverrideWide[nWinner];
	} else {
		m_NarrowValues[nSlot] = m_OverrideNarrow[nWinner];
	}
}

SIRConsoleResult SIRConsoleSystem::setScalar(
	SIRCVarHandle handle,
	const void *pValue,
	SIRScalarType eType,
	SIRCVarSource eSource,
	uint32_t nIssuerId
) noexcept
{
	if ( pValue == nullptr ) {
		return SIRConsoleResult::Invalid;
	}
	uint32_t nSlot = 0;
	const SIRConsoleResult eResult = validateCVar( handle, nSlot );
	if ( eResult != SIRConsoleResult::Ok ) {
		return eResult;
	}
	if ( m_nScalarType[nSlot] != static_cast<uint8_t>( eType ) ) {
		return SIRConsoleResult::TypeMismatch;
	}
	return stageValue( nSlot, pValue, eType, eSource, nIssuerId, false );
}

SIRConsoleResult SIRConsoleSystem::getStringCVar( SIRCVarHandle handle, SIRStringView& outValue ) const noexcept
{
	uint32_t nSlot = 0;
	const SIRConsoleResult eResult = validateCVar( handle, nSlot );
	if ( eResult != SIRConsoleResult::Ok ) {
		return eResult;
	}
	if ( m_nScalarType[nSlot] != 7 ) {
		return SIRConsoleResult::TypeMismatch;
	}
	outValue = { m_StringValues[nSlot], static_cast<uint32_t>( strlen( m_StringValues[nSlot] ) ) };
	return SIRConsoleResult::Ok;
}

SIRConsoleResult SIRConsoleSystem::registerStringCVar( SIRStringAtom name, SIRStringView initialValue, uint32_t nFlags, SIRCVarHandle& outHandle ) noexcept
{
	if ( !m_bInitialized || !name.isValid() || initialValue.getData() == nullptr || initialValue.getSize() >= 256 ) {
		return m_bInitialized ? SIRConsoleResult::Invalid : SIRConsoleResult::NotReady;
	}
	uint32_t nExisting = 0;
	if ( findEntry( name, nExisting ) == SIRConsoleResult::Ok ) {
		return SIRConsoleResult::ConsoleBusy;
	}
	uint32_t nSlot = UINT32_MAX;
	for ( uint32_t i = 0; i < m_nCVarCapacity; ++i ) {
		if ( !m_bActive[i] ) {
			nSlot = i;
			break;
		}
	}
	if ( nSlot == UINT32_MAX ) {
		return SIRConsoleResult::Capacity;
	}
	m_bActive[nSlot] = true;
	m_nKind[nSlot] = 1;
	m_nGeneration[nSlot] = m_nGeneration[nSlot] == 0 ? 1 : m_nGeneration[nSlot];
	m_NameAtoms[nSlot] = name;
	m_nFlags[nSlot] = nFlags;
	m_nScalarType[nSlot] = 7;
	memcpy( m_StringValues[nSlot], initialValue.getData(), initialValue.getSize() );
	m_StringValues[nSlot][initialValue.getSize()] = '\0';
	outHandle = { nSlot, m_nGeneration[nSlot] };
	return SIRConsoleResult::Ok;
}

SIRConsoleResult SIRConsoleSystem::setStringCVar( SIRCVarHandle handle, SIRStringView value, SIRCVarSource eSource, uint32_t nIssuerId ) noexcept
{
	uint32_t nSlot = 0;
	const SIRConsoleResult eResult = validateCVar( handle, nSlot );
	if ( eResult != SIRConsoleResult::Ok || value.getData() == nullptr || value.getSize() >= 256 ) {
		return eResult == SIRConsoleResult::Ok ? SIRConsoleResult::Invalid : eResult;
	}
	if ( static_cast<uint8_t>( eSource ) > static_cast<uint8_t>( SIRCVarSource::CvarServerAuthority ) ) {
		return SIRConsoleResult::Invalid;
	}
	if ( m_nScalarType[nSlot] != 7 ) {
		return SIRConsoleResult::TypeMismatch;
	}
	if ( ( m_nFlags[nSlot] & SIR_CVAR_FLAG_READ_ONLY ) != 0 || ( ( m_nFlags[nSlot] & SIR_CVAR_FLAG_DEVELOPMENT ) != 0 && nIssuerId == 0 ) ||
		 ( ( m_nFlags[nSlot] & SIR_CVAR_FLAG_CHEAT ) != 0 && nIssuerId == 0 ) ) {
		return SIRConsoleResult::AccessDenied;
	}
	if ( m_bStartupSealed && ( m_nFlags[nSlot] & SIR_CVAR_FLAG_INIT_ONLY ) != 0 ) {
		return SIRConsoleResult::AccessDenied;
	}
	memcpy( m_StringValues[nSlot], value.getData(), value.getSize() );
	m_StringValues[nSlot][value.getSize()] = '\0';
	static_cast<void>( eSource );
	++m_nRevision;
	return SIRConsoleResult::Ok;
}

SIRConsoleResult SIRConsoleSystem::unregisterCVar( SIRCVarHandle handle ) noexcept
{
	uint32_t nSlot = 0;
	const SIRConsoleResult eResult = validateCVar( handle, nSlot );
	if ( eResult != SIRConsoleResult::Ok ) {
		return eResult;
	}
	clearOverrides( nSlot );
	m_bActive[nSlot] = false;
	++m_nGeneration[nSlot];
	return SIRConsoleResult::Ok;
}

SIRConsoleResult SIRConsoleSystem::unregisterModule( uint32_t nModuleId ) noexcept
{
	if ( nModuleId == 0 ) {
		return SIRConsoleResult::Invalid;
	}
	for ( uint32_t i = 0; i < m_nCVarCapacity; ++i ) {
		if ( m_bActive[i] && m_nOwners[i] == nModuleId ) {
			clearOverrides( i );
			m_bActive[i] = false;
			++m_nGeneration[i];
		}
	}
	return SIRConsoleResult::Ok;
}

void SIRConsoleSystem::clearOverrides( const uint32_t nSlot ) noexcept
{
	for ( uint32_t i = 0; i < m_nOverrideCapacity; ++i ) {
		if ( m_bOverrideActive[i] && m_nOverrideSlots[i] == nSlot ) {
			m_bOverrideActive[i] = false;
		}
	}
}

SIRConsoleResult SIRConsoleSystem::registerCommandBinding( SIRStringAtom name, void *pOwner, CommandInvoker pInvoker, SIRCommandHandle& outHandle ) noexcept
{
	if ( !m_bInitialized || !name.isValid() || pInvoker == nullptr || pOwner == nullptr ) {
		return SIRConsoleResult::Invalid;
	}
	uint32_t nExisting = 0;
	if ( findEntry( name, nExisting ) == SIRConsoleResult::Ok ) {
		return SIRConsoleResult::ConsoleBusy;
	}
	uint32_t nSlot = UINT32_MAX;
	for ( uint32_t i = 0; i < m_nCVarCapacity; ++i ) {
		if ( !m_bActive[i] ) {
			nSlot = i;
			break;
		}
	}
	if ( nSlot == UINT32_MAX ) {
		return SIRConsoleResult::Capacity;
	}
	m_bActive[nSlot] = true;
	m_nKind[nSlot] = 2;
	m_nGeneration[nSlot] = m_nGeneration[nSlot] == 0 ? 1 : m_nGeneration[nSlot];
	m_NameAtoms[nSlot] = name;
	m_pOwners[nSlot] = pOwner;
	m_pCommandInvokers[nSlot] = pInvoker;
	outHandle = { nSlot, m_nGeneration[nSlot] };
	return SIRConsoleResult::Ok;
}

SIRConsoleResult SIRConsoleSystem::parseAndSet( SIRStringAtom name, SIRStringView value, SIRCVarSource eSource, uint32_t nIssuerId ) noexcept
{
	uint32_t nSlot = 0;
	const SIRConsoleResult eFind = findEntry( name, nSlot );
	if ( eFind != SIRConsoleResult::Ok || m_nKind[nSlot] != 1 ) {
		return eFind == SIRConsoleResult::Ok ? SIRConsoleResult::TypeMismatch : eFind;
	}
	char szValue[256]{};
	if ( value.getData() == nullptr || value.getSize() >= sizeof( szValue ) ) {
		return SIRConsoleResult::Invalid;
	}
	memcpy( szValue, value.getData(), value.getSize() );
	szValue[value.getSize()] = '\0';
	const SIRScalarType eType = static_cast<SIRScalarType>( m_nScalarType[nSlot] );
	if ( eType == SIRScalarType::U32 || eType == SIRScalarType::Bool ) {
		const uint32_t nValue = static_cast<uint32_t>( strtoul( szValue, nullptr, 0 ) );
		return setScalar( { nSlot, m_nGeneration[nSlot] }, &nValue, eType, eSource, nIssuerId );
	}
	if ( eType == SIRScalarType::I32 ) {
		const int32_t nValue = static_cast<int32_t>( strtol( szValue, nullptr, 0 ) );
		return setScalar( { nSlot, m_nGeneration[nSlot] }, &nValue, eType, eSource, nIssuerId );
	}
	if ( eType == SIRScalarType::F32 ) {
		const float fValue = strtof( szValue, nullptr );
		return setScalar( { nSlot, m_nGeneration[nSlot] }, &fValue, eType, eSource, nIssuerId );
	}
	if ( eType == SIRScalarType::I64 ) {
		const int64_t nValue = strtoll( szValue, nullptr, 0 );
		return setScalar( { nSlot, m_nGeneration[nSlot] }, &nValue, eType, eSource, nIssuerId );
	}
	if ( eType == SIRScalarType::U64 ) {
		const uint64_t nValue = strtoull( szValue, nullptr, 0 );
		return setScalar( { nSlot, m_nGeneration[nSlot] }, &nValue, eType, eSource, nIssuerId );
	}
	if ( eType == SIRScalarType::F64 ) {
		const double fValue = strtod( szValue, nullptr );
		return setScalar( { nSlot, m_nGeneration[nSlot] }, &fValue, eType, eSource, nIssuerId );
	}
	return setStringCVar( { nSlot, m_nGeneration[nSlot] }, value, eSource, nIssuerId );
}

SIRConsoleResult SIRConsoleSystem::executeCommand( SIRStringView text ) noexcept
{
	if ( !m_bInitialized || text.getData() == nullptr || text.getSize() == 0 || text.getSize() > m_nCommandBytes ) {
		return m_bInitialized ? SIRConsoleResult::Invalid : SIRConsoleResult::NotReady;
	}
	SIRStringView tokens[32]{};
	uint32_t nTokenCount = 0;
	uint32_t i = 0;
	while ( i < text.getSize() ) {
		while ( i < text.getSize() && text.getData()[i] == ' ' ) {
			++i;
		}
		if ( i == text.getSize() ) {
			break;
		}
		if ( nTokenCount == 32 ) {
			return SIRConsoleResult::Capacity;
		}
		const uint32_t nStart = i;
		while ( i < text.getSize() && text.getData()[i] != ' ' ) {
			++i;
		}
		tokens[nTokenCount++] = { text.getData() + nStart, i - nStart };
	}
	if ( nTokenCount == 0 ) {
		return SIRConsoleResult::Invalid;
	}
	char szName[256]{};
	memcpy( szName, tokens[0].getData(), tokens[0].getSize() );
	szName[tokens[0].getSize()] = '\0';
	const SIRStringAtom name = m_Config.pPool->find( szName, tokens[0].getSize() );
	if ( tokens[0].getSize() == 3 && memcmp( szName, "set", 3 ) == 0 ) {
		if ( nTokenCount < 3 ) {
			return SIRConsoleResult::Invalid;
		}
		memcpy( szName, tokens[1].getData(), tokens[1].getSize() );
		szName[tokens[1].getSize()] = '\0';
		return parseAndSet( m_Config.pPool->find( szName, tokens[1].getSize() ), tokens[2], SIRCVarSource::CvarSessionConsole, 1 );
	}
	uint32_t nSlot = 0;
	const SIRConsoleResult eFind = findEntry( name, nSlot );
	if ( eFind != SIRConsoleResult::Ok ) {
		return eFind;
	}
	if ( m_nKind[nSlot] == 2 ) {
		return m_pCommandInvokers[nSlot]( m_pOwners[nSlot], SIRSpan<const SIRStringView>( tokens + 1, nTokenCount - 1 ) );
	}
	if ( nTokenCount == 1 ) {
		return SIRConsoleResult::Ok;
	}
	return parseAndSet( name, tokens[1], SIRCVarSource::CvarSessionConsole, 1 );
}

SIRConsoleResult SIRConsoleSystem::submitCommand( SIRStringView text ) noexcept
{
	if ( !m_bInitialized || m_bStopping || text.getData() == nullptr || text.getSize() == 0 || text.getSize() > m_nCommandBytes ) {
		return SIRConsoleResult::NotReady;
	}
	const uint32_t nWrite = m_nCommandWrite.fetch_add( 1, std::memory_order_acq_rel );
	const uint32_t nRead = m_nCommandRead.load( std::memory_order_acquire );
	if ( nWrite - nRead >= m_nCommandCapacity ) {
		m_nCommandWrite.fetch_sub( 1, std::memory_order_release );
		return SIRConsoleResult::QueueFull;
	}
	memcpy( m_CommandText[nWrite % m_nCommandCapacity], text.getData(), text.getSize() );
	m_CommandText[nWrite % m_nCommandCapacity][text.getSize()] = '\0';
	m_nCommandLengths[nWrite % m_nCommandCapacity] = text.getSize();
	return SIRConsoleResult::Ok;
}

SIRConsoleResult SIRConsoleSystem::pumpCommands( uint32_t nBudget ) noexcept
{
	uint32_t nCount = 0;
	while ( nCount < nBudget ) {
		const uint32_t nRead = m_nCommandRead.load( std::memory_order_relaxed );
		if ( nRead == m_nCommandWrite.load( std::memory_order_acquire ) ) {
			break;
		}
		static_cast<void>( executeCommand( { m_CommandText[nRead % m_nCommandCapacity], m_nCommandLengths[nRead % m_nCommandCapacity] } ) );
		m_nCommandRead.store( nRead + 1, std::memory_order_release );
		++nCount;
	}
	return SIRConsoleResult::Ok;
}
