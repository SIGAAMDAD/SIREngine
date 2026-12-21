/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til
This Source Code Form is subject to the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/
#include <Core/Platform/Shared/System/SIRPlatformTime.h>
#include <Core/Platform/Windows/Input/SIRNativeInputDriverHID.h>
#include <string.h>

static uint64_t sirHIDTimestamp( void ) noexcept
{
	const uint64_t nTime = SIRPlatformTime::getMonotonicNanoseconds();
	return nTime != 0 ? nTime : static_cast<uint64_t>( GetTickCount() ) * 1000000ULL;
}

SIRNativeInputDriverHID::SIRNativeInputDriverHID( SIRNativeEventPublisherWin32& rPublisher ) noexcept
	: SIRNativeInputDriver( rPublisher.eventQueue() ),
	  m_Publisher( rPublisher )
{
}

uint32_t SIRNativeInputDriverHID::descriptorSlotBytes( const SIRStorageConfig& rConfig ) noexcept
{
	const uint64_t nButton = ( uint64_t( rConfig.nPreparsedBytes ) + alignof( HIDP_BUTTON_CAPS ) - 1 ) & ~( uint64_t( alignof( HIDP_BUTTON_CAPS ) ) - 1 );
	const uint64_t nValue = ( nButton + uint64_t( rConfig.nButtonCaps ) * sizeof( HIDP_BUTTON_CAPS ) + alignof( HIDP_VALUE_CAPS ) - 1 ) &
							~( uint64_t( alignof( HIDP_VALUE_CAPS ) ) - 1 );
	const uint64_t nBytes = nValue + uint64_t( rConfig.nValueCaps ) * sizeof( HIDP_VALUE_CAPS );
	return nBytes <= UINT32_MAX ? static_cast<uint32_t>( nBytes ) : 0;
}

bool SIRNativeInputDriverHID::configureStorage( SIRLinearAllocator& rArena, SIRPoolAllocator& rDescriptors, const SIRStorageConfig& rConfig ) noexcept
{
	if ( m_bInitialized || !m_Devices.empty() || rConfig.nDevices == 0 || rConfig.nPreparsedBytes == 0 || rConfig.nPathCharacters == 0 ) {
		return false;
	}
	if ( rConfig.nButtonCaps > UINT16_MAX || rConfig.nValueCaps > UINT16_MAX ) {
		return false;
	}
	const uint32_t nBytes = descriptorSlotBytes( rConfig );
	if ( nBytes == 0 || !rDescriptors.supportsStorage( nBytes, alignof( max_align_t ) ) || rDescriptors.getCapacitySlots() < rConfig.nDevices ) {
		return false;
	}
	if ( rDescriptors.getFreshSlots() != 0 || rDescriptors.getLiveSlots() != 0 || !rDescriptors.precommitSlots( rConfig.nDevices ) ) {
		return false;
	}
	const uint64_t nMark = rArena.getMark();
	SIRSpan<SIRHIDSlot> devices = rArena.allocCommittedArray<SIRHIDSlot>( rConfig.nDevices );
	SIRSpan<wchar_t> path = rArena.allocCommittedArray<wchar_t>( rConfig.nPathCharacters );
	if ( devices.empty() || path.empty() ) {
		rArena.rewind( nMark );
		return false;
	}
	m_Devices = devices;
	m_PathScratch = path;
	m_pDescriptors = &rDescriptors;
	m_Storage = rConfig;
	m_nButtonOffset = ( rConfig.nPreparsedBytes + alignof( HIDP_BUTTON_CAPS ) - 1 ) & ~( alignof( HIDP_BUTTON_CAPS ) - 1 );
	m_nValueOffset =
		( m_nButtonOffset + rConfig.nButtonCaps * sizeof( HIDP_BUTTON_CAPS ) + alignof( HIDP_VALUE_CAPS ) - 1 ) & ~( alignof( HIDP_VALUE_CAPS ) - 1 );
	return true;
}

SIRNativeInputDriverHID::~SIRNativeInputDriverHID() noexcept
{
	shutdown();
}

SIRNativeInputBackend SIRNativeInputDriverHID::getBackend( void ) const noexcept
{
	return SIRNativeInputBackend::Win32; // Shared backend enum is outside this archive.
}

bool SIRNativeInputDriverHID::isKeyPressed( SIRKeycode eKey ) const noexcept
{
	static_cast<void>( eKey );
	return false;
}

