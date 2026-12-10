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
#include <Core/Platform/Windows/Input/SIRNativeInputDriverGameInput.h>
#if SIR_HAS_GAMEINPUT_V1_SDK

static_assert( GAMEINPUT_API_VERSION == 1, "GameInput driver requires pinned v1 API" );

static uint64_t sirGameInputTimestamp( void ) noexcept
{
	const uint64_t nTime = SIRPlatformTime::getMonotonicNanoseconds();
	return nTime != 0 ? nTime : static_cast<uint64_t>( GetTickCount() ) * 1000000ULL;
}

SIRNativeInputDriverGameInput::SIRNativeInputDriverGameInput( SIRNativeEventPublisherWin32& rPublisher ) noexcept
	: SIRNativeInputDriver( rPublisher.eventQueue() ),
	  m_Publisher( rPublisher )
{
}

SIRNativeInputDriverGameInput::~SIRNativeInputDriverGameInput() noexcept
{
	shutdown();
}

SIRNativeInputBackend SIRNativeInputDriverGameInput::getBackend( void ) const noexcept
{
	// The standalone source archive does not include the shared backend enum.
	return SIRNativeInputBackend::Win32;
}

bool SIRNativeInputDriverGameInput::isKeyPressed( SIRKeycode eKey ) const noexcept
{
	static_cast<void>( eKey );
	return false;
}

bool SIRNativeInputDriverGameInput::isMouseButtonPressed( SIRMouseButton eButton ) const noexcept
{
	static_cast<void>( eButton );
	return false;
}

bool SIRNativeInputDriverGameInput::isAvailable( void ) const noexcept
{
	return m_pInput != nullptr;
}

void CALLBACK SIRNativeInputDriverGameInput::onDeviceChanged(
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
	SIRNativeInputDriverGameInput *pDriver = static_cast<SIRNativeInputDriverGameInput *>( pContext );
	if ( pDriver != nullptr && pDevice != nullptr ) {
		pDriver->enqueueDevice( pDevice );
	}
}

void SIRNativeInputDriverGameInput::enqueueDevice( GameInput::v1::IGameInputDevice *pDevice ) noexcept
{
	pDevice->AddRef();
	for ( uint32_t iEntry = 0; iEntry < m_Pending.size(); ++iEntry ) {
		GameInput::v1::IGameInputDevice *pExpected = nullptr;
		if ( m_Pending[iEntry].compare_exchange_strong( pExpected, pDevice, std::memory_order_release, std::memory_order_relaxed ) ) {
			return;
		}
	}
	pDevice->Release();
	m_bOverflow.store( true, std::memory_order_release );
}

bool SIRNativeInputDriverGameInput::configureStorage( SIRLinearAllocator& rArena, uint32_t nDevices, uint32_t nPending ) noexcept
{
	if ( m_pInput || !m_Devices.empty() || nDevices == 0 || nPending == 0 ) {
		return false;
	}
	const uint64_t nMark = rArena.getMark();
	SIRSpan<SIRGameInputSlot> devices = rArena.allocCommittedArray<SIRGameInputSlot>( nDevices );
	SIRSpan<std::atomic<GameInput::v1::IGameInputDevice *>> pending = rArena.allocCommittedArray<std::atomic<GameInput::v1::IGameInputDevice *>>( nPending );
	if ( devices.empty() || pending.empty() ) {
		rArena.rewind( nMark );
		return false;
	}
	for ( std::atomic<GameInput::v1::IGameInputDevice *>& rPending : pending ) {
		rPending.store( nullptr, std::memory_order_relaxed );
	}
	m_Devices = devices;
	m_Pending = pending;
	return true;
}

