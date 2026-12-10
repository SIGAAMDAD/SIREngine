/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/
#include <Core/Platform/Shared/System/SIRPlatformTime.h>
#include <Core/Platform/Windows/Input/SIRNativeInputDriverDirectInput.h>
#include <Core/Platform/Windows/Window/SIRNativeEventPublisherWin32.h>
#include <string.h>

static uint64_t sirDirectInputTimestamp( void ) noexcept
{
	const uint64_t nTime = SIRPlatformTime::getMonotonicNanoseconds();
	return nTime != 0 ? nTime : static_cast<uint64_t>( GetTickCount() ) * 1000000ULL;
}

static bool sirDirectInputHasXInputMarker( const wchar_t *szPath ) noexcept
{
	if ( szPath == nullptr ) {
		return false;
	}
	for ( uint32_t iChar = 0; iChar + 2 < MAX_PATH && szPath[iChar] != L'\0'; ++iChar ) {
		const wchar_t cFirst = szPath[iChar];
		const wchar_t cSecond = szPath[iChar + 1];
		if ( cSecond == L'\0' ) {
			break;
		}
		const wchar_t cThird = szPath[iChar + 2];
		if ( ( cFirst == L'I' || cFirst == L'i' ) && ( cSecond == L'G' || cSecond == L'g' ) && cThird == L'_' ) {
			return true;
		}
	}
	return false;
}

SIRNativeInputDriverDirectInput::SIRNativeInputDriverDirectInput( SIRNativeEventPublisherWin32& rPublisher ) noexcept
	: SIRNativeInputDriver( rPublisher.eventQueue() ),
	  m_Publisher( rPublisher )
{
}

SIRNativeInputDriverDirectInput::~SIRNativeInputDriverDirectInput() noexcept
{
	shutdown();
}

SIRNativeInputBackend SIRNativeInputDriverDirectInput::getBackend( void ) const noexcept
{
	return SIRNativeInputBackend::DirectInput;
}

bool SIRNativeInputDriverDirectInput::isKeyPressed( SIRKeycode eKey ) const noexcept
{
	static_cast<void>( eKey );
	return false;
}

bool SIRNativeInputDriverDirectInput::isMouseButtonPressed( SIRMouseButton eButton ) const noexcept
{
	static_cast<void>( eButton );
	return false;
}

bool SIRNativeInputDriverDirectInput::configureStorage( SIRLinearAllocator& rArena, uint32_t nDevices ) noexcept
{
	if ( m_pDirectInput || !m_Devices.empty() ) {
		return false;
	}
	m_Devices = rArena.allocCommittedArray<SIRDirectInputSlot>( nDevices );
	return !m_Devices.empty();
}

bool SIRNativeInputDriverDirectInput::initialize( HWND hWindow ) noexcept
{
	if ( hWindow == nullptr || m_pDirectInput != nullptr || m_Devices.empty() ) {
		return false;
	}

	LPDIRECTINPUT8W pInterface = nullptr;
	const HRESULT eResult =
		DirectInput8Create( GetModuleHandleW( nullptr ), DIRECTINPUT_VERSION, IID_IDirectInput8W, reinterpret_cast<void **>( &pInterface ), nullptr );
	if ( FAILED( eResult ) || pInterface == nullptr ) {
		return false;
	}

	m_hWindow = hWindow;
	m_pDirectInput = pInterface;
	m_bFocused = GetFocus() == hWindow;
	m_bHasScanned = false;
	static_cast<void>( rescanDevices() );
	return true;
}

bool SIRNativeInputDriverDirectInput::isAvailable( void ) const noexcept
{
	return m_pDirectInput != nullptr;
}

void SIRNativeInputDriverDirectInput::stopEffect( SIRDirectInputSlot& rSlot ) noexcept
{
	if ( rSlot.pEffect != nullptr ) {
		static_cast<void>( rSlot.pEffect->Stop() );
		rSlot.pEffect->Release();
		rSlot.pEffect = nullptr;
	}
}

void SIRNativeInputDriverDirectInput::releaseDevice( SIRDirectInputSlot& rSlot ) noexcept
{
	stopEffect( rSlot );
	if ( rSlot.pDevice != nullptr ) {
		static_cast<void>( rSlot.pDevice->Unacquire() );
		rSlot.pDevice->Release();
	}
	rSlot = SIRDirectInputSlot{};
}