bool SIRNativeInputDriverHID::isMouseButtonPressed( SIRMouseButton eButton ) const noexcept
{
	static_cast<void>( eButton );
	return false;
}

uint32_t SIRNativeInputDriverHID::allocateDeviceId( uint32_t iDevice ) noexcept
{
	static_cast<void>( iDevice );
	return m_nNextGeneration < 0x00800000U ? 0x68000000U | m_nNextGeneration++ : 0;
}

void SIRNativeInputDriverHID::initialize( void ) noexcept
{
	m_bInitialized = !m_Devices.empty();
}

bool SIRNativeInputDriverHID::isEnabled( void ) const noexcept
{
	return m_bEnabled;
}

void SIRNativeInputDriverHID::setEnabled( bool bEnabled ) noexcept
{
	if ( m_bEnabled == bEnabled ) {
		return;
	}
	m_bEnabled = bEnabled;
	if ( !bEnabled ) {
		for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
			SIRHIDSlot& rSlot = m_Devices[iDevice];
			if ( rSlot.pPreparsed != nullptr ) {
				rSlot.bRemoving = true;
			}
		}
		pumpEvents();
	}
}

SIRNativeInputDriverHID::SIRHIDSlot *SIRNativeInputDriverHID::findSlot( HANDLE hDevice ) noexcept
{
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		if ( m_Devices[iDevice].hNative == hDevice && m_Devices[iDevice].pPreparsed != nullptr ) {
			return &m_Devices[iDevice];
		}
	}
	return nullptr;
}

SIRNativeInputDriverHID::SIRHIDSlot *SIRNativeInputDriverHID::findById( uint32_t nDeviceId ) noexcept
{
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		if ( m_Devices[iDevice].nDeviceId == nDeviceId && m_Devices[iDevice].pPreparsed != nullptr ) {
			return &m_Devices[iDevice];
		}
	}
	return nullptr;
}

bool SIRNativeInputDriverHID::initializeCaps( SIRHIDSlot& rSlot ) noexcept
{
	UINT nBytes = 0;
	if ( GetRawInputDeviceInfoW( rSlot.hNative, RIDI_PREPARSEDDATA, nullptr, &nBytes ) != 0 || nBytes == 0 || nBytes > m_Storage.nPreparsedBytes ) {
		return false;
	}
	rSlot.pPreparsed = static_cast<PHIDP_PREPARSED_DATA>( m_pDescriptors->allocCommitted() );
	if ( rSlot.pPreparsed == nullptr ) {
		return false;
	}
	UINT nBufferSize = nBytes;
	const UINT nResult = GetRawInputDeviceInfoW( rSlot.hNative, RIDI_PREPARSEDDATA, rSlot.pPreparsed, &nBufferSize );
	if ( nResult == static_cast<UINT>( -1 ) || nBufferSize > nBytes ) {
		return false;
	}
	rSlot.nPreparsedSize = nBufferSize;
	HIDP_CAPS caps{};
	if ( HidP_GetCaps( rSlot.pPreparsed, &caps ) != HIDP_STATUS_SUCCESS ) {
		return false;
	}
	// Only joystick/gamepad/multi-axis top-level collections are interpreted.
	rSlot.nOutputReportBytes = caps.OutputReportByteLength;
	if ( caps.UsagePage != 0x01 || ( caps.Usage != 0x04 && caps.Usage != 0x05 && caps.Usage != 0x08 ) ) {
		return false;
	}
	if ( caps.NumberInputButtonCaps > m_Storage.nButtonCaps || caps.NumberInputValueCaps > m_Storage.nValueCaps ) {
		return false;
	}
	if ( caps.NumberInputButtonCaps != 0 ) {
		rSlot.nButtonCaps = caps.NumberInputButtonCaps;
		rSlot.pButtonCaps = reinterpret_cast<HIDP_BUTTON_CAPS *>( reinterpret_cast<uint8_t *>( rSlot.pPreparsed ) + m_nButtonOffset );
		if ( rSlot.pButtonCaps == nullptr ) {
			return false;
		}
		if ( HidP_GetButtonCaps( HidP_Input, rSlot.pButtonCaps, &rSlot.nButtonCaps, rSlot.pPreparsed ) != HIDP_STATUS_SUCCESS ) {
			return false;
		}
	}
	if ( caps.NumberInputValueCaps != 0 ) {
		rSlot.nValueCaps = caps.NumberInputValueCaps;
		rSlot.pValueCaps = reinterpret_cast<HIDP_VALUE_CAPS *>( reinterpret_cast<uint8_t *>( rSlot.pPreparsed ) + m_nValueOffset );
		if ( rSlot.pValueCaps == nullptr ) {
			return false;
		}
		if ( HidP_GetValueCaps( HidP_Input, rSlot.pValueCaps, &rSlot.nValueCaps, rSlot.pPreparsed ) != HIDP_STATUS_SUCCESS ) {
			return false;
		}
	}
	return true;
}

