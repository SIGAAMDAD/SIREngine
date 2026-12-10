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

#include <Core/Platform/Windows/Input/SIRWindowsGameInputBackend.h>

#include <GameInput.h>

static_assert( GAMEINPUT_API_VERSION == 1, "SIREngine GameInput backend targets the pinned native v1 SDK" );
static_assert( GameInput::v1::GameInputGamepadA == 0x00000004, "GameInput buttons changed" );
static_assert( GameInput::v1::GameInputGamepadDPadRight == 0x00000200, "GameInput D-pad changed" );

SIRWindowsGameInputBackend::SIRWindowsGameInputBackend( void ) noexcept
	: m_pLibrary( nullptr ),
	  m_pInput( nullptr ),
	  m_pCursor( nullptr ),
	  m_nDeviceCallback( 0 ),
	  m_Devices{},
	  m_Pending{},
	  m_bOverflow( false )
{
	for ( uint32_t i = 0; i < m_Pending.size(); ++i ) {
		m_Pending[i].store( nullptr, std::memory_order_relaxed );
	}
}

SIRInputBackendId SIRWindowsGameInputBackend::id( void ) const noexcept
{
	return SIRInputBackendId::SIR_INPUT_WIN_GAMEINPUT;
}

bool SIRWindowsGameInputBackend::configureStorage( SIRLinearAllocator& rArena, uint32_t nDevices, uint32_t nPending ) noexcept
{
	if ( m_pInput || !m_Devices.empty() || nDevices == 0 || nPending == 0 ) {
		return false;
	}
	const uint64_t nMark = rArena.getMark();
	SIRSpan<SIRGameInputNativeDevice> devices = rArena.allocCommittedArray<SIRGameInputNativeDevice>( nDevices );
	SIRSpan<std::atomic<void *>> pending = rArena.allocCommittedArray<std::atomic<void *>>( nPending );
	if ( devices.empty() || pending.empty() ) {
		rArena.rewind( nMark );
		return false;
	}
	for ( std::atomic<void *>& rPending : pending ) {
		rPending.store( nullptr, std::memory_order_relaxed );
	}
	m_Devices = devices;
	m_Pending = pending;
	return true;
}

bool SIRWindowsGameInputBackend::initialized( void ) const noexcept
{
	return m_pInput != nullptr;
}

void CALLBACK SIRWindowsGameInputBackend::onDeviceChanged(
	GameInput::v1::GameInputCallbackToken nToken,
	void *pContext,
	GameInput::v1::IGameInputDevice *pDevice,
	uint64_t nTimestamp,
	GameInput::v1::GameInputDeviceStatus eCurrent,
	GameInput::v1::GameInputDeviceStatus ePrevious
) noexcept
{
	static_cast<void>( nToken );
	static_cast<void>( nTimestamp );
	static_cast<void>( eCurrent );
	static_cast<void>( ePrevious );
	SIRWindowsGameInputBackend *pBackend = static_cast<SIRWindowsGameInputBackend *>( pContext );
	if ( pBackend != nullptr && pDevice != nullptr ) {
		pBackend->enqueueDevice( pDevice );
	}
}

void SIRWindowsGameInputBackend::enqueueDevice( void *pDevice ) noexcept
{
	GameInput::v1::IGameInputDevice *pNative = static_cast<GameInput::v1::IGameInputDevice *>( pDevice );
	pNative->AddRef();
	for ( uint32_t i = 0; i < m_Pending.size(); ++i ) {
		void *pExpected = nullptr;
		if ( m_Pending[i].compare_exchange_strong( pExpected, pNative, std::memory_order_release, std::memory_order_relaxed ) ) {
			return;
		}
	}
	pNative->Release();
	m_bOverflow.store( true, std::memory_order_release );
}