bool SIRNativeInputDriverGameInput::initialize( void ) noexcept
{
	if ( m_pInput != nullptr ) {
		return true;
	}
	if ( m_Devices.empty() || m_Pending.empty() ) {
		return false;
	}
	m_hLibrary = LoadLibraryExW( L"GameInput.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32 );
	if ( m_hLibrary == nullptr ) {
		return false;
	}
	using GameInputCreateFunction = HRESULT( WINAPI * )( IUnknown ** );
	GameInputCreateFunction pCreate = reinterpret_cast<GameInputCreateFunction>( GetProcAddress( m_hLibrary, "GameInputCreate" ) );
	IUnknown *pLegacy = nullptr;
	if ( pCreate == nullptr || FAILED( pCreate( &pLegacy ) ) || pLegacy == nullptr ) {
		shutdown();
		return false;
	}
	const HRESULT nResult = pLegacy->QueryInterface( GameInput::v1::IID_IGameInput, reinterpret_cast<void **>( &m_pInput ) );
	pLegacy->Release();
	if ( FAILED( nResult ) || m_pInput == nullptr ) {
		shutdown();
		return false;
	}
	refreshEnumeration();
	if ( m_nCallbackToken == 0 ) {
		shutdown();
		return false;
	}
	return true;
}

void SIRNativeInputDriverGameInput::refreshEnumeration( void ) noexcept
{
	if ( m_pInput == nullptr ) {
		return;
	}
	if ( m_nCallbackToken != 0 ) {
		m_pInput->UnregisterCallback( m_nCallbackToken );
		m_nCallbackToken = 0;
	}
	// BlockingEnumeration runs callbacks before registration returns. Callbacks
	// only enqueue retained interfaces and never touch the publisher.
	const HRESULT nResult = m_pInput->RegisterDeviceCallback(
		nullptr,
		GameInput::v1::GameInputKindGamepad,
		GameInput::v1::GameInputDeviceConnected,
		GameInput::v1::GameInputBlockingEnumeration,
		this,
		&SIRNativeInputDriverGameInput::onDeviceChanged,
		&m_nCallbackToken
	);
	if ( FAILED( nResult ) ) {
		m_nCallbackToken = 0;
	}
}

uint32_t SIRNativeInputDriverGameInput::allocateDeviceId( uint32_t iSlot ) noexcept
{
	static_cast<void>( iSlot );
	return m_nNextGeneration < 0x01000000U ? 0x60000000U | m_nNextGeneration++ : 0;
}

SIRNativeInputDriverGameInput::SIRGameInputSlot *SIRNativeInputDriverGameInput::findDevice( const GameInput::v1::IGameInputDevice *pNative ) noexcept
{
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		if ( m_Devices[iDevice].pNative == pNative ) {
			return &m_Devices[iDevice];
		}
	}
	return nullptr;
}

bool SIRNativeInputDriverGameInput::acquireDevice( GameInput::v1::IGameInputDevice *pNative ) noexcept
{
	if ( pNative == nullptr || ( pNative->GetDeviceStatus() & GameInput::v1::GameInputDeviceConnected ) == 0 ) {
		return false;
	}
	if ( findDevice( pNative ) != nullptr ) {
		return true;
	}
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		SIRGameInputSlot& rSlot = m_Devices[iDevice];
		if ( rSlot.pNative != nullptr ) {
			continue;
		}
		pNative->AddRef();
		rSlot.pNative = pNative;
		rSlot.nDeviceId = allocateDeviceId( iDevice );
		if ( rSlot.nDeviceId == 0 ) {
			releaseSlot( rSlot );
			return false;
		}
		const GameInput::v1::GameInputDeviceInfo *pInfo = nullptr;
		if ( SUCCEEDED( pNative->GetDeviceInfo( &pInfo ) ) && pInfo != nullptr ) {
			rSlot.nMotorMask = static_cast<uint32_t>( pInfo->supportedRumbleMotors );
		}
		return true;
	}
	return false;
}

SIRNativeInputDriverGameInput::SIRGameInputSlot *SIRNativeInputDriverGameInput::findDeviceById( uint32_t nDeviceId ) noexcept
{
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		if ( m_Devices[iDevice].pNative != nullptr && m_Devices[iDevice].nDeviceId == nDeviceId ) {
			return &m_Devices[iDevice];
		}
	}
	return nullptr;
}

const SIRNativeInputDriverGameInput::SIRGameInputSlot *SIRNativeInputDriverGameInput::findDeviceById( uint32_t nDeviceId ) const noexcept
{
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		if ( m_Devices[iDevice].pNative != nullptr && m_Devices[iDevice].nDeviceId == nDeviceId ) {
			return &m_Devices[iDevice];
		}
	}
	return nullptr;
}

