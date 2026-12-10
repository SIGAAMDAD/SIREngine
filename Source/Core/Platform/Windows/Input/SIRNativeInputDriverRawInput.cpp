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
#include <Core/Platform/Windows/Input/SIRNativeInputDriverRawInput.h>
#include <Core/Platform/Windows/Input/SIRNativeInputDriverWin32Messaging.h>
#include <hidusage.h>
#include <windowsx.h>
#include <string.h>

static uint64_t sirRawInputTimestamp( void ) noexcept
{
	return SIRPlatformTime::getMonotonicNanoseconds();
}

SIRNativeInputDriverRawInput::SIRNativeInputDriverRawInput( SIRNativeEventPublisherWin32& rPublisher ) noexcept
	: SIRNativeInputDriverWin32Message( rPublisher.eventQueue() ),
	  m_Publisher( rPublisher )
{
}

bool SIRNativeInputDriverRawInput::configureStorage( SIRLinearAllocator& rArena, const SIRStorageConfig& rConfig ) noexcept
{
	if ( m_hWindow || !m_Devices.empty() || rConfig.nDevices == 0 || rConfig.nUsages < 5 ) {
		return false;
	}
	if ( rConfig.nReportBytes < sizeof( RAWINPUTHEADER ) ) {
		return false;
	}
	const uint64_t nMark = rArena.getMark();
	SIRSpan<SIRRawDevice> devices = rArena.allocCommittedArray<SIRRawDevice>( rConfig.nDevices );
	SIRSpan<SIRHidUsage> usages = rArena.allocCommittedArray<SIRHidUsage>( rConfig.nUsages );
	SIRSpan<RAWINPUTDEVICE> native = rArena.allocCommittedArray<RAWINPUTDEVICE>( rConfig.nUsages );
	void *pReport = rArena.allocCommitted( rConfig.nReportBytes, alignof( RAWINPUT ) );
	if ( devices.empty() || usages.empty() || native.empty() || !pReport ) {
		rArena.rewind( nMark );
		return false;
	}
	m_Devices = devices;
	m_Usages = usages;
	m_NativeUsages = native;
	m_pReport = pReport;
	m_nReportBytes = rConfig.nReportBytes;
	m_Usages[0] = { HID_USAGE_PAGE_GENERIC, HID_USAGE_GENERIC_KEYBOARD };
	m_Usages[1] = { HID_USAGE_PAGE_GENERIC, HID_USAGE_GENERIC_MOUSE };
	m_Usages[2] = { HID_USAGE_PAGE_GENERIC, HID_USAGE_GENERIC_JOYSTICK };
	m_Usages[3] = { HID_USAGE_PAGE_GENERIC, HID_USAGE_GENERIC_GAMEPAD };
	m_Usages[4] = { HID_USAGE_PAGE_GENERIC, 0x08 };
	m_nUsageCount = 5;
	return true;
}

SIRNativeInputDriverRawInput::~SIRNativeInputDriverRawInput() noexcept
{
	if ( m_hWindow != nullptr ) {
		onWindowDestroyed( m_hWindow, m_nWindowId );
	}
}

SIRNativeInputBackend SIRNativeInputDriverRawInput::getBackend( void ) const noexcept
{
	// The shared enum in the supplied archive is not present. Composite Win32
	// remains the exported ABI until the shared interface is reconciled.
	return SIRNativeInputBackend::Win32;
}

bool SIRNativeInputDriverRawInput::isRegistered( void ) const noexcept
{
	return m_hWindow != nullptr;
}

void SIRNativeInputDriverRawInput::setHidReportSink( SIRRawHidReportSink pSink, void *pUserData ) noexcept
{
	m_pHidSink = pSink;
	m_pHidUserData = pUserData;
}

void SIRNativeInputDriverRawInput::setHidDeviceSink( SIRRawHidDeviceSink pSink, void *pUserData ) noexcept
{
	m_pHidDeviceSink = pSink;
	m_pHidDeviceUserData = pUserData;
}