void SIRNativeInputDriverHID::releaseSlot( SIRHIDSlot& rSlot ) noexcept
{
	if ( rSlot.pPreparsed != nullptr ) {
		static_cast<void>( m_pDescriptors->free( rSlot.pPreparsed ) );
	}
	rSlot = SIRHIDSlot{};
}

SIRNativeInputDriverHID::SIRHIDSlot *SIRNativeInputDriverHID::acquireSlot( HANDLE hDevice, uint32_t nRawDeviceId ) noexcept
{
	SIRHIDSlot *pExisting = findSlot( hDevice );
	if ( pExisting != nullptr ) {
		return pExisting->bRemoving ? nullptr : pExisting;
	}
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		SIRHIDSlot& rSlot = m_Devices[iDevice];
		if ( rSlot.pPreparsed != nullptr ) {
			continue;
		}
		rSlot.hNative = hDevice;
		rSlot.nRawDeviceId = nRawDeviceId;
		if ( !initializeCaps( rSlot ) ) {
			releaseSlot( rSlot );
			return nullptr;
		}
		rSlot.nDeviceId = allocateDeviceId( iDevice );
		if ( rSlot.nDeviceId == 0 ) {
			releaseSlot( rSlot );
			return nullptr;
		}
		return &rSlot;
	}
	return nullptr;
}

void SIRNativeInputDriverHID::decodeButtons( SIRHIDSlot& rSlot, const uint8_t *pReport, uint32_t nBytes ) noexcept
{
	for ( uint32_t iCap = 0; iCap < rSlot.nButtonCaps; ++iCap ) {
		const HIDP_BUTTON_CAPS& rCap = rSlot.pButtonCaps[iCap];
		if ( rCap.UsagePage != 0x09 ) {
			continue;
		}
		USAGE szUsages[MAX_BUTTONS] = {};
		ULONG nUsages = MAX_BUTTONS;
		const NTSTATUS eStatus = HidP_GetUsages( HidP_Input,
			rCap.UsagePage,
			rCap.LinkCollection,
			szUsages,
			&nUsages,
			rSlot.pPreparsed,
			reinterpret_cast<PCHAR>( const_cast<uint8_t *>( pReport ) ),
			nBytes );
		if ( eStatus != HIDP_STATUS_SUCCESS ) {
			continue; // Another report ID may own this collection.
		}
		const uint16_t nFirst = rCap.IsRange ? rCap.Range.UsageMin : rCap.NotRange.Usage;
		const uint16_t nLast = rCap.IsRange ? rCap.Range.UsageMax : rCap.NotRange.Usage;
		for ( uint32_t iButton = nFirst; iButton <= nLast && iButton <= MAX_BUTTONS; ++iButton ) {
			if ( iButton != 0 ) {
				rSlot.desired.szButtons[iButton - 1] = 0;
			}
		}
		for ( uint32_t iUsage = 0; iUsage < nUsages && iUsage < MAX_BUTTONS; ++iUsage ) {
			const uint16_t nUsage = szUsages[iUsage];
			if ( nUsage >= nFirst && nUsage <= nLast && nUsage != 0 && nUsage <= MAX_BUTTONS ) {
				rSlot.desired.szButtons[nUsage - 1] = 1;
			}
		}
	}
}