void SIRNativeInputDriverGameInput::consumeNotifications( void ) noexcept
{
	for ( uint32_t iEntry = 0; iEntry < m_Pending.size(); ++iEntry ) {
		GameInput::v1::IGameInputDevice *pDevice = m_Pending[iEntry].exchange( nullptr, std::memory_order_acquire );
		if ( pDevice == nullptr ) {
			continue;
		}
		const bool bConnected = ( pDevice->GetDeviceStatus() & GameInput::v1::GameInputDeviceConnected ) != 0;
		if ( bConnected ) {
			if ( !acquireDevice( pDevice ) ) {
				m_bOverflow.store( true, std::memory_order_release );
			}
		} else {
			SIRGameInputSlot *pSlot = findDevice( pDevice );
			if ( pSlot != nullptr ) {
				pSlot->bRemoving = true;
			}
		}
		pDevice->Release();
	}
}

bool SIRNativeInputDriverGameInput::publishState( SIRGameInputSlot& rSlot, const SIRGameInputDecodedState& rDesired ) noexcept
{
	if ( !rSlot.bAdded ) {
		if ( m_Publisher.emitGamepadDevice( SIREventType::GamepadAdded, rSlot.nDeviceId, sirGameInputTimestamp() ) != SIRWindowResult::Ok ) {
			return false;
		}
		rSlot.bAdded = true;
	}

	const SIRWin32GamepadState desired = SIRGameInputDecoder::toCanonical( rDesired );
	SIRGamepadButton szOrder[SIRGameInputDecoder::BUTTON_COUNT] = {};
	for ( uint32_t iButton = 0; iButton < SIRGameInputDecoder::BUTTON_COUNT; ++iButton ) {
		szOrder[iButton] = SIRGameInputDecoder::buttonForIndex( iButton );
	}
	const SIRWin32GamepadOrder order{ szOrder, SIRGameInputDecoder::BUTTON_COUNT };
	const SIRWin32ReconcileContext context{ &m_Publisher, rSlot.nDeviceId, sirGameInputTimestamp() };
	if ( !SIRWin32InputStateReconciler::reconcileGamepad( desired, rSlot.published, order, context ) ) {
		return false;
	}
	rSlot.bHasReading = true;
	return true;
}

void SIRNativeInputDriverGameInput::stopMotors( SIRGameInputSlot& rSlot ) noexcept
{
	if ( rSlot.pNative != nullptr && rSlot.nMotorMask != 0 ) {
		const GameInput::v1::GameInputRumbleParams rRumble{};
		rSlot.pNative->SetRumbleState( &rRumble );
	}
	rSlot.nLeftMotor = 0;
	rSlot.nRightMotor = 0;
	rSlot.nLeftTrigger = 0;
	rSlot.nRightTrigger = 0;
}

bool SIRNativeInputDriverGameInput::publishRemoval( SIRGameInputSlot& rSlot ) noexcept
{
	SIRGameInputDecodedState released{};
	released.bValid = true;
	if ( rSlot.bAdded && !publishState( rSlot, released ) ) {
		return false;
	}
	if ( rSlot.bAdded && m_Publisher.emitGamepadDevice( SIREventType::GamepadRemoved, rSlot.nDeviceId, sirGameInputTimestamp() ) != SIRWindowResult::Ok ) {
		return false;
	}
	rSlot.bAdded = false;
	return true;
}

void SIRNativeInputDriverGameInput::releaseSlot( SIRGameInputSlot& rSlot ) noexcept
{
	stopMotors( rSlot );
	if ( rSlot.pNative != nullptr ) {
		rSlot.pNative->Release();
	}
	rSlot = SIRGameInputSlot{};
}

void SIRNativeInputDriverGameInput::dropDisconnectedDevices( void ) noexcept
{
	for ( uint32_t iSlot = 0; iSlot < m_Devices.size(); ++iSlot ) {
		SIRGameInputSlot& rSlot = m_Devices[iSlot];
		if ( rSlot.pNative == nullptr ) {
			continue;
		}
		if ( ( rSlot.pNative->GetDeviceStatus() & GameInput::v1::GameInputDeviceConnected ) == 0 ) {
			rSlot.bRemoving = true;
		}
		if ( rSlot.bRemoving ) {
			if ( !publishRemoval( rSlot ) ) {
				continue;
			}
			releaseSlot( rSlot );
		}
	}
}

void SIRNativeInputDriverGameInput::resetHistory( void ) noexcept
{
	if ( m_pCursor != nullptr ) {
		m_pCursor->Release();
		m_pCursor = nullptr;
	}
}