bool SIRNativeInputDriverRawInput::registerHidUsage( uint16_t nUsagePage, uint16_t nUsage ) noexcept
{
	if ( nUsagePage == 0 || nUsage == 0 || m_nUsageCount >= m_Usages.size() ) {
		return false;
	}
	for ( uint32_t iUsage = 0; iUsage < m_nUsageCount; ++iUsage ) {
		if ( m_Usages[iUsage].nPage == nUsagePage && m_Usages[iUsage].nUsage == nUsage ) {
			return true;
		}
	}
	if ( m_hWindow != nullptr ) {
		RAWINPUTDEVICE native{ nUsagePage, nUsage, RIDEV_DEVNOTIFY, m_hWindow };
		if ( !RegisterRawInputDevices( &native, 1, sizeof( native ) ) ) {
			return false;
		}
	}
	m_Usages[m_nUsageCount++] = { nUsagePage, nUsage };
	return true;
}

SIRWindowResult SIRNativeInputDriverRawInput::onWindowCreated( HWND hWindow, uint32_t nWindowId ) noexcept
{
	if ( hWindow == nullptr || m_hWindow != nullptr || m_Devices.empty() ) {
		return SIRWindowResult::InvalidArgument;
	}
	RAWINPUTDEVICE *native = m_NativeUsages.data();
	for ( uint32_t iUsage = 0; iUsage < m_nUsageCount; ++iUsage ) {
		native[iUsage] = { m_Usages[iUsage].nPage, m_Usages[iUsage].nUsage, RIDEV_DEVNOTIFY, hWindow };
	}
	if ( !RegisterRawInputDevices( native, m_nUsageCount, sizeof( RAWINPUTDEVICE ) ) ) {
		return SIRWindowResult::NativeFailure;
	}
	m_hWindow = hWindow;
	m_nWindowId = nWindowId;
	m_bFocused = GetFocus() == hWindow;
	return SIRWindowResult::Ok;
}

void SIRNativeInputDriverRawInput::unregisterDevices( void ) noexcept
{
	RAWINPUTDEVICE *native = m_NativeUsages.data();
	for ( uint32_t iUsage = 0; iUsage < m_nUsageCount; ++iUsage ) {
		native[iUsage] = { m_Usages[iUsage].nPage, m_Usages[iUsage].nUsage, RIDEV_REMOVE, nullptr };
	}
	static_cast<void>( RegisterRawInputDevices( native, m_nUsageCount, sizeof( RAWINPUTDEVICE ) ) );
}

void SIRNativeInputDriverRawInput::onWindowDestroyed( HWND hWindow, uint32_t nWindowId ) noexcept
{
	if ( hWindow != m_hWindow || nWindowId != m_nWindowId ) {
		return;
	}
	onFocusLost( nWindowId );
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		SIRRawDevice& rDevice = m_Devices[iDevice];
		if ( rDevice.bConnected ) {
			if ( rDevice.nType == RIM_TYPEHID && m_pHidDeviceSink != nullptr ) {
				m_pHidDeviceSink( m_pHidDeviceUserData, rDevice.hNative );
			}
			static_cast<void>( releaseDeviceState( rDevice ) );
			static_cast<void>( publishDeviceChange( rDevice, false ) );
			rDevice = SIRRawDevice{};
		}
	}
	unregisterDevices();
	m_hWindow = nullptr;
	m_nWindowId = 0;
	m_bFocused = false;
	m_bReleasePending = false;
}

void SIRNativeInputDriverRawInput::onFocusGained( uint32_t nWindowId ) noexcept
{
	if ( m_nWindowId == nWindowId ) {
		m_bFocused = true;
	}
}

void SIRNativeInputDriverRawInput::onFocusLost( uint32_t nWindowId ) noexcept
{
	if ( m_nWindowId != nWindowId ) {
		return;
	}
	m_bFocused = false;
	m_bReleasePending = true;
	pumpEvents();
}