void SIRNativeInputDriverDirectInput::shutdown( void ) noexcept
{
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		SIRDirectInputSlot& rSlot = m_Devices[iDevice];
		if ( rSlot.pDevice != nullptr ) {
			rSlot.bRemoving = true;
			static_cast<void>( removeDevice( rSlot ) );
			releaseDevice( rSlot );
		}
	}
	if ( m_pDirectInput != nullptr ) {
		m_pDirectInput->Release();
		m_pDirectInput = nullptr;
	}
	m_hWindow = nullptr;
	m_bFocused = false;
	m_bHasScanned = false;
}

void SIRNativeInputDriverDirectInput::setExcludeXInputDevices( bool bExclude ) noexcept
{
	// Selection may change only between sessions; existing device identities stay stable.
	if ( m_pDirectInput == nullptr ) {
		m_bExcludeXInputDevices = bExclude;
	}
}

bool SIRNativeInputDriverDirectInput::shouldExclude( LPDIRECTINPUTDEVICE8W pDevice ) const noexcept
{
	if ( !m_bExcludeXInputDevices ) {
		return false;
	}

	DIPROPGUIDANDPATH path{};
	path.diph.dwSize = sizeof( path );
	path.diph.dwHeaderSize = sizeof( path.diph );
	path.diph.dwHow = DIPH_DEVICE;
	path.diph.dwObj = 0;
	if ( FAILED( pDevice->GetProperty( DIPROP_GUIDANDPATH, &path.diph ) ) ) {
		return false;
	}
	return sirDirectInputHasXInputMarker( path.wszPath );
}

BOOL CALLBACK SIRNativeInputDriverDirectInput::enumerateObjectCallback( const DIDEVICEOBJECTINSTANCEW *pObject, VOID *pContext ) noexcept
{
	if ( pObject == nullptr || pContext == nullptr ) {
		return DIENUM_CONTINUE;
	}

	SIRDirectInputSlot& rSlot = *static_cast<SIRDirectInputSlot *>( pContext );
	const int32_t iAxis = SIRDirectInputDecoder::axisFromOffset( pObject->dwOfs );
	if ( iAxis < 0 ) {
		return DIENUM_CONTINUE;
	}

	rSlot.nAxisMask |= static_cast<uint8_t>( 1U << iAxis );
	if ( ( pObject->dwType & DIDFT_FFACTUATOR ) != 0 && !rSlot.bHasActuator ) {
		// DIJOFS_X is zero, so the flag is authoritative rather than the offset.
		rSlot.nActuatorOffset = pObject->dwOfs;
		rSlot.bHasActuator = true;
	}

	DIPROPRANGE range{};
	range.diph.dwSize = sizeof( range );
	range.diph.dwHeaderSize = sizeof( range.diph );
	range.diph.dwHow = DIPH_BYID;
	range.diph.dwObj = pObject->dwType;
	range.lMin = -32767;
	range.lMax = 32767;
	if ( SUCCEEDED( rSlot.pDevice->SetProperty( DIPROP_RANGE, &range.diph ) ) ) {
		rSlot.ranges[iAxis] = { -32767, 32767 };
		return DIENUM_CONTINUE;
	}

	if ( SUCCEEDED( rSlot.pDevice->GetProperty( DIPROP_RANGE, &range.diph ) ) ) {
		rSlot.ranges[iAxis] = { range.lMin, range.lMax };
	}
	return DIENUM_CONTINUE;
}

void SIRNativeInputDriverDirectInput::describeObjects( SIRDirectInputSlot& rSlot ) noexcept
{
	for ( uint32_t iAxis = 0; iAxis < SIRDirectInputDecoder::AXIS_COUNT; ++iAxis ) {
		rSlot.ranges[iAxis] = SIRDirectInputAxisRange{};
	}
	static_cast<void>( rSlot.pDevice->EnumObjects( &SIRNativeInputDriverDirectInput::enumerateObjectCallback, &rSlot, DIDFT_AXIS ) );
}