bool SIRNativeInputDriverGameInput::processReading( GameInput::v1::IGameInputReading *pReading ) noexcept
{
	GameInput::v1::IGameInputDevice *pNative = nullptr;
	pReading->GetDevice( &pNative );
	if ( pNative == nullptr ) {
		return true;
	}
	if ( ( pNative->GetDeviceStatus() & GameInput::v1::GameInputDeviceConnected ) == 0 ) {
		pNative->Release();
		return true; // Old history from a now disconnected device is harmless.
	}
	const bool bConnected = acquireDevice( pNative );
	SIRGameInputSlot *pSlot = findDevice( pNative );
	pNative->Release();
	if ( !bConnected || pSlot == nullptr || pSlot->bRemoving ) {
		return false;
	}
	GameInput::v1::GameInputGamepadState native{};
	if ( !pReading->GetGamepadState( &native ) ) {
		return true;
	}
	SIRGameInputRawState raw{};
	raw.nButtons = static_cast<uint32_t>( native.buttons );
	raw.fLeftX = native.leftThumbstickX;
	raw.fLeftY = native.leftThumbstickY;
	raw.fRightX = native.rightThumbstickX;
	raw.fRightY = native.rightThumbstickY;
	raw.fLeftTrigger = native.leftTrigger;
	raw.fRightTrigger = native.rightTrigger;
	return publishState( *pSlot, SIRGameInputDecoder::decode( raw ) );
}

void SIRNativeInputDriverGameInput::pumpEvents( void ) noexcept
{
	if ( m_pInput == nullptr ) {
		return;
	}
	const bool bRefreshRequested = m_bOverflow.exchange( false, std::memory_order_acq_rel );
	if ( bRefreshRequested || m_nCallbackToken == 0 ) {
		refreshEnumeration();
	}
	consumeNotifications();
	dropDisconnectedDevices();
	if ( !m_bEnabled || !m_bFocused ) {
		SIRGameInputDecodedState released{};
		released.bValid = true;
		for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
			SIRGameInputSlot& rSlot = m_Devices[iDevice];
			if ( rSlot.pNative == nullptr || !rSlot.bAdded ) {
				continue;
			}
			if ( !m_bEnabled ) {
				static_cast<void>( publishRemoval( rSlot ) );
			} else {
				static_cast<void>( publishState( rSlot, released ) );
			}
		}
		return;
	}
	for ( uint32_t iReading = 0; iReading < HISTORY_BUDGET; ++iReading ) {
		GameInput::v1::IGameInputReading *pReading = nullptr;
		const HRESULT nStatus = m_pCursor == nullptr ? m_pInput->GetCurrentReading( GameInput::v1::GameInputKindGamepad, nullptr, &pReading )
													 : m_pInput->GetNextReading( m_pCursor, GameInput::v1::GameInputKindGamepad, nullptr, &pReading );
		if ( nStatus == GameInput::v1::GAMEINPUT_E_REFERENCE_READING_TOO_OLD ) {
			resetHistory();
			for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
				m_Devices[iDevice].bHasReading = false;
			}
			break;
		}
		if ( FAILED( nStatus ) || pReading == nullptr ) {
			break;
		}
		if ( !processReading( pReading ) ) {
			pReading->Release();
			return;
		}
		resetHistory();
		m_pCursor = pReading;
	}
	// Enumeration can add a device after another device moved the global
	// reading cursor. Sample each device once when it lacks valid state.
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		SIRGameInputSlot& rSlot = m_Devices[iDevice];
		if ( rSlot.pNative == nullptr || rSlot.bHasReading || rSlot.bRemoving ) {
			continue;
		}
		GameInput::v1::IGameInputReading *pReading = nullptr;
		if ( SUCCEEDED( m_pInput->GetCurrentReading( GameInput::v1::GameInputKindGamepad, rSlot.pNative, &pReading ) ) && pReading != nullptr ) {
			static_cast<void>( processReading( pReading ) );
			pReading->Release();
		}
	}
}

void SIRNativeInputDriverGameInput::setEnabled( bool bEnabled ) noexcept
{
	if ( m_bEnabled == bEnabled ) {
		return;
	}
	m_bEnabled = bEnabled;
	resetHistory();
	if ( !bEnabled ) {
		for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
			SIRGameInputSlot& rSlot = m_Devices[iDevice];
			if ( rSlot.pNative != nullptr ) {
				stopMotors( rSlot );
				static_cast<void>( publishRemoval( rSlot ) );
			}
		}
	} else {
		for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
			m_Devices[iDevice].bHasReading = false;
		}
	}
}