void SIRNativeInputDriverRawInput::pumpEvents( void ) noexcept
{
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		SIRRawDevice& rDevice = m_Devices[iDevice];
		if ( !rDevice.bConnected ) {
			continue;
		}
		if ( !m_bReleasePending && !rDevice.bPendingRemoval ) {
			continue;
		}
		if ( releaseDeviceState( rDevice ) != SIRWindowResult::Ok ) {
			return;
		}
		if ( rDevice.bPendingRemoval ) {
			if ( publishDeviceChange( rDevice, false ) != SIRWindowResult::Ok ) {
				return;
			}
			rDevice = SIRRawDevice{};
		}
	}
	m_bReleasePending = false;
}

SIRNativeInputDriverRawInput::SIRRawDevice *SIRNativeInputDriverRawInput::findDevice( HANDLE hNative ) noexcept
{
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		if ( m_Devices[iDevice].bConnected && m_Devices[iDevice].hNative == hNative ) {
			return &m_Devices[iDevice];
		}
	}
	return nullptr;
}

SIRNativeInputDriverRawInput::SIRRawDevice *SIRNativeInputDriverRawInput::acquireDevice( HANDLE hNative, DWORD nType ) noexcept
{
	SIRRawDevice *pDevice = findDevice( hNative );
	if ( pDevice != nullptr ) {
		return pDevice->bPendingRemoval ? nullptr : pDevice;
	}
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		SIRRawDevice& rDevice = m_Devices[iDevice];
		if ( rDevice.bConnected ) {
			continue;
		}
		rDevice = SIRRawDevice{};
		rDevice.hNative = hNative;
		rDevice.nType = nType;
		if ( m_nNextDeviceId >= 0x04000000u ) {
			return nullptr;
		}
		rDevice.nDeviceId = 0x40000000u | m_nNextDeviceId++;
		rDevice.bConnected = true;
		const SIRWindowResult eResult = publishDeviceChange( rDevice, true );
		if ( eResult != SIRWindowResult::Ok ) {
			rDevice = SIRRawDevice{};
			return nullptr;
		}
		return &rDevice;
	}
	return nullptr;
}

SIRWindowResult SIRNativeInputDriverRawInput::publishDeviceChange( SIRRawDevice& rDevice, bool bConnected ) noexcept
{
	if ( rDevice.nType == RIM_TYPEHID ) {
		return SIRWindowResult::Ok; // HID profile layer assigns canonical device events.
	}
	SIREventData event{};
	event.timestamp = sirRawInputTimestamp();
	event.type = rDevice.nType == RIM_TYPEKEYBOARD ? ( bConnected ? SIREventType::KeyboardAdded : SIREventType::KeyboardRemoved )
												   : ( bConnected ? SIREventType::MouseAdded : SIREventType::MouseRemoved );
	if ( rDevice.nType == RIM_TYPEKEYBOARD ) {
		event.kdevice.deviceId = rDevice.nDeviceId;
	} else {
		event.mdevice.deviceId = rDevice.nDeviceId;
	}
	return m_Publisher.publish( event );
}

bool SIRNativeInputDriverRawInput::isNativeKeyPressed( uint8_t nVirtualKey ) const noexcept
{
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		const SIRRawDevice& rDevice = m_Devices[iDevice];
		if ( rDevice.bConnected && rDevice.nType == RIM_TYPEKEYBOARD && rDevice.bKeysDown[nVirtualKey] ) {
			return true;
		}
	}
	return false;
}

bool SIRNativeInputDriverRawInput::isKeyPressed( SIRKeycode eKey ) const noexcept
{
	if ( eKey == SIRKeycode::Unknown ) {
		return false;
	}
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		const SIRRawDevice& rDevice = m_Devices[iDevice];
		if ( !rDevice.bConnected || rDevice.nType != RIM_TYPEKEYBOARD ) {
			continue;
		}
		for ( uint32_t nKey = 0; nKey < 256; ++nKey ) {
			if ( rDevice.bKeysDown[nKey] &&
				 SIRNativeInputDriverWin32Messaging::mapNativeKey( static_cast<uint8_t>( nKey ), rDevice.nScanCodes[nKey], rDevice.bExtended[nKey] ) == eKey ) {
				return true;
			}
		}
	}
	return false;
}

