/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/
#include <Core/Platform/Windows/Input/SIRNativeInputDriverWin32.h>

SIRNativeInputDriverWin32::SIRNativeInputDriverWin32( SIRNativeEventPublisherWin32& rPublisher ) noexcept
	: SIRNativeInputDriverWin32Message( rPublisher.eventQueue() ),
	  m_Publisher( rPublisher ),
	  m_Messaging( rPublisher ),
	  m_Raw( rPublisher ),
	  m_XInput( rPublisher ),
	  m_DirectInput( rPublisher ),
	  m_GameInput( rPublisher ),
	  m_HID( rPublisher )
{
}

bool SIRNativeInputDriverWin32::configureStorage( SIRLinearAllocator& rArena, SIRPoolAllocator& rHidPool, const SIRStorageConfig& rConfig ) noexcept
{
	if ( m_hWindow != nullptr ) {
		return false;
	}
	return m_Raw.configureStorage( rArena, rConfig.Raw ) && m_HID.configureStorage( rArena, rHidPool, rConfig.Hid ) &&
		   m_DirectInput.configureStorage( rArena, rConfig.nDirectInputDevices ) &&
		   m_GameInput.configureStorage( rArena, rConfig.nGameInputDevices, rConfig.nGameInputPending );
}

SIRNativeInputDriverWin32::~SIRNativeInputDriverWin32() noexcept
{
	if ( m_hWindow != nullptr ) {
		onWindowDestroyed( m_hWindow, m_nWindowId );
	}
}

SIRNativeInputBackend SIRNativeInputDriverWin32::getBackend( void ) const noexcept
{
	return SIRNativeInputBackend::Win32;
}

void SIRNativeInputDriverWin32::pumpEvents( void ) noexcept
{
	static_cast<void>( m_Publisher.flushPendingEvents() );
	m_Raw.pumpEvents();
	m_Messaging.pumpEvents();
	m_XInput.pumpEvents();
	m_DirectInput.pumpEvents();
	m_GameInput.pumpEvents();
	m_HID.pumpEvents();
}

bool SIRNativeInputDriverWin32::isKeyPressed( SIRKeycode eKey ) const noexcept
{
	return m_bRawActive ? m_Raw.isKeyPressed( eKey ) : m_Messaging.isKeyPressed( eKey );
}

bool SIRNativeInputDriverWin32::isMouseButtonPressed( SIRMouseButton eButton ) const noexcept
{
	return m_bRawActive ? m_Raw.isMouseButtonPressed( eButton ) : m_Messaging.isMouseButtonPressed( eButton );
}

bool SIRNativeInputDriverWin32::isRawInputEnabled( void ) const noexcept
{
	return m_bRawActive;
}

void SIRNativeInputDriverWin32::setRawInputPreferred( bool bPreferred ) noexcept
{
	// Changing the collector while a HWND is live would invalidate pressed state.
	if ( m_hWindow == nullptr ) {
		m_bRawPreferred = bPreferred;
	}
}

SIRWindowResult SIRNativeInputDriverWin32::onWindowCreated( HWND hWindow, uint32_t nWindowId ) noexcept
{
	if ( m_hWindow != nullptr || hWindow == nullptr ) {
		return SIRWindowResult::InvalidArgument;
	}
	const SIRWindowResult eMessaging = m_Messaging.onWindowCreated( hWindow, nWindowId );
	if ( eMessaging != SIRWindowResult::Ok ) {
		return eMessaging;
	}
	m_hWindow = hWindow;
	m_nWindowId = nWindowId;
	m_bRawActive = false;
	if ( m_bRawPreferred ) {
		m_bRawActive = m_Raw.onWindowCreated( hWindow, nWindowId ) == SIRWindowResult::Ok;
	}
	if ( m_bRawActive ) {
		m_Raw.setHidReportSink( &SIRNativeInputDriverWin32::onNativeHIDReport, this );
		m_Raw.setHidDeviceSink( &SIRNativeInputDriverWin32::onNativeHIDRemoved, this );
		m_HID.initialize();
		m_Messaging.setPhysicalInputEnabled( false );
	}

	// Controller acquisition has no HWND dependency and is optional on legacy OSes.
	static_cast<void>( m_XInput.initialize() );
	static_cast<void>( m_DirectInput.initialize( hWindow ) );
	static_cast<void>( m_GameInput.initialize() );
	// XInput remains a fallback when the GameInput v1 runtime is unavailable.
	m_XInput.setEnabled( !m_GameInput.isAvailable() );
	// Raw HID joystick events are opt-in until cross-API identity arbitration exists.
	m_HID.setEnabled( false );
	if ( GetFocus() == hWindow ) {
		m_XInput.onFocusGained();
		m_DirectInput.onFocusGained();
		m_GameInput.onFocusGained();
		m_HID.onFocusGained();
	}
	return SIRWindowResult::Ok; // Win32 messages remain the valid fallback.
}

