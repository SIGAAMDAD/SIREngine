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
#include <Core/Platform/Windows/Input/SIRNativeInputDriverXInput.h>
#include <stdint.h>

static uint64_t sirXInputTimestamp( void ) noexcept
{
	return SIRPlatformTime::getMonotonicNanoseconds();
}

SIRNativeInputDriverXInput::SIRNativeInputDriverXInput( SIRNativeEventPublisherWin32& rPublisher ) noexcept
	: SIRNativeInputDriver( rPublisher.eventQueue() ),
	  m_Publisher( rPublisher )
{
}

SIRNativeInputDriverXInput::~SIRNativeInputDriverXInput() noexcept
{
	shutdown();
}

SIRNativeInputBackend SIRNativeInputDriverXInput::getBackend( void ) const noexcept
{
	return SIRNativeInputBackend::XInput;
}

bool SIRNativeInputDriverXInput::isKeyPressed( SIRKeycode eKey ) const noexcept
{
	static_cast<void>( eKey );
	return false;
}

bool SIRNativeInputDriverXInput::isMouseButtonPressed( SIRMouseButton eButton ) const noexcept
{
	static_cast<void>( eButton );
	return false;
}

bool SIRNativeInputDriverXInput::loadLibrary( void ) noexcept
{
	// Load from the OS system directory, not the process working directory.
	// This also works on older Windows versions without LOAD_LIBRARY_SEARCH_SYSTEM32.
	wchar_t szSystem[MAX_PATH] = {};
	const UINT nSystemLength = GetSystemDirectoryW( szSystem, MAX_PATH );
	if ( nSystemLength == 0 || nSystemLength >= MAX_PATH - 20 ) {
		return false;
	}

	const wchar_t *szLibraries[] = { L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll" };
	for ( uint32_t iLibrary = 0; iLibrary < 3; ++iLibrary ) {
		uint32_t nPosition = nSystemLength;
		szSystem[nPosition++] = L'\\';
		const wchar_t *szName = szLibraries[iLibrary];
		while ( *szName != L'\0' ) {
			szSystem[nPosition++] = *szName++;
		}
		szSystem[nPosition] = L'\0';

		HMODULE hLibrary = LoadLibraryW( szSystem );
		if ( hLibrary == nullptr ) {
			continue;
		}

		GetStateFunction pGetState = reinterpret_cast<GetStateFunction>( GetProcAddress( hLibrary, "XInputGetState" ) );
		if ( pGetState != nullptr ) {
			m_hLibrary = hLibrary;
			m_pGetState = pGetState;
			m_pSetState = reinterpret_cast<SetStateFunction>( GetProcAddress( hLibrary, "XInputSetState" ) );
			return true;
		}

		FreeLibrary( hLibrary );
	}

	return false;
}

void SIRNativeInputDriverXInput::unloadLibrary( void ) noexcept
{
	m_pGetState = nullptr;
	m_pSetState = nullptr;
	if ( m_hLibrary != nullptr ) {
		FreeLibrary( m_hLibrary );
		m_hLibrary = nullptr;
	}
}

bool SIRNativeInputDriverXInput::initialize( void ) noexcept
{
	if ( m_pGetState != nullptr ) {
		return true;
	}

	return loadLibrary();
}

bool SIRNativeInputDriverXInput::isAvailable( void ) const noexcept
{
	return m_pGetState != nullptr;
}

uint32_t SIRNativeInputDriverXInput::allocateDeviceId( DWORD iSlot ) noexcept
{
	// Temporary XInput namespace until SIRNativeInputContextWin32 owns all IDs.
	// Reconnection always changes the generation, even for the same native slot.
	const uint32_t nGeneration = m_nNextGeneration++ & 0x003FFFFFU;
	return 0x58000000U | ( nGeneration << 2U ) | iSlot;
}

bool SIRNativeInputDriverXInput::publishControls( SIRXInputSlot& rSlot, const SIRXInputDecodedState& rDesired ) noexcept
{
	const SIRWin32GamepadState desired = SIRXInputDecoder::toCanonical( rDesired );
	SIRGamepadButton szOrder[SIRXInputDecoder::BUTTON_COUNT] = {};
	for ( uint32_t iButton = 0; iButton < SIRXInputDecoder::BUTTON_COUNT; ++iButton ) {
		szOrder[iButton] = SIRXInputDecoder::mappedButton( iButton );
	}
	const SIRWin32GamepadOrder order{ szOrder, SIRXInputDecoder::BUTTON_COUNT };
	const SIRWin32ReconcileContext context{ &m_Publisher, rSlot.nDeviceId, sirXInputTimestamp() };
	return SIRWin32InputStateReconciler::reconcileGamepad( desired, rSlot.published, order, context );
}

void SIRNativeInputDriverXInput::stopRumble( DWORD iSlot ) noexcept
{
	if ( m_pSetState == nullptr ) {
		return;
	}

	XINPUT_VIBRATION vibration{};
	static_cast<void>( m_pSetState( iSlot, &vibration ) );
}

bool SIRNativeInputDriverXInput::removeSlot( DWORD iSlot ) noexcept
{
	SIRXInputSlot& rSlot = m_Slots[iSlot];
	if ( !rSlot.bConnected ) {
		rSlot.bRemoving = false;
		return true;
	}

	const SIRXInputDecodedState neutral{};
	if ( !publishControls( rSlot, neutral ) ) {
		return false;
	}
	if ( m_Publisher.emitGamepadDevice( SIREventType::GamepadRemoved, rSlot.nDeviceId, sirXInputTimestamp() ) != SIRWindowResult::Ok ) {
		return false;
	}

	stopRumble( iSlot );
	rSlot = SIRXInputSlot{};
	return true;
}

void SIRNativeInputDriverXInput::pollSlot( DWORD iSlot, DWORD nTick ) noexcept
{
	SIRXInputSlot& rSlot = m_Slots[iSlot];
	if ( rSlot.bRemoving ) {
		if ( !removeSlot( iSlot ) ) {
			return;
		}
	}
	if ( !m_bEnabled || m_pGetState == nullptr ) {
		return;
	}

	// Disconnected slots need fewer expensive native probes than live slots.
	constexpr DWORD DISCONNECTED_PROBE_MS = 250;
	if ( !rSlot.bConnected && rSlot.bProbed && nTick - rSlot.nLastProbeTick < DISCONNECTED_PROBE_MS ) {
		return;
	}
	if ( !rSlot.bConnected ) {
		rSlot.nLastProbeTick = nTick;
		rSlot.bProbed = true;
	}

	XINPUT_STATE state{};
	const DWORD nStatus = m_pGetState( iSlot, &state );
	if ( nStatus == ERROR_DEVICE_NOT_CONNECTED ) {
		if ( rSlot.bConnected ) {
			rSlot.bRemoving = true;
			static_cast<void>( removeSlot( iSlot ) );
		}
		return;
	}
	if ( nStatus != ERROR_SUCCESS ) {
		return;
	}

	if ( !rSlot.bConnected ) {
		const uint32_t nDeviceId = allocateDeviceId( iSlot );
		if ( m_Publisher.emitGamepadDevice( SIREventType::GamepadAdded, nDeviceId, sirXInputTimestamp() ) != SIRWindowResult::Ok ) {
			rSlot.bProbed = false;
			return;
		}
		rSlot.nDeviceId = nDeviceId;
		rSlot.bConnected = true;
		rSlot.bForceSample = true;
	}

	if ( rSlot.bHasPacket && rSlot.nPacket == state.dwPacketNumber && !rSlot.bForceSample ) {
		return;
	}

	const SIRXInputDecodedState desired = m_bFocused ? SIRXInputDecoder::decode( state.Gamepad ) : SIRXInputDecodedState{};
	if ( !publishControls( rSlot, desired ) ) {
		rSlot.bForceSample = true;
		return;
	}

	rSlot.nPacket = state.dwPacketNumber;
	rSlot.bHasPacket = true;
	rSlot.bForceSample = false;
}

void SIRNativeInputDriverXInput::pumpEvents( void ) noexcept
{
	if ( m_pGetState == nullptr ) {
		return;
	}

	const DWORD nTick = GetTickCount();
	for ( DWORD iSlot = 0; iSlot < XUSER_MAX_COUNT; ++iSlot ) {
		pollSlot( iSlot, nTick );
	}
}

void SIRNativeInputDriverXInput::setEnabled( bool bEnabled ) noexcept
{
	if ( m_bEnabled == bEnabled ) {
		return;
	}
	m_bEnabled = bEnabled;
	for ( uint32_t iSlot = 0; iSlot < 4; ++iSlot ) {
		SIRXInputSlot& rSlot = m_Slots[iSlot];
		rSlot.bProbed = false;
		rSlot.bForceSample = true;
		if ( !bEnabled && rSlot.bConnected ) {
			rSlot.bRemoving = true;
			stopRumble( iSlot );
		}
	}
}

void SIRNativeInputDriverXInput::onFocusGained( void ) noexcept
{
	m_bFocused = true;
	for ( uint32_t iSlot = 0; iSlot < 4; ++iSlot ) {
		m_Slots[iSlot].bForceSample = true;
		m_Slots[iSlot].bProbed = false;
	}
}

void SIRNativeInputDriverXInput::onFocusLost( void ) noexcept
{
	m_bFocused = false;
	const SIRXInputDecodedState neutral{};
	for ( uint32_t iSlot = 0; iSlot < 4; ++iSlot ) {
		SIRXInputSlot& rSlot = m_Slots[iSlot];
		rSlot.bForceSample = true;
		if ( rSlot.bConnected ) {
			stopRumble( iSlot );
			static_cast<void>( publishControls( rSlot, neutral ) );
		}
	}
}

SIRNativeInputDriverXInput::SIRXInputSlot *SIRNativeInputDriverXInput::findConnected( uint32_t nDeviceId ) noexcept
{
	for ( uint32_t iSlot = 0; iSlot < 4; ++iSlot ) {
		if ( m_Slots[iSlot].bConnected && !m_Slots[iSlot].bRemoving && m_Slots[iSlot].nDeviceId == nDeviceId ) {
			return &m_Slots[iSlot];
		}
	}
	return nullptr;
}

const SIRNativeInputDriverXInput::SIRXInputSlot *SIRNativeInputDriverXInput::findConnected( uint32_t nDeviceId ) const noexcept
{
	for ( uint32_t iSlot = 0; iSlot < 4; ++iSlot ) {
		if ( m_Slots[iSlot].bConnected && !m_Slots[iSlot].bRemoving && m_Slots[iSlot].nDeviceId == nDeviceId ) {
			return &m_Slots[iSlot];
		}
	}
	return nullptr;
}

bool SIRNativeInputDriverXInput::supportsRumble( uint32_t nDeviceId ) const noexcept
{
	return m_pSetState != nullptr && findConnected( nDeviceId ) != nullptr;
}

uint32_t SIRNativeInputDriverXInput::connectedDeviceCount( void ) const noexcept
{
	uint32_t nCount = 0;
	for ( uint32_t iSlot = 0; iSlot < 4; ++iSlot ) {
		nCount += m_Slots[iSlot].bConnected && !m_Slots[iSlot].bRemoving ? 1U : 0U;
	}
	return nCount;
}

uint32_t SIRNativeInputDriverXInput::getConnectedDeviceId( uint32_t iOrdinal ) const noexcept
{
	for ( uint32_t iSlot = 0; iSlot < 4; ++iSlot ) {
		const SIRXInputSlot& rSlot = m_Slots[iSlot];
		if ( !rSlot.bConnected || rSlot.bRemoving ) {
			continue;
		}
		if ( iOrdinal == 0 ) {
			return rSlot.nDeviceId;
		}
		--iOrdinal;
	}
	return 0;
}

uint32_t SIRNativeInputDriverXInput::getSlotDeviceId( uint32_t iSlot ) const noexcept
{
	if ( iSlot >= 4 || !m_Slots[iSlot].bConnected || m_Slots[iSlot].bRemoving ) {
		return 0;
	}
	return m_Slots[iSlot].nDeviceId;
}

bool SIRNativeInputDriverXInput::vibrate( uint32_t nDeviceId, uint16_t nLeft, uint16_t nRight ) noexcept
{
	if ( !m_bEnabled || !m_bFocused || m_pSetState == nullptr ) {
		return false;
	}

	const SIRXInputSlot *pSlot = findConnected( nDeviceId );
	if ( pSlot == nullptr ) {
		return false;
	}

	const DWORD iSlot = static_cast<DWORD>( pSlot - m_Slots );
	XINPUT_VIBRATION vibration{ nLeft, nRight };
	return m_pSetState( iSlot, &vibration ) == ERROR_SUCCESS;
}

void SIRNativeInputDriverXInput::shutdown( void ) noexcept
{
	const bool bPreviouslyEnabled = m_bEnabled;
	setEnabled( false );
	for ( uint32_t iSlot = 0; iSlot < 4; ++iSlot ) {
		stopRumble( iSlot );
		static_cast<void>( removeSlot( iSlot ) );
		m_Slots[iSlot] = SIRXInputSlot{};
	}

	unloadLibrary();
	m_bFocused = false;
	m_bEnabled = bPreviouslyEnabled;
}