bool SIRNativeInputDriverRawInput::isMouseButtonPressed( SIRMouseButton eButton ) const noexcept
{
	const uint32_t nMask = SIRMouseButtonMask( eButton );
	if ( nMask == 0 ) {
		return false;
	}
	for ( uint32_t iDevice = 0; iDevice < m_Devices.size(); ++iDevice ) {
		if ( m_Devices[iDevice].bConnected && ( m_Devices[iDevice].nButtons & nMask ) != 0 ) {
			return true;
		}
	}
	return false;
}

void SIRNativeInputDriverRawInput::queryCursorPosition( float *pX, float *pY ) const noexcept
{
	*pX = 0.0F;
	*pY = 0.0F;
	POINT point{};
	if ( m_hWindow != nullptr && GetCursorPos( &point ) && ScreenToClient( m_hWindow, &point ) ) {
		*pX = static_cast<float>( point.x );
		*pY = static_cast<float>( point.y );
	}
}

SIRWindowResult SIRNativeInputDriverRawInput::consumeKeyboard( SIRRawDevice& rDevice, const RAWKEYBOARD& rKey ) noexcept
{
	const uint16_t nScan = rKey.MakeCode;
	const bool bExtended = ( rKey.Flags & RI_KEY_E0 ) != 0;
	const uint8_t nVirtualKey = SIRNativeInputDriverWin32Messaging::resolveNativeVirtualKey( static_cast<uint8_t>( rKey.VKey & 0xffu ), nScan, bExtended );
	if ( nScan == 0 || nVirtualKey == 0xffu ) {
		return SIRWindowResult::Ok;
	}
	const bool bDown = ( rKey.Flags & RI_KEY_BREAK ) == 0;
	const bool bRepeat = bDown && rDevice.bKeysDown[nVirtualKey];
	SIREventData event{};
	event.type = bDown ? SIREventType::KeyDown : SIREventType::KeyUp;
	event.timestamp = sirRawInputTimestamp();
	event.key.windowId = m_nWindowId;
	event.key.deviceId = rDevice.nDeviceId;
	event.key.keycode = SIRNativeInputDriverWin32Messaging::mapNativeKey( nVirtualKey, nScan, bExtended );
	event.key.scancode = SIRNativeInputDriverWin32Messaging::mapNativeScanCode( nScan, bExtended );
	event.key.nativeScancode = static_cast<uint16_t>( nScan | ( bExtended ? 0x8000u : 0u ) | ( ( rKey.Flags & RI_KEY_E1 ) != 0 ? 0x4000u : 0u ) );
	event.key.down = bDown;
	event.key.repeat = bRepeat;
	if ( nVirtualKey == VK_LSHIFT ? bDown : isNativeKeyPressed( VK_LSHIFT ) ) {
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::LeftShift;
	}
	if ( nVirtualKey == VK_RSHIFT ? bDown : isNativeKeyPressed( VK_RSHIFT ) ) {
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::RightShift;
	}
	if ( nVirtualKey == VK_LCONTROL ? bDown : isNativeKeyPressed( VK_LCONTROL ) ) {
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::LeftCtrl;
	}
	if ( nVirtualKey == VK_RCONTROL ? bDown : isNativeKeyPressed( VK_RCONTROL ) ) {
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::RightCtrl;
	}
	if ( nVirtualKey == VK_LMENU ? bDown : isNativeKeyPressed( VK_LMENU ) ) {
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::LeftAlt;
	}
	if ( nVirtualKey == VK_RMENU ? bDown : isNativeKeyPressed( VK_RMENU ) ) {
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::RightAlt;
	}
	if ( nVirtualKey == VK_LWIN ? bDown : isNativeKeyPressed( VK_LWIN ) ) {
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::LeftGUI;
	}
	if ( nVirtualKey == VK_RWIN ? bDown : isNativeKeyPressed( VK_RWIN ) ) {
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::RightGUI;
	}
	if ( ( GetKeyState( VK_CAPITAL ) & 1 ) != 0 ) {
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::CapsLock;
	}
	const SIRWindowResult eResult = m_Publisher.publish( event );
	if ( eResult == SIRWindowResult::Ok ) {
		rDevice.bKeysDown[nVirtualKey] = bDown;
		rDevice.nScanCodes[nVirtualKey] = bDown ? nScan : 0;
		rDevice.bExtended[nVirtualKey] = bDown && bExtended;
	}
	return eResult;
}