bool SIRWindowsGameInputBackend::initialize( void ) noexcept
{
	if ( m_pInput != nullptr || m_pLibrary != nullptr || m_Devices.empty() || m_Pending.empty() ) {
		return false;
	}
	HMODULE hDLL = LoadLibraryExW( L"GameInput.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32 );
	if ( hDLL == nullptr ) {
		return false;
	}
	typedef HRESULT( WINAPI * sirGameInputCreateFn_t )( IUnknown ** );
	const sirGameInputCreateFn_t pCreate = static_cast<sirGameInputCreateFn_t>( GetProcAddress( hDLL, "GameInputCreate" ) );
	IUnknown *pLegacy = nullptr;
	GameInput::v1::IGameInput *pInput = nullptr;
	if ( pCreate == nullptr || FAILED( pCreate( &pLegacy ) ) || pLegacy == nullptr ||
		 FAILED( pLegacy->QueryInterface( GameInput::v1::IID_IGameInput, ( void ** )&pInput ) ) ) {
		if ( pLegacy != nullptr ) {
			pLegacy->Release();
		}
		FreeLibrary( hDLL );
		return false;
	}
	pLegacy->Release();
	m_pLibrary = hDLL;
	m_pInput = pInput;
	const HRESULT nStatus = pInput->RegisterDeviceCallback(
		nullptr,
		GameInput::v1::GameInputKindGamepad,
		GameInput::v1::GameInputDeviceConnected,
		GameInput::v1::GameInputBlockingEnumeration,
		this,
		&onDeviceChanged,
		static_cast<GameInput::v1::GameInputCallbackToken *>( &m_nDeviceCallback )
	);
	if ( FAILED( nStatus ) ) {
		pInput->Release();
		m_pInput = nullptr;
		FreeLibrary( hDLL );
		m_pLibrary = nullptr;
		return false;
	}
	return true;
}

int32_t SIRWindowsGameInputBackend::findDevice( const void *pDevice ) const noexcept
{
	for ( uint32_t i = 0; i < m_Devices.size(); ++i ) {
		if ( m_Devices[i].pDevice == pDevice ) {
			return static_cast<int32_t>( i );
		}
	}
	return -1;
}

bool SIRWindowsGameInputBackend::addDevice( SIRInputService& service, void *pDevice ) noexcept
{
	if ( findDevice( pDevice ) >= 0 ) {
		return true;
	}
	for ( uint32_t i = 0; i < m_Devices.size(); ++i ) {
		if ( m_Devices[i].pDevice == nullptr ) {
			SIRInputDeviceId id{};
			const uint64_t nNative = static_cast<uint64_t>( reinterpret_cast<uintptr_t>( pDevice ) );
			if ( !service.connect( { 0, nNative, SIRInputBackendId::SIR_INPUT_WIN_GAMEINPUT, SIRInputDeviceClass::SIR_INPUT_CONTROLLER }, &id ) ) {
				return false;
			}
			static_cast<GameInput::v1::IGameInputDevice *>( pDevice )->AddRef();
			m_Devices[i].pDevice = pDevice;
			m_Devices[i].id = id;
			m_Devices[i].decoded = {};
			return true;
		}
	}
	return false;
}

void SIRWindowsGameInputBackend::dropDevice( SIRInputService& service, uint32_t iSlot ) noexcept
{
	if ( m_Devices[iSlot].pDevice == nullptr ) {
		return;
	}
	static_cast<void>( service.disconnect( id(), m_Devices[iSlot].id ) );
	static_cast<GameInput::v1::IGameInputDevice *>( m_Devices[iSlot].pDevice )->Release();
	m_Devices[iSlot] = {};
}

void SIRWindowsGameInputBackend::consumeDeviceChanges( SIRInputService& service ) noexcept
{
	for ( uint32_t i = 0; i < m_Pending.size(); ++i ) {
		GameInput::v1::IGameInputDevice *pDevice =
			static_cast<GameInput::v1::IGameInputDevice *>( m_Pending[i].exchange( nullptr, std::memory_order_acquire ) );
		if ( pDevice == nullptr ) {
			continue;
		}
		const bool bConnected = ( pDevice->GetDeviceStatus() & GameInput::v1::GameInputDeviceConnected ) != 0;
		const int32_t iSlot = findDevice( pDevice );
		if ( bConnected && iSlot < 0 ) {
			static_cast<void>( addDevice( service, pDevice ) );
		} else if ( !bConnected && iSlot >= 0 ) {
			dropDevice( service, static_cast<uint32_t>( iSlot ) );
		}
		pDevice->Release();
	}
}

bool SIRWindowsGameInputBackend::processReading( SIRInputService& service, void *pReading ) noexcept
{
	GameInput::v1::IGameInputReading *pNative = static_cast<GameInput::v1::IGameInputReading *>( pReading );
	GameInput::v1::IGameInputDevice *pDevice = nullptr;
	pNative->GetDevice( &pDevice );
	if ( pDevice == nullptr ) {
		return true;
	}
	if ( ( pDevice->GetDeviceStatus() & GameInput::v1::GameInputDeviceConnected ) == 0 ) {
		pDevice->Release();
		return true;
	}
	if ( !addDevice( service, pDevice ) ) {
		pDevice->Release();
		return false;
	}
	const int32_t iSlot = findDevice( pDevice );
	pDevice->Release();
	if ( iSlot < 0 ) {
		return false;
	}
	GameInput::v1::GameInputGamepadState nativeState{};
	if ( !pNative->GetGamepadState( &nativeState ) ) {
		return true;
	}
	const SIRGameInputRawGamepad raw = { static_cast<uint32_t>( nativeState.buttons ),
		nativeState.leftThumbstickX,
		nativeState.leftThumbstickY,
		nativeState.rightThumbstickX,
		nativeState.rightThumbstickY,
		nativeState.leftTrigger,
		nativeState.rightTrigger };
	SIRGameInputDecodedGamepad next{};
	SIRInputControlChange changes[SIRWindowsGameInputCodec::MAX_CHANGES];
	memset( changes, 0, sizeof( changes ) );
	uint32_t nCount = 0;
	if ( !SIRWindowsGameInputCodec::decode( raw, m_Devices[iSlot].decoded, &next, changes, SIRWindowsGameInputCodec::MAX_CHANGES, &nCount ) ) {
		return false;
	}
	if ( nCount != 0 ) {
		const uint64_t nSourceNs = SIRWindowsGameInputCodec::timestampNanoseconds( pNative->GetTimestamp() );
		if ( !service.emitControls( id(), m_Devices[iSlot].id, changes, nCount, nSourceNs, SIRInputClockSource::SIR_INPUT_CLOCK_GAMEINPUT ) ) {
			return false;
		}
	}
	m_Devices[iSlot].decoded = next;
	return true;
}

void SIRWindowsGameInputBackend::invalidateHistory( SIRInputService& service ) noexcept
{
	if ( m_pCursor != nullptr ) {
		static_cast<GameInput::v1::IGameInputReading *>( m_pCursor )->Release();
		m_pCursor = nullptr;
	}
	for ( uint32_t i = 0; i < m_Devices.size(); ++i ) {
		if ( m_Devices[i].pDevice != nullptr ) {
			m_Devices[i].decoded.bValid = false;
			static_cast<void>( service.loseState( id(), m_Devices[i].id ) );
		}
	}
}

void SIRWindowsGameInputBackend::refreshEnumeration( void ) noexcept
{
	GameInput::v1::IGameInput *pInput = static_cast<GameInput::v1::IGameInput *>( m_pInput );
	if ( pInput == nullptr ) {
		return;
	}
	if ( m_nDeviceCallback != 0 ) {
		pInput->UnregisterCallback( m_nDeviceCallback );
		m_nDeviceCallback = 0;
	}
	static_cast<void>( pInput->RegisterDeviceCallback(
		nullptr,
		GameInput::v1::GameInputKindGamepad,
		GameInput::v1::GameInputDeviceConnected,
		GameInput::v1::GameInputBlockingEnumeration,
		this,
		&onDeviceChanged,
		reinterpret_cast<GameInput::v1::GameInputCallbackToken *>( &m_nDeviceCallback )
	) );
}

void SIRWindowsGameInputBackend::sample( SIRInputService& service ) noexcept
{
	GameInput::v1::IGameInput *pInput = static_cast<GameInput::v1::IGameInput *>( m_pInput );
	if ( pInput == nullptr ) {
		return;
	}
	if ( m_bOverflow.exchange( false, std::memory_order_acq_rel ) ) {
		refreshEnumeration();
	}
	consumeDeviceChanges( service );
	for ( uint32_t i = 0; i < m_Devices.size(); ++i ) {
		GameInput::v1::IGameInputDevice *pDevice = static_cast<GameInput::v1::IGameInputDevice *>( m_Devices[i].pDevice );
		if ( pDevice != nullptr && ( pDevice->GetDeviceStatus() & GameInput::v1::GameInputDeviceConnected ) == 0 ) {
			dropDevice( service, i );
		}
	}
	for ( uint32_t i = 0; i < HISTORY_BUDGET; ++i ) {
		GameInput::v1::IGameInputReading *pReading = nullptr;
		const HRESULT nStatus = m_pCursor == nullptr
									? pInput->GetCurrentReading( GameInput::v1::GameInputKindGamepad, nullptr, &pReading )
									: pInput->GetNextReading(
										  static_cast<GameInput::v1::IGameInputReading *>( m_pCursor ), GameInput::v1::GameInputKindGamepad, nullptr, &pReading
									  );
		if ( nStatus == GameInput::v1::GAMEINPUT_E_REFERENCE_READING_TOO_OLD ) {
			invalidateHistory( service );
			continue;
		}
		if ( FAILED( nStatus ) || pReading == nullptr ) {
			break;
		}
		if ( !processReading( service, pReading ) ) {
			pReading->Release();
			break;
		}
		if ( m_pCursor != nullptr ) {
			static_cast<GameInput::v1::IGameInputReading *>( m_pCursor )->Release();
		}
		m_pCursor = pReading;
	}
}

void SIRWindowsGameInputBackend::resynchronize( SIRInputService& service ) noexcept
{
	invalidateHistory( service );
	if ( m_pInput != nullptr ) {
		m_bOverflow.store( true, std::memory_order_release );
	}
}

bool SIRWindowsGameInputBackend::vibrate( SIRInputDeviceId id, uint16_t nLeft, uint16_t nRight ) noexcept
{
	for ( uint32_t i = 0; i < m_Devices.size(); ++i ) {
		SIRGameInputNativeDevice& device = m_Devices[i];
		if ( device.pDevice != nullptr && device.id.nSlot == id.nSlot && device.id.nGeneration == id.nGeneration ) {
			device.nMotorLeft = nLeft;
			device.nMotorRight = nRight;
			const GameInput::v1::GameInputRumbleParams rumble = { static_cast<float>( nLeft ) / 65535.0f,
				static_cast<float>( nRight ) / 65535.0f,
				static_cast<float>( device.nTriggerLeft ) / 65535.0f,
				static_cast<float>( device.nTriggerRight ) / 65535.0f };
			static_cast<GameInput::v1::IGameInputDevice *>( device.pDevice )->SetRumbleState( &rumble );
			return true;
		}
	}
	return false;
}

bool SIRWindowsGameInputBackend::vibrateTriggers( SIRInputDeviceId id, uint16_t nLeft, uint16_t nRight ) noexcept
{
	for ( uint32_t i = 0; i < m_Devices.size(); ++i ) {
		SIRGameInputNativeDevice& device = m_Devices[i];
		if ( device.pDevice != nullptr && device.id.nSlot == id.nSlot && device.id.nGeneration == id.nGeneration ) {
			device.nTriggerLeft = nLeft;
			device.nTriggerRight = nRight;
			const GameInput::v1::GameInputRumbleParams rumble = { static_cast<float>( device.nMotorLeft ) / 65535.0f,
				static_cast<float>( device.nMotorRight ) / 65535.0f,
				static_cast<float>( nLeft ) / 65535.0f,
				static_cast<float>( nRight ) / 65535.0f };
			static_cast<GameInput::v1::IGameInputDevice *>( device.pDevice )->SetRumbleState( &rumble );
			return true;
		}
	}
	return false;
}

uint32_t SIRWindowsGameInputBackend::hapticCapabilities( SIRInputDeviceId hDevice ) const noexcept
{
	for ( uint32_t i = 0; i < m_Devices.size(); ++i ) {
		const SIRGameInputNativeDevice& device = m_Devices[i];
		if ( device.pDevice == nullptr || device.id.nSlot != hDevice.nSlot || device.id.nGeneration != hDevice.nGeneration ) {
			continue;
		}
		const GameInput::v1::GameInputDeviceInfo *pInfo = nullptr;
		const HRESULT nResult = static_cast<GameInput::v1::IGameInputDevice *>( device.pDevice )->GetDeviceInfo( &pInfo );
		if ( FAILED( nResult ) || pInfo == nullptr ) {
			return SIRInputHapticCapability::SIR_INPUT_HAPTIC_CAP_NONE;
		}
		const uint32_t nMotors = static_cast<uint32_t>( pInfo->supportedRumbleMotors );
		uint32_t nCaps = SIRInputHapticCapability::SIR_INPUT_HAPTIC_CAP_NONE;
		if ( ( nMotors & ( GameInput::v1::GameInputRumbleLowFrequency | GameInput::v1::GameInputRumbleHighFrequency ) ) != 0 ) {
			nCaps |= SIRInputHapticCapability::SIR_INPUT_HAPTIC_CAP_RUMBLE;
		}
		if ( ( nMotors & ( GameInput::v1::GameInputRumbleLeftTrigger | GameInput::v1::GameInputRumbleRightTrigger ) ) != 0 ) {
			nCaps |= SIRInputHapticCapability::SIR_INPUT_HAPTIC_CAP_TRIGGER_RUMBLE;
		}
		return nCaps;
	}
	return SIRInputHapticCapability::SIR_INPUT_HAPTIC_CAP_NONE;
}

void SIRWindowsGameInputBackend::stop( SIRInputService& service ) noexcept
{
	GameInput::v1::IGameInput *pInput = static_cast<GameInput::v1::IGameInput *>( m_pInput );
	if ( pInput != nullptr && m_nDeviceCallback != 0 ) {
		pInput->UnregisterCallback( m_nDeviceCallback );
		m_nDeviceCallback = 0;
	}
	for ( uint32_t i = 0; i < m_Pending.size(); ++i ) {
		GameInput::v1::IGameInputDevice *pDevice =
			static_cast<GameInput::v1::IGameInputDevice *>( m_Pending[i].exchange( nullptr, std::memory_order_acquire ) );
		if ( pDevice != nullptr ) {
			pDevice->Release();
		}
	}
	for ( uint32_t i = 0; i < m_Devices.size(); ++i ) {
		if ( m_Devices[i].pDevice != nullptr ) {
			static_cast<void>( vibrateTriggers( m_Devices[i].id, 0, 0 ) );
			static_cast<void>( vibrate( m_Devices[i].id, 0, 0 ) );
			dropDevice( service, i );
		}
	}
	if ( m_pCursor != nullptr ) {
		static_cast<GameInput::v1::IGameInputReading *>( m_pCursor )->Release();
		m_pCursor = nullptr;
	}
	if ( pInput != nullptr ) {
		pInput->Release();
		m_pInput = nullptr;
	}
	if ( m_pLibrary != nullptr ) {
		FreeLibrary( static_cast<HMODULE>( m_pLibrary ) );
		m_pLibrary = nullptr;
	}
	m_bOverflow.store( false, std::memory_order_relaxed );
}