bool SIRNativeInputDriverDirectInput::registerDevice( const DIDEVICEINSTANCEW& rInstance ) noexcept
{
	uint32_t iFree = m_Devices.size();
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		SIRDirectInputSlot& rSlot = m_Devices[iDevice];
		if ( rSlot.pDevice != nullptr && memcmp( &rSlot.guidInstance, &rInstance.guidInstance, sizeof( GUID ) ) == 0 ) {
			rSlot.bSeen = true;
			return true;
		}
		if ( rSlot.pDevice == nullptr && iFree == m_Devices.size() ) {
			iFree = iDevice;
		}
	}
	if ( iFree == m_Devices.size() ) {
		return false;
	}

	LPDIRECTINPUTDEVICE8W pDevice = nullptr;
	if ( FAILED( m_pDirectInput->CreateDevice( rInstance.guidInstance, &pDevice, nullptr ) ) || pDevice == nullptr ) {
		return false;
	}
	if ( shouldExclude( pDevice ) ) {
		pDevice->Release();
		return true;
	}
	if ( FAILED( pDevice->SetDataFormat( &c_dfDIJoystick2 ) ) ) {
		pDevice->Release();
		return false;
	}

	DIDEVCAPS caps{};
	caps.dwSize = sizeof( caps );
	if ( FAILED( pDevice->GetCapabilities( &caps ) ) ) {
		pDevice->Release();
		return false;
	}

	const bool bForceCapable = ( caps.dwFlags & DIDC_FORCEFEEDBACK ) != 0;
	const DWORD nCoop = bForceCapable ? DISCL_EXCLUSIVE | DISCL_FOREGROUND : DISCL_NONEXCLUSIVE | DISCL_FOREGROUND;
	bool bExclusive = bForceCapable && SUCCEEDED( pDevice->SetCooperativeLevel( m_hWindow, nCoop ) );
	if ( !bExclusive && FAILED( pDevice->SetCooperativeLevel( m_hWindow, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND ) ) ) {
		pDevice->Release();
		return false;
	}

	SIRDirectInputSlot& rSlot = m_Devices[iFree];
	rSlot = SIRDirectInputSlot{};
	rSlot.guidInstance = rInstance.guidInstance;
	rSlot.pDevice = pDevice;
	rSlot.nButtonCount = static_cast<uint8_t>( caps.dwButtons > 128 ? 128 : caps.dwButtons );
	rSlot.nHatCount = static_cast<uint8_t>( caps.dwPOVs > 4 ? 4 : caps.dwPOVs );
	rSlot.bForceFeedback = bExclusive;
	rSlot.bSeen = true;
	rSlot.nDeviceId = allocateDeviceId( iFree );
	if ( rSlot.nDeviceId == 0 ) {
		releaseDevice( rSlot );
		return false;
	}
	describeObjects( rSlot );

	DIPROPDWORD buffer{};
	buffer.diph.dwSize = sizeof( buffer );
	buffer.diph.dwHeaderSize = sizeof( buffer.diph );
	buffer.diph.dwHow = DIPH_DEVICE;
	buffer.dwData = 128;
	rSlot.bBuffered = SUCCEEDED( pDevice->SetProperty( DIPROP_BUFFERSIZE, &buffer.diph ) );
	if ( m_bFocused ) {
		static_cast<void>( pDevice->Acquire() );
	}
	return true;
}

BOOL CALLBACK SIRNativeInputDriverDirectInput::enumerateDeviceCallback( const DIDEVICEINSTANCEW *pInstance, VOID *pContext ) noexcept
{
	if ( pInstance == nullptr || pContext == nullptr ) {
		return DIENUM_CONTINUE;
	}
	SIRNativeInputDriverDirectInput *pDriver = static_cast<SIRNativeInputDriverDirectInput *>( pContext );
	static_cast<void>( pDriver->registerDevice( *pInstance ) );
	return DIENUM_CONTINUE;
}

bool SIRNativeInputDriverDirectInput::rescanDevices( void ) noexcept
{
	if ( m_pDirectInput == nullptr || !m_bEnabled ) {
		return false;
	}
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		m_Devices[iDevice].bSeen = false;
	}

	const HRESULT eResult =
		m_pDirectInput->EnumDevices( DI8DEVCLASS_GAMECTRL, &SIRNativeInputDriverDirectInput::enumerateDeviceCallback, this, DIEDFL_ATTACHEDONLY );
	if ( FAILED( eResult ) ) {
		return false;
	}
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		SIRDirectInputSlot& rSlot = m_Devices[iDevice];
		if ( rSlot.pDevice != nullptr && !rSlot.bSeen ) {
			rSlot.bRemoving = true;
		}
	}
	m_bHasScanned = true;
	m_nLastScanTick = GetTickCount();
	return true;
}

uint32_t SIRNativeInputDriverDirectInput::allocateDeviceId( uint32_t iSlot ) noexcept
{
	static_cast<void>( iSlot );
	return m_nGeneration < 0x04000000U ? 0x44000000U | m_nGeneration++ : 0;
}