SIRWindowResult SIRNativeInputDriverRawInput::publishMouseButton(
	SIRRawDevice& rDevice,
	SIRMouseButton eButton,
	bool bDown,
	const SIRRawPointerPosition& rPosition
) noexcept
{
	SIREventData event{};
	event.type = bDown ? SIREventType::MouseButtonDown : SIREventType::MouseButtonUp;
	event.timestamp = sirRawInputTimestamp();
	event.button.windowId = m_nWindowId;
	event.button.deviceId = rDevice.nDeviceId;
	event.button.button = eButton;
	event.button.down = bDown;
	event.button.clicks = 1;
	event.button.x = rPosition.fX;
	event.button.y = rPosition.fY;
	const SIRWindowResult eResult = m_Publisher.publish( event );
	if ( eResult == SIRWindowResult::Ok ) {
		const uint32_t nMask = SIRMouseButtonMask( eButton );
		rDevice.nButtons = bDown ? rDevice.nButtons | nMask : rDevice.nButtons & ~nMask;
	}
	return eResult;
}

SIRWindowResult SIRNativeInputDriverRawInput::publishMouseWheel(
	SIRRawDevice& rDevice,
	int16_t nDelta,
	bool bHorizontal,
	const SIRRawPointerPosition& rPosition
) noexcept
{
	SIREventData event{};
	event.type = SIREventType::MouseWheel;
	event.timestamp = sirRawInputTimestamp();
	event.wheel.windowId = m_nWindowId;
	event.wheel.deviceId = rDevice.nDeviceId;
	event.wheel.direction = SIRMouseWheelDirection::Normal;
	event.wheel.x = bHorizontal ? static_cast<float>( nDelta ) / WHEEL_DELTA : 0.0F;
	event.wheel.y = bHorizontal ? 0.0F : static_cast<float>( nDelta ) / WHEEL_DELTA;
	event.wheel.integerX = bHorizontal ? nDelta / WHEEL_DELTA : 0;
	event.wheel.integerY = bHorizontal ? 0 : nDelta / WHEEL_DELTA;
	event.wheel.mouseX = rPosition.fX;
	event.wheel.mouseY = rPosition.fY;
	return m_Publisher.publish( event );
}