void SIRNativeInputDriverHID::processValue( SIRHIDSlot& rSlot, const HIDP_VALUE_CAPS& rCap, uint16_t nUsage, const uint8_t *pReport, uint32_t nBytes ) noexcept
{
	ULONG nValue = 0;
	const NTSTATUS eStatus = HidP_GetUsageValue( HidP_Input,
		rCap.UsagePage,
		rCap.LinkCollection,
		nUsage,
		&nValue,
		rSlot.pPreparsed,
		reinterpret_cast<PCHAR>( const_cast<uint8_t *>( pReport ) ),
		nBytes );
	if ( eStatus != HIDP_STATUS_SUCCESS ) {
		return;
	}
	if ( nUsage == 0x39 ) {
		// Value-cap order is stable across report IDs, unlike link collection IDs.
		const uint32_t iHat = rSlot.nCurrentHatIndex;
		if ( iHat < MAX_HATS ) {
			rSlot.desired.eHats[iHat] = SIRHIDDecoder::decodeHat( nValue, rCap.LogicalMin, rCap.LogicalMax );
		}
		return;
	}
	const int32_t iAxis = SIRHIDDecoder::axisIndex( nUsage );
	if ( iAxis >= 0 && rCap.UsagePage == 0x01 ) {
		rSlot.desired.szAxes[iAxis] = SIRHIDDecoder::normalizeAxis( nValue, rCap.LogicalMin, rCap.LogicalMax, rCap.BitSize );
	}
}

void SIRNativeInputDriverHID::decodeValues( SIRHIDSlot& rSlot, const uint8_t *pReport, uint32_t nBytes ) noexcept
{
	uint8_t nHatIndex = 0;
	for ( uint32_t iCap = 0; iCap < rSlot.nValueCaps; ++iCap ) {
		const HIDP_VALUE_CAPS& rCap = rSlot.pValueCaps[iCap];
		if ( rCap.UsagePage != 0x01 ) {
			continue;
		}
		const uint16_t nFirst = rCap.IsRange ? rCap.Range.UsageMin : rCap.NotRange.Usage;
		const uint16_t nLast = rCap.IsRange ? rCap.Range.UsageMax : rCap.NotRange.Usage;
		for ( uint32_t nUsage = nFirst; nUsage <= nLast && nUsage <= 0x39; ++nUsage ) {
			if ( nUsage >= 0x30 ) {
				rSlot.nCurrentHatIndex = nHatIndex;
				processValue( rSlot, rCap, static_cast<uint16_t>( nUsage ), pReport, nBytes );
				if ( nUsage == 0x39 && nHatIndex < MAX_HATS ) {
					++nHatIndex;
				}
			}
		}
	}
}

bool SIRNativeInputDriverHID::publishChanges( SIRHIDSlot& rSlot ) noexcept
{
	if ( !rSlot.bAdded ) {
		if ( m_Publisher.emitJoystickDevice( SIREventType::JoystickAdded, rSlot.nDeviceId, sirHIDTimestamp() ) != SIRWindowResult::Ok ) {
			return false;
		}
		rSlot.bAdded = true;
	}
	const SIRWin32JoystickLimits limits{ MAX_BUTTONS, 0xFFU, MAX_HATS };
	const SIRWin32ReconcileContext context{ &m_Publisher, rSlot.nDeviceId, sirHIDTimestamp() };
	return SIRWin32InputStateReconciler::reconcileJoystick( rSlot.desired, rSlot.published, limits, context );
}

bool SIRNativeInputDriverHID::publishRemoval( SIRHIDSlot& rSlot ) noexcept
{
	rSlot.desired = SIRHIDState{};
	if ( rSlot.bAdded && !publishChanges( rSlot ) ) {
		return false;
	}
	if ( rSlot.bAdded && m_Publisher.emitJoystickDevice( SIREventType::JoystickRemoved, rSlot.nDeviceId, sirHIDTimestamp() ) != SIRWindowResult::Ok ) {
		return false;
	}
	rSlot.bAdded = false;
	return true;
}

void SIRNativeInputDriverHID::pumpEvents( void ) noexcept
{
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		SIRHIDSlot& rSlot = m_Devices[iDevice];
		if ( rSlot.pPreparsed == nullptr ) {
			continue;
		}
		if ( rSlot.bRemoving ) {
			if ( publishRemoval( rSlot ) ) {
				releaseSlot( rSlot );
			}
			continue;
		}
		static_cast<void>( publishChanges( rSlot ) );
	}
}