bool SIRNativeInputDriverDirectInput::publishControls( SIRDirectInputSlot& rSlot, const SIRWin32JoystickState& rDesired ) noexcept
{
	const SIRWin32JoystickLimits limits{ rSlot.nButtonCount, rSlot.nAxisMask, rSlot.nHatCount };
	const SIRWin32ReconcileContext context{ &m_Publisher, rSlot.nDeviceId, sirDirectInputTimestamp() };
	return SIRWin32InputStateReconciler::reconcileJoystick( rDesired, rSlot.published, limits, context );
}

bool SIRNativeInputDriverDirectInput::publishBufferedItem( SIRDirectInputSlot& rSlot, const DIDEVICEOBJECTDATA& rItem ) noexcept
{
	SIRWin32JoystickState desired = rSlot.published;
	if ( rItem.dwOfs >= DIJOFS_BUTTON( 0 ) && rItem.dwOfs <= DIJOFS_BUTTON( 127 ) ) {
		const uint32_t iButton = rItem.dwOfs - DIJOFS_BUTTON( 0 );
		if ( iButton < rSlot.nButtonCount ) {
			desired.szButtons[iButton] = ( rItem.dwData & 0x80U ) != 0 ? 1U : 0U;
		}
	} else if ( rItem.dwOfs >= DIJOFS_POV( 0 ) && rItem.dwOfs <= DIJOFS_POV( 3 ) ) {
		const uint32_t iHat = ( rItem.dwOfs - DIJOFS_POV( 0 ) ) / sizeof( DWORD );
		if ( iHat < rSlot.nHatCount ) {
			desired.eHats[iHat] = SIRDirectInputDecoder::decodeHat( rItem.dwData );
		}
	} else {
		const int32_t iAxis = SIRDirectInputDecoder::axisFromOffset( rItem.dwOfs );
		if ( iAxis >= 0 && ( rSlot.nAxisMask & ( 1U << iAxis ) ) != 0 ) {
			desired.szAxes[iAxis] = SIRDirectInputDecoder::normalizeAxis( static_cast<int32_t>( rItem.dwData ), rSlot.ranges[iAxis] );
		}
	}
	return publishControls( rSlot, desired );
}

bool SIRNativeInputDriverDirectInput::pollBufferedData( SIRDirectInputSlot& rSlot ) noexcept
{
	if ( !rSlot.bBuffered ) {
		return true;
	}
	for ( uint32_t iBatch = 0; iBatch < MAX_BATCHES_PER_PUMP; ++iBatch ) {
		if ( rSlot.iPending == rSlot.nPending ) {
			DWORD nItems = BUFFERED_BATCH;
			const HRESULT eResult = rSlot.pDevice->GetDeviceData( sizeof( DIDEVICEOBJECTDATA ), rSlot.pending, &nItems, 0 );
			if ( eResult == DIERR_NOTBUFFERED ) {
				rSlot.bBuffered = false;
				return true;
			}
			if ( eResult == DIERR_INPUTLOST || eResult == DIERR_NOTACQUIRED ) {
				static_cast<void>( rSlot.pDevice->Acquire() );
				return false;
			}
			if ( eResult == DIERR_UNPLUGGED ) {
				rSlot.bRemoving = true;
				return false;
			}
			if ( FAILED( eResult ) ) {
				rSlot.bBuffered = false;
				return true; // Unsupported or broken buffering: use immediate state.
			}
			if ( nItems == 0 ) {
				return true;
			}
			rSlot.iPending = 0;
			rSlot.nPending = nItems > BUFFERED_BATCH ? BUFFERED_BATCH : nItems;
		}

		while ( rSlot.iPending < rSlot.nPending ) {
			if ( !publishBufferedItem( rSlot, rSlot.pending[rSlot.iPending] ) ) {
				return false;
			}
			++rSlot.iPending;
		}
	}
	// A bounded pump keeps the caller responsive and retains native ordering.
	// The immediate snapshot runs only after buffered records are exhausted.
	return false;
}

bool SIRNativeInputDriverDirectInput::removeDevice( SIRDirectInputSlot& rSlot ) noexcept
{
	if ( rSlot.pDevice == nullptr ) {
		return true;
	}
	if ( rSlot.bPublished ) {
		const SIRWin32JoystickState neutral{};
		if ( !publishControls( rSlot, neutral ) ) {
			return false;
		}
		if ( m_Publisher.emitJoystickDevice( SIREventType::JoystickRemoved, rSlot.nDeviceId, sirDirectInputTimestamp() ) != SIRWindowResult::Ok ) {
			return false;
		}
	}
	releaseDevice( rSlot );
	return true;
}