void SIRNativeInputDriverGameInput::onFocusLost( void ) noexcept
{
	m_bFocused = false;
	resetHistory();
	SIRGameInputDecodedState released{};
	released.bValid = true;
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		SIRGameInputSlot& rSlot = m_Devices[iDevice];
		if ( rSlot.pNative != nullptr ) {
			stopMotors( rSlot );
			if ( rSlot.bAdded ) {
				static_cast<void>( publishState( rSlot, released ) );
			}
		}
	}
}

void SIRNativeInputDriverGameInput::onFocusGained( void ) noexcept
{
	m_bFocused = true;
	resetHistory();
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		m_Devices[iDevice].bHasReading = false;
	}
}

uint32_t SIRNativeInputDriverGameInput::connectedDeviceCount( void ) const noexcept
{
	uint32_t nCount = 0;
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		nCount += m_Devices[iDevice].pNative != nullptr && !m_Devices[iDevice].bRemoving ? 1U : 0U;
	}
	return nCount;
}

uint32_t SIRNativeInputDriverGameInput::getConnectedDeviceId( uint32_t iOrdinal ) const noexcept
{
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		const SIRGameInputSlot& rSlot = m_Devices[iDevice];
		if ( rSlot.pNative == nullptr || rSlot.bRemoving ) {
			continue;
		}
		if ( iOrdinal == 0 ) {
			return rSlot.nDeviceId;
		}
		--iOrdinal;
	}
	return 0;
}

bool SIRNativeInputDriverGameInput::supportsRumble( uint32_t nDeviceId ) const noexcept
{
	const SIRGameInputSlot *pSlot = findDeviceById( nDeviceId );
	constexpr uint32_t MOTOR_MASK = GameInput::v1::GameInputRumbleLowFrequency | GameInput::v1::GameInputRumbleHighFrequency;
	return pSlot != nullptr && ( pSlot->nMotorMask & MOTOR_MASK ) != 0;
}

bool SIRNativeInputDriverGameInput::supportsTriggerRumble( uint32_t nDeviceId ) const noexcept
{
	const SIRGameInputSlot *pSlot = findDeviceById( nDeviceId );
	constexpr uint32_t MOTOR_MASK = GameInput::v1::GameInputRumbleLeftTrigger | GameInput::v1::GameInputRumbleRightTrigger;
	return pSlot != nullptr && ( pSlot->nMotorMask & MOTOR_MASK ) != 0;
}

bool SIRNativeInputDriverGameInput::updateRumble( SIRGameInputSlot& rSlot ) noexcept
{
	if ( !m_bEnabled || rSlot.bRemoving || rSlot.nMotorMask == 0 ) {
		return false;
	}
	const GameInput::v1::GameInputRumbleParams native = { static_cast<float>( rSlot.nLeftMotor ) / 65535.0F,
		static_cast<float>( rSlot.nRightMotor ) / 65535.0F,
		static_cast<float>( rSlot.nLeftTrigger ) / 65535.0F,
		static_cast<float>( rSlot.nRightTrigger ) / 65535.0F };
	rSlot.pNative->SetRumbleState( &native );
	return true;
}

bool SIRNativeInputDriverGameInput::vibrate( uint32_t nDeviceId, uint16_t nLeft, uint16_t nRight ) noexcept
{
	SIRGameInputSlot *pSlot = findDeviceById( nDeviceId );
	if ( pSlot == nullptr || !supportsRumble( nDeviceId ) ) {
		return false;
	}
	pSlot->nLeftMotor = nLeft;
	pSlot->nRightMotor = nRight;
	return updateRumble( *pSlot );
}

bool SIRNativeInputDriverGameInput::vibrateTriggers( uint32_t nDeviceId, uint16_t nLeft, uint16_t nRight ) noexcept
{
	SIRGameInputSlot *pSlot = findDeviceById( nDeviceId );
	if ( pSlot == nullptr || !supportsTriggerRumble( nDeviceId ) ) {
		return false;
	}
	pSlot->nLeftTrigger = nLeft;
	pSlot->nRightTrigger = nRight;
	return updateRumble( *pSlot );
}