void SIRNativeInputDriverWin32::onWindowDestroyed( HWND hWindow, uint32_t nWindowId ) noexcept
{
	if ( m_hWindow != hWindow || m_nWindowId != nWindowId ) {
		return;
	}
	m_HID.shutdown();
	m_Raw.setHidReportSink( nullptr, nullptr );
	m_Raw.setHidDeviceSink( nullptr, nullptr );
	m_GameInput.shutdown();
	m_DirectInput.shutdown();
	m_XInput.shutdown();
	if ( m_bRawActive ) {
		m_Raw.onWindowDestroyed( hWindow, nWindowId );
	}
	m_Messaging.onWindowDestroyed( hWindow, nWindowId );
	m_bRawActive = false;
	m_hWindow = nullptr;
	m_nWindowId = 0;
}

void SIRNativeInputDriverWin32::onFocusGained( uint32_t nWindowId ) noexcept
{
	m_Messaging.onFocusGained( nWindowId );
	if ( m_nWindowId == nWindowId ) {
		m_XInput.onFocusGained();
		m_DirectInput.onFocusGained();
		m_GameInput.onFocusGained();
		m_HID.onFocusGained();
	}
	if ( m_bRawActive ) {
		m_Raw.onFocusGained( nWindowId );
	}
}

void SIRNativeInputDriverWin32::onFocusLost( uint32_t nWindowId ) noexcept
{
	m_Messaging.onFocusLost( nWindowId );
	if ( m_nWindowId == nWindowId ) {
		m_XInput.onFocusLost();
		m_DirectInput.onFocusLost();
		m_GameInput.onFocusLost();
		m_HID.onFocusLost();
	}
	if ( m_bRawActive ) {
		m_Raw.onFocusLost( nWindowId );
	}
}

SIRWin32InputMessageResult SIRNativeInputDriverWin32::handleWindowMessage( const MSG& rMessage ) noexcept
{
	if ( m_hWindow != rMessage.hwnd ) {
		return {};
	}
	if ( m_bRawActive && ( rMessage.message == WM_INPUT || rMessage.message == WM_INPUT_DEVICE_CHANGE ) ) {
		return m_Raw.handleWindowMessage( rMessage );
	}
	return m_Messaging.handleWindowMessage( rMessage );
}

bool SIRNativeInputDriverWin32::setTextEnabled( bool bEnabled ) noexcept
{
	return m_Messaging.setTextEnabled( bEnabled );
}

uint32_t SIRNativeInputDriverWin32::takeCommittedText( uint32_t *pCodepoints, uint32_t nCapacity ) noexcept
{
	return m_Messaging.takeCommittedText( pCodepoints, nCapacity );
}

uint32_t SIRNativeInputDriverWin32::copyPreeditText( uint32_t *pCodepoints, uint32_t nCapacity, uint32_t *pCaret ) const noexcept
{
	return m_Messaging.copyPreeditText( pCodepoints, nCapacity, pCaret );
}

bool SIRNativeInputDriverWin32::setCursorMode( SIRWin32CursorMode eMode ) noexcept
{
	return m_Messaging.setCursorMode( eMode );
}

bool SIRNativeInputDriverWin32::registerHidUsage( uint16_t nUsagePage, uint16_t nUsage ) noexcept
{
	return m_Raw.registerHidUsage( nUsagePage, nUsage );
}

void SIRNativeInputDriverWin32::setHidReportSink( SIRRawHidReportSink pSink, void *pUserData ) noexcept
{
	m_pExternalHidSink = pSink;
	m_pExternalHidContext = pUserData;
}

bool SIRNativeInputDriverWin32::isXInputAvailable( void ) const noexcept
{
	return m_XInput.isAvailable();
}

void SIRNativeInputDriverWin32::setXInputEnabled( bool bEnabled ) noexcept
{
	m_XInput.setEnabled( bEnabled );
}

uint32_t SIRNativeInputDriverWin32::getXInputDeviceId( uint32_t iSlot ) const noexcept
{
	return m_XInput.getSlotDeviceId( iSlot );
}

bool SIRNativeInputDriverWin32::vibrateXInput( uint32_t nDeviceId, uint16_t nLeft, uint16_t nRight ) noexcept
{
	return m_XInput.vibrate( nDeviceId, nLeft, nRight );
}

bool SIRNativeInputDriverWin32::supportsXInputRumble( uint32_t nDeviceId ) const noexcept
{
	return m_XInput.supportsRumble( nDeviceId );
}

bool SIRNativeInputDriverWin32::isDirectInputAvailable( void ) const noexcept
{
	return m_DirectInput.isAvailable();
}

void SIRNativeInputDriverWin32::setDirectInputEnabled( bool bEnabled ) noexcept
{
	m_DirectInput.setEnabled( bEnabled );
}

void SIRNativeInputDriverWin32::setDirectInputExcludeXInputDevices( bool bExclude ) noexcept
{
	m_DirectInput.setExcludeXInputDevices( bExclude );
}