void SIRNativeInputDriverDirectInput::pollDevice( SIRDirectInputSlot& rSlot ) noexcept
{
	if ( rSlot.bRemoving ) {
		static_cast<void>( removeDevice( rSlot ) );
		return;
	}
	if ( !rSlot.bPublished ) {
		if ( m_Publisher.emitJoystickDevice( SIREventType::JoystickAdded, rSlot.nDeviceId, sirDirectInputTimestamp() ) != SIRWindowResult::Ok ) {
			return;
		}
		rSlot.bPublished = true;
	}
	if ( !m_bFocused ) {
		const SIRWin32JoystickState neutral{};
		static_cast<void>( publishControls( rSlot, neutral ) );
		return;
	}

	const HRESULT ePoll = rSlot.pDevice->Poll();
	if ( ePoll == DIERR_UNPLUGGED ) {
		rSlot.bRemoving = true;
		static_cast<void>( removeDevice( rSlot ) );
		return;
	}

	if ( !pollBufferedData( rSlot ) ) {
		return;
	}

	DIJOYSTATE2 state{};
	HRESULT eState = rSlot.pDevice->GetDeviceState( sizeof( state ), &state );
	if ( eState == DIERR_NOTACQUIRED || eState == DIERR_INPUTLOST ) {
		if ( SUCCEEDED( rSlot.pDevice->Acquire() ) ) {
			eState = rSlot.pDevice->GetDeviceState( sizeof( state ), &state );
		}
	}
	if ( eState == DIERR_UNPLUGGED ) {
		rSlot.bRemoving = true;
		static_cast<void>( removeDevice( rSlot ) );
		return;
	}
	if ( FAILED( eState ) ) {
		return;
	}

	const SIRDirectInputDecodedState native = SIRDirectInputDecoder::decode( state, rSlot.ranges );
	const SIRWin32JoystickState desired = SIRDirectInputDecoder::toCanonical( native );
	static_cast<void>( publishControls( rSlot, desired ) );
}

void SIRNativeInputDriverDirectInput::pumpEvents( void ) noexcept
{
	if ( m_pDirectInput == nullptr ) {
		return;
	}
	static_cast<void>( m_Publisher.flushPendingEvents() );
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		if ( m_Devices[iDevice].pDevice != nullptr ) {
			pollDevice( m_Devices[iDevice] );
		}
	}
	const DWORD nNow = GetTickCount();
	if ( m_bEnabled && ( !m_bHasScanned || nNow - m_nLastScanTick >= RESCAN_INTERVAL_MS ) ) {
		static_cast<void>( rescanDevices() );
	}
}

void SIRNativeInputDriverDirectInput::onFocusGained( void ) noexcept
{
	m_bFocused = true;
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		if ( m_Devices[iDevice].pDevice != nullptr && !m_Devices[iDevice].bRemoving ) {
			static_cast<void>( m_Devices[iDevice].pDevice->Acquire() );
		}
	}
}

void SIRNativeInputDriverDirectInput::onFocusLost( void ) noexcept
{
	m_bFocused = false;
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		SIRDirectInputSlot& rSlot = m_Devices[iDevice];
		if ( rSlot.pDevice != nullptr ) {
			rSlot.nPending = 0;
			rSlot.iPending = 0;
			stopEffect( rSlot );
			static_cast<void>( rSlot.pDevice->Unacquire() );
			if ( rSlot.bPublished ) {
				const SIRWin32JoystickState neutral{};
				static_cast<void>( publishControls( rSlot, neutral ) );
			}
		}
	}
}

void SIRNativeInputDriverDirectInput::setEnabled( bool bEnabled ) noexcept
{
	if ( m_bEnabled == bEnabled ) {
		return;
	}
	m_bEnabled = bEnabled;
	if ( !bEnabled ) {
		for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
			if ( m_Devices[iDevice].pDevice != nullptr ) {
				m_Devices[iDevice].bRemoving = true;
				stopEffect( m_Devices[iDevice] );
			}
		}
	} else {
		m_bHasScanned = false;
	}
}