SIRWindowResult SIRNativeInputDriverRawInput::consumeMouse( SIRRawDevice& rDevice, const RAWMOUSE& rMouse ) noexcept
{
	float fX = 0.0F;
	float fY = 0.0F;
	queryCursorPosition( &fX, &fY );
	SIRRawPointerPosition position{ fX, fY };
	const USHORT szDown[] = {
		RI_MOUSE_LEFT_BUTTON_DOWN, RI_MOUSE_RIGHT_BUTTON_DOWN, RI_MOUSE_MIDDLE_BUTTON_DOWN, RI_MOUSE_BUTTON_4_DOWN, RI_MOUSE_BUTTON_5_DOWN };
	const USHORT szUp[] = { RI_MOUSE_LEFT_BUTTON_UP, RI_MOUSE_RIGHT_BUTTON_UP, RI_MOUSE_MIDDLE_BUTTON_UP, RI_MOUSE_BUTTON_4_UP, RI_MOUSE_BUTTON_5_UP };
	const SIRMouseButton szButtons[] = { SIRMouseButton::Left, SIRMouseButton::Right, SIRMouseButton::Middle, SIRMouseButton::X1, SIRMouseButton::X2 };
	for ( uint32_t iButton = 0; iButton < 5; ++iButton ) {
		if ( ( rMouse.usButtonFlags & szDown[iButton] ) != 0 ) {
			const SIRWindowResult eResult = publishMouseButton( rDevice, szButtons[iButton], true, position );
			if ( eResult != SIRWindowResult::Ok ) {
				return eResult;
			}
		}
		if ( ( rMouse.usButtonFlags & szUp[iButton] ) != 0 ) {
			const SIRWindowResult eResult = publishMouseButton( rDevice, szButtons[iButton], false, position );
			if ( eResult != SIRWindowResult::Ok ) {
				return eResult;
			}
		}
	}
	float fDeltaX = static_cast<float>( rMouse.lLastX );
	float fDeltaY = static_cast<float>( rMouse.lLastY );
	if ( ( rMouse.usFlags & MOUSE_MOVE_ABSOLUTE ) != 0 ) {
		const int32_t nBaseX = ( rMouse.usFlags & MOUSE_VIRTUAL_DESKTOP ) != 0 ? GetSystemMetrics( SM_XVIRTUALSCREEN ) : 0;
		const int32_t nBaseY = ( rMouse.usFlags & MOUSE_VIRTUAL_DESKTOP ) != 0 ? GetSystemMetrics( SM_YVIRTUALSCREEN ) : 0;
		const int32_t nWidth = GetSystemMetrics( ( rMouse.usFlags & MOUSE_VIRTUAL_DESKTOP ) != 0 ? SM_CXVIRTUALSCREEN : SM_CXSCREEN );
		const int32_t nHeight = GetSystemMetrics( ( rMouse.usFlags & MOUSE_VIRTUAL_DESKTOP ) != 0 ? SM_CYVIRTUALSCREEN : SM_CYSCREEN );
		if ( nWidth <= 0 || nHeight <= 0 ) {
			return SIRWindowResult::NativeFailure;
		}
		POINT point{ nBaseX + static_cast<LONG>( static_cast<int64_t>( rMouse.lLastX ) * ( nWidth - 1 ) / 65535 ),
			nBaseY + static_cast<LONG>( static_cast<int64_t>( rMouse.lLastY ) * ( nHeight - 1 ) / 65535 ) };
		static_cast<void>( ScreenToClient( m_hWindow, &point ) );
		fX = static_cast<float>( point.x );
		fY = static_cast<float>( point.y );
		fDeltaX = rDevice.bAbsoluteValid ? fX - rDevice.fAbsoluteX : 0.0F;
		fDeltaY = rDevice.bAbsoluteValid ? fY - rDevice.fAbsoluteY : 0.0F;
	}
	if ( fDeltaX != 0.0F || fDeltaY != 0.0F ) {
		SIREventData event{};
		event.type = SIREventType::MouseMotion;
		event.timestamp = sirRawInputTimestamp();
		event.motion.windowId = m_nWindowId;
		event.motion.deviceId = rDevice.nDeviceId;
		event.motion.buttonState = rDevice.nButtons;
		event.motion.x = fX;
		event.motion.y = fY;
		event.motion.deltaX = fDeltaX;
		event.motion.deltaY = fDeltaY;
		const SIRWindowResult eResult = m_Publisher.publish( event );
		if ( eResult != SIRWindowResult::Ok ) {
			return eResult;
		}
	}
	if ( ( rMouse.usFlags & MOUSE_MOVE_ABSOLUTE ) != 0 ) {
		rDevice.bAbsoluteValid = true;
		rDevice.fAbsoluteX = fX;
		rDevice.fAbsoluteY = fY;
	} else {
		rDevice.bAbsoluteValid = false;
	}
	position.fX = fX;
	position.fY = fY;
	if ( ( rMouse.usButtonFlags & RI_MOUSE_WHEEL ) != 0 ) {
		const SIRWindowResult eResult = publishMouseWheel( rDevice, static_cast<int16_t>( rMouse.usButtonData ), false, position );
		if ( eResult != SIRWindowResult::Ok ) {
			return eResult;
		}
	}
	if ( ( rMouse.usButtonFlags & RI_MOUSE_HWHEEL ) != 0 ) {
		return publishMouseWheel( rDevice, static_cast<int16_t>( rMouse.usButtonData ), true, position );
	}
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRNativeInputDriverRawInput::consumeReport( const SIRRawInputReportView& rReport ) noexcept
{
	if ( !m_bFocused || m_bReleasePending ) {
		return SIRWindowResult::Ok;
	}
	SIRRawDevice *pDevice = acquireDevice( rReport.hDevice, rReport.nType );
	if ( pDevice == nullptr ) {
		return SIRWindowResult::Busy;
	}
	switch ( rReport.nType ) {
	case RIM_TYPEKEYBOARD:
		return consumeKeyboard( *pDevice, rReport.key );
	case RIM_TYPEMOUSE:
		return consumeMouse( *pDevice, rReport.mouse );
	case RIM_TYPEHID:
		if ( m_pHidSink != nullptr ) {
			m_pHidSink( m_pHidUserData, rReport, pDevice->nDeviceId );
		}
		return SIRWindowResult::Ok;
	default:
		return SIRWindowResult::Unsupported;
	}
}

SIRWindowResult SIRNativeInputDriverRawInput::decodeBufferedReport( const void *pData, uint32_t nBytes ) noexcept
{
	SIRRawInputReportView report{};
	if ( !SIRRawInputDecoder::decodeRecord( pData, nBytes, &report ) ) {
		return SIRWindowResult::InvalidArgument;
	}
	return consumeReport( report );
}

SIRWindowResult SIRNativeInputDriverRawInput::processNativeInput( HRAWINPUT hInput ) noexcept
{
	if ( hInput == nullptr ) {
		return SIRWindowResult::InvalidArgument;
	}
	UINT nRequiredBytes = 0;
	if ( GetRawInputData( hInput, RID_INPUT, nullptr, &nRequiredBytes, sizeof( RAWINPUTHEADER ) ) != 0 ) {
		return SIRWindowResult::NativeFailure;
	}
	if ( nRequiredBytes < sizeof( RAWINPUTHEADER ) || nRequiredBytes > m_nReportBytes ) {
		return SIRWindowResult::InvalidArgument;
	}
	alignas( RAWINPUT ) uint8_t szLocal[4096] = {};
	void *pStorage = szLocal;
	if ( nRequiredBytes > sizeof( szLocal ) ) {
		if ( m_bReportBusy || !m_pReport ) {
			return SIRWindowResult::Busy;
		}
		m_bReportBusy = true;
		pStorage = m_pReport;
	}
	UINT nReadBytes = nRequiredBytes;
	const UINT nRead = GetRawInputData( hInput, RID_INPUT, pStorage, &nReadBytes, sizeof( RAWINPUTHEADER ) );
	SIRWindowResult eResult = SIRWindowResult::NativeFailure;
	if ( nRead != static_cast<UINT>( -1 ) && nRead == nReadBytes && nReadBytes <= nRequiredBytes ) {
		eResult = decodeBufferedReport( pStorage, nReadBytes );
	}
	if ( pStorage != szLocal ) {
		m_bReportBusy = false;
	}
	return eResult;
}

SIRWindowResult SIRNativeInputDriverRawInput::processDeviceChange( WPARAM wParam, LPARAM lParam ) noexcept
{
	const HANDLE hNative = reinterpret_cast<HANDLE>( lParam );
	if ( wParam == GIDC_REMOVAL ) {
		SIRRawDevice *pDevice = findDevice( hNative );
		if ( pDevice == nullptr ) {
			return SIRWindowResult::Ok;
		}
		pDevice->bPendingRemoval = true;
		if ( pDevice->nType == RIM_TYPEHID && m_pHidDeviceSink != nullptr ) {
			m_pHidDeviceSink( m_pHidDeviceUserData, hNative );
		}
		const SIRWindowResult eResult = releaseDeviceState( *pDevice );
		if ( eResult != SIRWindowResult::Ok ) {
			return eResult;
		}
		const SIRWindowResult eDisconnected = publishDeviceChange( *pDevice, false );
		if ( eDisconnected == SIRWindowResult::Ok ) {
			*pDevice = SIRRawDevice{};
		}
		return eDisconnected;
	}
	if ( wParam != GIDC_ARRIVAL ) {
		return SIRWindowResult::Unsupported;
	}
	RID_DEVICE_INFO info{};
	info.cbSize = sizeof( info );
	UINT nBytes = sizeof( info );
	if ( GetRawInputDeviceInfoW( hNative, RIDI_DEVICEINFO, &info, &nBytes ) == static_cast<UINT>( -1 ) ) {
		return SIRWindowResult::NativeFailure;
	}
	return acquireDevice( hNative, info.dwType ) != nullptr ? SIRWindowResult::Ok : SIRWindowResult::Busy;
}

SIRWindowResult SIRNativeInputDriverRawInput::releaseDeviceState( SIRRawDevice& rDevice ) noexcept
{
	if ( rDevice.nType == RIM_TYPEKEYBOARD ) {
		for ( uint32_t nKey = 0; nKey < 256; ++nKey ) {
			if ( !rDevice.bKeysDown[nKey] ) {
				continue;
			}
			RAWKEYBOARD key{};
			key.VKey = static_cast<USHORT>( nKey );
			key.MakeCode = rDevice.nScanCodes[nKey];
			key.Flags = RI_KEY_BREAK | ( rDevice.bExtended[nKey] ? RI_KEY_E0 : 0 );
			const SIRWindowResult eResult = consumeKeyboard( rDevice, key );
			if ( eResult != SIRWindowResult::Ok ) {
				return eResult;
			}
		}
	}
	if ( rDevice.nType == RIM_TYPEMOUSE ) {
		const SIRMouseButton szButtons[] = { SIRMouseButton::Left, SIRMouseButton::Right, SIRMouseButton::Middle, SIRMouseButton::X1, SIRMouseButton::X2 };
		for ( uint32_t iButton = 0; iButton < 5; ++iButton ) {
			if ( ( rDevice.nButtons & SIRMouseButtonMask( szButtons[iButton] ) ) == 0 ) {
				continue;
			}
			const SIRWindowResult eResult = publishMouseButton( rDevice, szButtons[iButton], false, SIRRawPointerPosition{} );
			if ( eResult != SIRWindowResult::Ok ) {
				return eResult;
			}
		}
	}
	rDevice.bAbsoluteValid = false;
	return SIRWindowResult::Ok;
}

SIRWin32InputMessageResult SIRNativeInputDriverRawInput::handleWindowMessage( const MSG& rMessage ) noexcept
{
	SIRWin32InputMessageResult result{};
	if ( m_hWindow == nullptr || rMessage.hwnd != m_hWindow ) {
		return result;
	}
	if ( rMessage.message == WM_INPUT ) {
		result.status = processNativeInput( reinterpret_cast<HRAWINPUT>( rMessage.lParam ) );
		if ( result.status != SIRWindowResult::Ok && result.status != SIRWindowResult::Stopped ) {
			m_bReleasePending = true; // Recover held controls after a lost report.
		}
		// RIM_INPUT requires DefWindowProcW cleanup, regardless of decoding status.
		result.handled = GET_RAWINPUT_CODE_WPARAM( rMessage.wParam ) != RIM_INPUT;
		return result;
	}
	if ( rMessage.message == WM_INPUT_DEVICE_CHANGE ) {
		result.status = processDeviceChange( rMessage.wParam, rMessage.lParam );
		return result;
	}
	return result;
}