void SIRNativeInputDriverHID::onReport( const SIRRawInputReportView& rReport, uint32_t nRawDeviceId ) noexcept
{
	if ( !m_bInitialized || !m_bEnabled || !m_bFocused || rReport.nType != RIM_TYPEHID ) {
		return;
	}
	if ( rReport.hDevice == nullptr || rReport.pHidBytes == nullptr || rReport.nHidReportSize == 0 || rReport.nHidCount == 0 ) {
		return;
	}
	const uint64_t nPayloadBytes = static_cast<uint64_t>( rReport.nHidReportSize ) * rReport.nHidCount;
	if ( nPayloadBytes > 1024ULL * 1024ULL ) {
		return;
	}
	SIRHIDSlot *pSlot = acquireSlot( rReport.hDevice, nRawDeviceId );
	if ( pSlot == nullptr ) {
		return;
	}
	for ( uint32_t iReport = 0; iReport < rReport.nHidCount; ++iReport ) {
		const uint8_t *pReport = rReport.pHidBytes + static_cast<size_t>( iReport ) * rReport.nHidReportSize;
		decodeButtons( *pSlot, pReport, rReport.nHidReportSize );
		decodeValues( *pSlot, pReport, rReport.nHidReportSize );
		if ( !publishChanges( *pSlot ) ) {
			break;
		}
	}
}

void SIRNativeInputDriverHID::onDeviceRemoved( HANDLE hDevice ) noexcept
{
	SIRHIDSlot *pSlot = findSlot( hDevice );
	if ( pSlot == nullptr ) {
		return;
	}
	pSlot->bRemoving = true;
	pumpEvents();
}

void SIRNativeInputDriverHID::onFocusLost( void ) noexcept
{
	m_bFocused = false;
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		SIRHIDSlot& rSlot = m_Devices[iDevice];
		if ( rSlot.pPreparsed != nullptr ) {
			rSlot.desired = SIRHIDState{};
			static_cast<void>( publishChanges( rSlot ) );
		}
	}
}

void SIRNativeInputDriverHID::onFocusGained( void ) noexcept
{
	m_bFocused = true;
}

uint32_t SIRNativeInputDriverHID::connectedDeviceCount( void ) const noexcept
{
	uint32_t nCount = 0;
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		nCount += m_Devices[iDevice].pPreparsed != nullptr && !m_Devices[iDevice].bRemoving ? 1U : 0U;
	}
	return nCount;
}

uint32_t SIRNativeInputDriverHID::getConnectedDeviceId( uint32_t iOrdinal ) const noexcept
{
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		const SIRHIDSlot& rSlot = m_Devices[iDevice];
		if ( rSlot.pPreparsed == nullptr || rSlot.bRemoving ) {
			continue;
		}
		if ( iOrdinal == 0 ) {
			return rSlot.nDeviceId;
		}
		--iOrdinal;
	}
	return 0;
}

bool SIRNativeInputDriverHID::sendOutputReport( uint32_t nDeviceId, const uint8_t *pBytes, uint32_t nBytes ) noexcept
{
	if ( pBytes == nullptr || nBytes == 0 ) {
		return false;
	}
	SIRHIDSlot *pSlot = findById( nDeviceId );
	if ( pSlot == nullptr || pSlot->bRemoving || nBytes != pSlot->nOutputReportBytes ) {
		return false;
	}
	UINT nRequired = 0;
	if ( GetRawInputDeviceInfoW( pSlot->hNative, RIDI_DEVICENAME, nullptr, &nRequired ) != 0 || nRequired == 0 || nRequired >= m_PathScratch.size() ) {
		return false;
	}
	wchar_t *szPath = m_PathScratch.data();
	if ( szPath == nullptr ) {
		return false;
	}
	UINT nCapacity = nRequired;
	const UINT nResult = GetRawInputDeviceInfoW( pSlot->hNative, RIDI_DEVICENAME, szPath, &nCapacity );
	if ( nResult == static_cast<UINT>( -1 ) || nCapacity > nRequired ) {
		return false;
	}
	szPath[nRequired] = L'\0';
	HANDLE hFile = CreateFileW( szPath, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr );
	if ( hFile == INVALID_HANDLE_VALUE ) {
		return false;
	}
	const bool bResult = HidD_SetOutputReport( hFile, const_cast<uint8_t *>( pBytes ), nBytes ) != 0;
	CloseHandle( hFile );
	return bResult;
}

void SIRNativeInputDriverHID::shutdown( void ) noexcept
{
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		SIRHIDSlot& rSlot = m_Devices[iDevice];
		if ( rSlot.pPreparsed != nullptr ) {
			static_cast<void>( publishRemoval( rSlot ) );
			releaseSlot( rSlot );
		}
	}
	m_bInitialized = false;
	m_bFocused = false;
}