void SIRNativeInputDriverGameInput::shutdown( void ) noexcept
{
	// v1 UnregisterCallback waits for callbacks currently in flight.
	if ( m_pInput != nullptr && m_nCallbackToken != 0 ) {
		m_pInput->UnregisterCallback( m_nCallbackToken );
		m_nCallbackToken = 0;
	}
	for ( uint32_t iEntry = 0; iEntry < m_Pending.size(); ++iEntry ) {
		GameInput::v1::IGameInputDevice *pDevice = m_Pending[iEntry].exchange( nullptr, std::memory_order_acquire );
		if ( pDevice != nullptr ) {
			pDevice->Release();
		}
	}
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		SIRGameInputSlot& rSlot = m_Devices[iDevice];
		if ( rSlot.pNative != nullptr ) {
			static_cast<void>( publishRemoval( rSlot ) );
			releaseSlot( rSlot );
		}
	}
	resetHistory();
	if ( m_pInput != nullptr ) {
		m_pInput->Release();
		m_pInput = nullptr;
	}
	if ( m_hLibrary != nullptr ) {
		FreeLibrary( m_hLibrary );
		m_hLibrary = nullptr;
	}
	m_bOverflow.store( false, std::memory_order_release );
	m_bFocused = false;
}

#else
// The Windows SDK in a legacy build may intentionally omit GameInput. The
// compositor still links and uses the other native input backends.
SIRNativeInputDriverGameInput::SIRNativeInputDriverGameInput( SIRNativeEventPublisherWin32& rPublisher ) noexcept
	: SIRNativeInputDriver( rPublisher.eventQueue() )
{
}

SIRNativeInputDriverGameInput::~SIRNativeInputDriverGameInput() noexcept = default;

SIRNativeInputBackend SIRNativeInputDriverGameInput::getBackend( void ) const noexcept
{
	return SIRNativeInputBackend::Win32;
}

void SIRNativeInputDriverGameInput::pumpEvents( void ) noexcept
{
}

bool SIRNativeInputDriverGameInput::isKeyPressed( SIRKeycode eKey ) const noexcept
{
	static_cast<void>( eKey );
	return false;
}

bool SIRNativeInputDriverGameInput::isMouseButtonPressed( SIRMouseButton eButton ) const noexcept
{
	static_cast<void>( eButton );
	return false;
}

bool SIRNativeInputDriverGameInput::configureStorage( SIRLinearAllocator&, uint32_t, uint32_t ) noexcept
{
	return true;
}

bool SIRNativeInputDriverGameInput::initialize( void ) noexcept
{
	return false;
}

void SIRNativeInputDriverGameInput::shutdown( void ) noexcept
{
}

bool SIRNativeInputDriverGameInput::isAvailable( void ) const noexcept
{
	return false;
}

void SIRNativeInputDriverGameInput::setEnabled( bool bEnabled ) noexcept
{
	static_cast<void>( bEnabled );
}

void SIRNativeInputDriverGameInput::onFocusGained( void ) noexcept
{
}

void SIRNativeInputDriverGameInput::onFocusLost( void ) noexcept
{
}

uint32_t SIRNativeInputDriverGameInput::connectedDeviceCount( void ) const noexcept
{
	return 0;
}

uint32_t SIRNativeInputDriverGameInput::getConnectedDeviceId( uint32_t iDevice ) const noexcept
{
	static_cast<void>( iDevice );
	return 0;
}

bool SIRNativeInputDriverGameInput::supportsRumble( uint32_t nDeviceId ) const noexcept
{
	static_cast<void>( nDeviceId );
	return false;
}

bool SIRNativeInputDriverGameInput::supportsTriggerRumble( uint32_t nDeviceId ) const noexcept
{
	static_cast<void>( nDeviceId );
	return false;
}

bool SIRNativeInputDriverGameInput::vibrate( uint32_t nDeviceId, uint16_t nLeft, uint16_t nRight ) noexcept
{
	static_cast<void>( nDeviceId );
	static_cast<void>( nLeft );
	static_cast<void>( nRight );
	return false;
}

bool SIRNativeInputDriverGameInput::vibrateTriggers( uint32_t nDeviceId, uint16_t nLeft, uint16_t nRight ) noexcept
{
	static_cast<void>( nDeviceId );
	static_cast<void>( nLeft );
	static_cast<void>( nRight );
	return false;
}
#endif