uint32_t SIRNativeInputDriverDirectInput::connectedDeviceCount( void ) const noexcept
{
	uint32_t nCount = 0;
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		if ( m_Devices[iDevice].bPublished && !m_Devices[iDevice].bRemoving ) {
			++nCount;
		}
	}
	return nCount;
}

uint32_t SIRNativeInputDriverDirectInput::getConnectedDeviceId( uint32_t iDevice ) const noexcept
{
	for ( uint32_t iSlot = 0; iSlot < m_Devices.size(); ++iSlot ) {
		if ( m_Devices[iSlot].bPublished && !m_Devices[iSlot].bRemoving ) {
			if ( iDevice == 0 ) {
				return m_Devices[iSlot].nDeviceId;
			}
			--iDevice;
		}
	}
	return 0;
}

SIRNativeInputDriverDirectInput::SIRDirectInputSlot *SIRNativeInputDriverDirectInput::findDevice( uint32_t nDeviceId ) noexcept
{
	for ( uint32_t iSlot = 0; iSlot < m_Devices.size(); ++iSlot ) {
		SIRDirectInputSlot& rSlot = m_Devices[iSlot];
		if ( rSlot.bPublished && !rSlot.bRemoving && rSlot.nDeviceId == nDeviceId ) {
			return &rSlot;
		}
	}
	return nullptr;
}

const SIRNativeInputDriverDirectInput::SIRDirectInputSlot *SIRNativeInputDriverDirectInput::findDevice( uint32_t nDeviceId ) const noexcept
{
	for ( uint32_t iSlot = 0; iSlot < m_Devices.size(); ++iSlot ) {
		const SIRDirectInputSlot& rSlot = m_Devices[iSlot];
		if ( rSlot.bPublished && !rSlot.bRemoving && rSlot.nDeviceId == nDeviceId ) {
			return &rSlot;
		}
	}
	return nullptr;
}

bool SIRNativeInputDriverDirectInput::supportsForceFeedback( uint32_t nDeviceId ) const noexcept
{
	const SIRDirectInputSlot *pSlot = findDevice( nDeviceId );
	return pSlot != nullptr && pSlot->bForceFeedback && pSlot->bHasActuator;
}

bool SIRNativeInputDriverDirectInput::setConstantForce( uint32_t nDeviceId, int32_t nMagnitude, uint32_t nDurationMs ) noexcept
{
	if ( !m_bEnabled || !m_bFocused || nDurationMs == 0 ) {
		return false;
	}
	SIRDirectInputSlot *pSlot = findDevice( nDeviceId );
	if ( pSlot == nullptr || !pSlot->bForceFeedback || !pSlot->bHasActuator ) {
		return false;
	}

	stopEffect( *pSlot );
	DICONSTANTFORCE force{};
	force.lMagnitude = nMagnitude > 10000 ? 10000 : ( nMagnitude < -10000 ? -10000 : nMagnitude );
	DWORD nAxis = pSlot->nActuatorOffset;
	LONG nDirection = 0;
	DIEFFECT effect{};
	effect.dwSize = sizeof( effect );
	effect.dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
	const uint64_t nDuration = static_cast<uint64_t>( nDurationMs ) * 1000ULL;
	effect.dwDuration = nDuration >= 0xFFFFFFFFULL ? 0xFFFFFFFEU : static_cast<DWORD>( nDuration );
	effect.dwGain = DI_FFNOMINALMAX;
	effect.dwTriggerButton = DIEB_NOTRIGGER;
	effect.cAxes = 1;
	effect.rgdwAxes = &nAxis;
	effect.rglDirection = &nDirection;
	effect.cbTypeSpecificParams = sizeof( force );
	effect.lpvTypeSpecificParams = &force;

	LPDIRECTINPUTEFFECT pEffect = nullptr;
	if ( FAILED( pSlot->pDevice->CreateEffect( GUID_ConstantForce, &effect, &pEffect, nullptr ) ) || pEffect == nullptr ) {
		return false;
	}
	if ( FAILED( pEffect->Start( 1, 0 ) ) ) {
		pEffect->Release();
		return false;
	}
	pSlot->pEffect = pEffect;
	return true;
}

bool SIRNativeInputDriverDirectInput::stopForceFeedback( uint32_t nDeviceId ) noexcept
{
	SIRDirectInputSlot *pSlot = findDevice( nDeviceId );
	if ( pSlot == nullptr || pSlot->pEffect == nullptr ) {
		return false;
	}
	stopEffect( *pSlot );
	return true;
}