bool SIRNativeInputDriverWin32::rescanDirectInputDevices( void ) noexcept
{
	return m_DirectInput.rescanDevices();
}

uint32_t SIRNativeInputDriverWin32::getDirectInputDeviceCount( void ) const noexcept
{
	return m_DirectInput.connectedDeviceCount();
}

uint32_t SIRNativeInputDriverWin32::getDirectInputDeviceId( uint32_t iDevice ) const noexcept
{
	return m_DirectInput.getConnectedDeviceId( iDevice );
}

bool SIRNativeInputDriverWin32::supportsDirectInputForceFeedback( uint32_t nDeviceId ) const noexcept
{
	return m_DirectInput.supportsForceFeedback( nDeviceId );
}

bool SIRNativeInputDriverWin32::setDirectInputConstantForce( uint32_t nDeviceId, int32_t nMagnitude, uint32_t nDurationMs ) noexcept
{
	return m_DirectInput.setConstantForce( nDeviceId, nMagnitude, nDurationMs );
}

bool SIRNativeInputDriverWin32::stopDirectInputForceFeedback( uint32_t nDeviceId ) noexcept
{
	return m_DirectInput.stopForceFeedback( nDeviceId );
}

void SIRNativeInputDriverWin32::onNativeHIDReport( void *pUserData, const SIRRawInputReportView& rReport, uint32_t nDeviceId ) noexcept
{
	SIRNativeInputDriverWin32 *pDriver = static_cast<SIRNativeInputDriverWin32 *>( pUserData );
	if ( pDriver == nullptr ) {
		return;
	}
	pDriver->m_HID.onReport( rReport, nDeviceId );
	if ( pDriver->m_pExternalHidSink != nullptr ) {
		pDriver->m_pExternalHidSink( pDriver->m_pExternalHidContext, rReport, nDeviceId );
	}
}

void SIRNativeInputDriverWin32::onNativeHIDRemoved( void *pUserData, HANDLE hDevice ) noexcept
{
	SIRNativeInputDriverWin32 *pDriver = static_cast<SIRNativeInputDriverWin32 *>( pUserData );
	if ( pDriver != nullptr ) {
		pDriver->m_HID.onDeviceRemoved( hDevice );
	}
}

bool SIRNativeInputDriverWin32::isGameInputAvailable( void ) const noexcept
{
	return m_GameInput.isAvailable();
}

void SIRNativeInputDriverWin32::setGameInputEnabled( bool bEnabled ) noexcept
{
	const bool bUseGameInput = bEnabled && m_GameInput.isAvailable();
	m_GameInput.setEnabled( bUseGameInput );
	// XInput and GameInput both represent the same standard gamepad class.
	m_XInput.setEnabled( !bUseGameInput );
}

uint32_t SIRNativeInputDriverWin32::getGameInputDeviceCount( void ) const noexcept
{
	return m_GameInput.connectedDeviceCount();
}

uint32_t SIRNativeInputDriverWin32::getGameInputDeviceId( uint32_t iDevice ) const noexcept
{
	return m_GameInput.getConnectedDeviceId( iDevice );
}

bool SIRNativeInputDriverWin32::vibrateGameInput( uint32_t nDeviceId, uint16_t nLeft, uint16_t nRight ) noexcept
{
	return m_GameInput.vibrate( nDeviceId, nLeft, nRight );
}

bool SIRNativeInputDriverWin32::vibrateGameInputTriggers( uint32_t nDeviceId, uint16_t nLeft, uint16_t nRight ) noexcept
{
	return m_GameInput.vibrateTriggers( nDeviceId, nLeft, nRight );
}

bool SIRNativeInputDriverWin32::supportsGameInputRumble( uint32_t nDeviceId ) const noexcept
{
	return m_GameInput.supportsRumble( nDeviceId );
}

bool SIRNativeInputDriverWin32::supportsGameInputTriggerRumble( uint32_t nDeviceId ) const noexcept
{
	return m_GameInput.supportsTriggerRumble( nDeviceId );
}

void SIRNativeInputDriverWin32::setHIDEnabled( bool bEnabled ) noexcept
{
	m_HID.setEnabled( bEnabled );
	if ( bEnabled && m_hWindow != nullptr && GetFocus() == m_hWindow ) {
		m_HID.onFocusGained();
	}
}

uint32_t SIRNativeInputDriverWin32::getHIDDeviceCount( void ) const noexcept
{
	return m_HID.connectedDeviceCount();
}

uint32_t SIRNativeInputDriverWin32::getHIDDeviceId( uint32_t iDevice ) const noexcept
{
	return m_HID.getConnectedDeviceId( iDevice );
}

bool SIRNativeInputDriverWin32::sendHIDOutputReport( uint32_t nDeviceId, const uint8_t *pBytes, uint32_t nBytes ) noexcept
{
	return m_HID.sendOutputReport( nDeviceId, pBytes, nBytes );
}
