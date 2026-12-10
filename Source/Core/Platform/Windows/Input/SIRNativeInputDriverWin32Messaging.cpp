#include <Core/Platform/Shared/System/SIRPlatformTime.h>
#include <Core/Platform/Windows/Input/SIRNativeInputDriverWin32Messaging.h>
#include <windowsx.h>
#include <imm.h>

static uint64_t getEventTimestamp( void ) noexcept
{
	return SIRPlatformTime::getMonotonicNanoseconds();
}

static uint8_t resolveVirtualKey( uint8_t nVirtualKey, uint16_t nScanCode, bool bExtended ) noexcept
{
	switch ( nVirtualKey ) {
	case VK_SHIFT:
		return nScanCode == 0x36 ? VK_RSHIFT : VK_LSHIFT;
	case VK_CONTROL:
		return bExtended ? VK_RCONTROL : VK_LCONTROL;
	case VK_MENU:
		return bExtended ? VK_RMENU : VK_LMENU;
	default:
		return nVirtualKey;
	}
}

static SIRKeycode mapVirtualKey( uint8_t nVirtualKey, uint16_t nScanCode, bool bExtended ) noexcept
{
	nVirtualKey = resolveVirtualKey( nVirtualKey, nScanCode, bExtended );
	if ( !bExtended ) {
		switch ( nVirtualKey ) {
		case VK_PRIOR:
			return SIRKeycode::Keypad9;
		case VK_NEXT:
			return SIRKeycode::Keypad3;
		case VK_END:
			return SIRKeycode::Keypad1;
		case VK_HOME:
			return SIRKeycode::Keypad7;
		case VK_LEFT:
			return SIRKeycode::Keypad4;
		case VK_RIGHT:
			return SIRKeycode::Keypad6;
		case VK_UP:
			return SIRKeycode::Keypad8;
		case VK_DOWN:
			return SIRKeycode::Keypad2;
		case VK_INSERT:
			return SIRKeycode::Keypad0;
		case VK_DELETE:
			return SIRKeycode::KeypadPeriod;
		default:
			break;
		}
	}
	switch ( nVirtualKey ) {
	case VK_LSHIFT:
		return SIRKeycode::LeftShift;
	case VK_RSHIFT:
		return SIRKeycode::RightShift;
	case VK_LCONTROL:
		return SIRKeycode::LeftCtrl;
	case VK_RCONTROL:
		return SIRKeycode::RightCtrl;
	case VK_LMENU:
		return SIRKeycode::LeftAlt;
	case VK_RMENU:
		return SIRKeycode::RightAlt;
	case VK_LWIN:
		return SIRKeycode::LeftGUI;
	case VK_RWIN:
		return SIRKeycode::RightGUI;
	case VK_CAPITAL:
		return SIRKeycode::CapsLock;
	case VK_NUMLOCK:
		return SIRKeycode::NumLockClear;
	case VK_SCROLL:
		return SIRKeycode::ScrollLock;
	case VK_PRIOR:
		return SIRKeycode::PageUp;
	case VK_NEXT:
		return SIRKeycode::PageDown;
	case VK_END:
		return SIRKeycode::End;
	case VK_HOME:
		return SIRKeycode::Home;
	case VK_LEFT:
		return SIRKeycode::Left;
	case VK_RIGHT:
		return SIRKeycode::Right;
	case VK_UP:
		return SIRKeycode::Up;
	case VK_DOWN:
		return SIRKeycode::Down;
	case VK_INSERT:
		return SIRKeycode::Insert;
	case VK_DELETE:
		return SIRKeycode::Delete;
	case VK_BACK:
		return SIRKeycode::Backspace;
	case VK_TAB:
		return SIRKeycode::Tab;
	case VK_RETURN:
		return bExtended ? SIRKeycode::KeypadEnter : SIRKeycode::Return;
	case VK_ESCAPE:
		return SIRKeycode::Escape;
	case VK_SPACE:
		return SIRKeycode::Space;
	case VK_SNAPSHOT:
		return SIRKeycode::PrintScreen;
	case VK_PAUSE:
		return SIRKeycode::Pause;
	case VK_F1:
		return SIRKeycode::F1;
	case VK_F2:
		return SIRKeycode::F2;
	case VK_F3:
		return SIRKeycode::F3;
	case VK_F4:
		return SIRKeycode::F4;
	case VK_F5:
		return SIRKeycode::F5;
	case VK_F6:
		return SIRKeycode::F6;
	case VK_F7:
		return SIRKeycode::F7;
	case VK_F8:
		return SIRKeycode::F8;
	case VK_F9:
		return SIRKeycode::F9;
	case VK_F10:
		return SIRKeycode::F10;
	case VK_F11:
		return SIRKeycode::F11;
	case VK_F12:
		return SIRKeycode::F12;
	case VK_F13:
		return SIRKeycode::F13;
	case VK_F14:
		return SIRKeycode::F14;
	case VK_F15:
		return SIRKeycode::F15;
	case VK_F16:
		return SIRKeycode::F16;
	case VK_F17:
		return SIRKeycode::F17;
	case VK_F18:
		return SIRKeycode::F18;
	case VK_F19:
		return SIRKeycode::F19;
	case VK_F20:
		return SIRKeycode::F20;
	case VK_F21:
		return SIRKeycode::F21;
	case VK_F22:
		return SIRKeycode::F22;
	case VK_F23:
		return SIRKeycode::F23;
	case VK_F24:
		return SIRKeycode::F24;
	default:
		break;
	}
	if ( nVirtualKey >= '0' && nVirtualKey <= '9' ) {
		return static_cast<SIRKeycode>( nVirtualKey );
	}
	if ( nVirtualKey >= 'A' && nVirtualKey <= 'Z' ) {
		return static_cast<SIRKeycode>( nVirtualKey + 0x20 );
	}
	return SIRKeycode::Unknown;
}

static SIRScancode mapScanCode( uint16_t nScanCode, bool bExtended ) noexcept
{
	if ( bExtended ) {
		switch ( nScanCode ) {
		case 0x1C:
			return SIRScancode::KeypadEnter;
		case 0x1D:
			return SIRScancode::RightCtrl;
		case 0x35:
			return SIRScancode::KeypadDivide;
		case 0x38:
			return SIRScancode::RightAlt;
		case 0x47:
			return SIRScancode::Home;
		case 0x48:
			return SIRScancode::Up;
		case 0x49:
			return SIRScancode::PageUp;
		case 0x4B:
			return SIRScancode::Left;
		case 0x4D:
			return SIRScancode::Right;
		case 0x4F:
			return SIRScancode::End;
		case 0x50:
			return SIRScancode::Down;
		case 0x51:
			return SIRScancode::PageDown;
		case 0x52:
			return SIRScancode::Insert;
		case 0x53:
			return SIRScancode::Delete;
		case 0x5B:
			return SIRScancode::LeftGUI;
		case 0x5C:
			return SIRScancode::RightGUI;
		default:
			return SIRScancode::Unknown;
		}
	}
	switch ( nScanCode ) {
	case 0x01:
		return SIRScancode::Escape;
	case 0x02:
		return SIRScancode::Num1;
	case 0x03:
		return SIRScancode::Num2;
	case 0x04:
		return SIRScancode::Num3;
	case 0x05:
		return SIRScancode::Num4;
	case 0x06:
		return SIRScancode::Num5;
	case 0x07:
		return SIRScancode::Num6;
	case 0x08:
		return SIRScancode::Num7;
	case 0x09:
		return SIRScancode::Num8;
	case 0x0A:
		return SIRScancode::Num9;
	case 0x0B:
		return SIRScancode::Num0;
	case 0x0C:
		return SIRScancode::Minus;
	case 0x0D:
		return SIRScancode::Equals;
	case 0x0E:
		return SIRScancode::Backspace;
	case 0x0F:
		return SIRScancode::Tab;
	case 0x10:
		return SIRScancode::Q;
	case 0x11:
		return SIRScancode::W;
	case 0x12:
		return SIRScancode::E;
	case 0x13:
		return SIRScancode::R;
	case 0x14:
		return SIRScancode::T;
	case 0x15:
		return SIRScancode::Y;
	case 0x16:
		return SIRScancode::U;
	case 0x17:
		return SIRScancode::I;
	case 0x18:
		return SIRScancode::O;
	case 0x19:
		return SIRScancode::P;
	case 0x1A:
		return SIRScancode::LeftBracket;
	case 0x1B:
		return SIRScancode::RightBracket;
	case 0x1C:
		return SIRScancode::Return;
	case 0x1D:
		return SIRScancode::LeftCtrl;
	case 0x1E:
		return SIRScancode::A;
	case 0x1F:
		return SIRScancode::S;
	case 0x20:
		return SIRScancode::D;
	case 0x21:
		return SIRScancode::F;
	case 0x22:
		return SIRScancode::G;
	case 0x23:
		return SIRScancode::H;
	case 0x24:
		return SIRScancode::J;
	case 0x25:
		return SIRScancode::K;
	case 0x26:
		return SIRScancode::L;
	case 0x2A:
		return SIRScancode::LeftShift;
	case 0x2C:
		return SIRScancode::Z;
	case 0x2D:
		return SIRScancode::X;
	case 0x2E:
		return SIRScancode::C;
	case 0x2F:
		return SIRScancode::V;
	case 0x30:
		return SIRScancode::B;
	case 0x31:
		return SIRScancode::N;
	case 0x32:
		return SIRScancode::M;
	case 0x36:
		return SIRScancode::RightShift;
	case 0x38:
		return SIRScancode::LeftAlt;
	case 0x39:
		return SIRScancode::Space;
	case 0x3B:
		return SIRScancode::F1;
	case 0x3C:
		return SIRScancode::F2;
	case 0x3D:
		return SIRScancode::F3;
	case 0x3E:
		return SIRScancode::F4;
	case 0x3F:
		return SIRScancode::F5;
	case 0x40:
		return SIRScancode::F6;
	case 0x41:
		return SIRScancode::F7;
	case 0x42:
		return SIRScancode::F8;
	case 0x43:
		return SIRScancode::F9;
	case 0x44:
		return SIRScancode::F10;
	case 0x45:
		return SIRScancode::NumLockClear;
	case 0x47:
		return SIRScancode::Keypad7;
	case 0x48:
		return SIRScancode::Keypad8;
	case 0x49:
		return SIRScancode::Keypad9;
	case 0x4A:
		return SIRScancode::KeypadMinus;
	case 0x4B:
		return SIRScancode::Keypad4;
	case 0x4C:
		return SIRScancode::Keypad5;
	case 0x4D:
		return SIRScancode::Keypad6;
	case 0x4E:
		return SIRScancode::KeypadPlus;
	case 0x4F:
		return SIRScancode::Keypad1;
	case 0x50:
		return SIRScancode::Keypad2;
	case 0x51:
		return SIRScancode::Keypad3;
	case 0x52:
		return SIRScancode::Keypad0;
	case 0x53:
		return SIRScancode::KeypadPeriod;
	case 0x57:
		return SIRScancode::F11;
	case 0x58:
		return SIRScancode::F12;
	default:
		return SIRScancode::Unknown;
	}
}

uint8_t SIRNativeInputDriverWin32Messaging::resolveNativeVirtualKey( uint8_t nVirtualKey, uint16_t nScanCode, bool bExtended ) noexcept
{
	return resolveVirtualKey( nVirtualKey, nScanCode, bExtended );
}

SIRKeycode SIRNativeInputDriverWin32Messaging::mapNativeKey( uint8_t nVirtualKey, uint16_t nScanCode, bool bExtended ) noexcept
{
	return mapVirtualKey( nVirtualKey, nScanCode, bExtended );
}

SIRScancode SIRNativeInputDriverWin32Messaging::mapNativeScanCode( uint16_t nScanCode, bool bExtended ) noexcept
{
	return mapScanCode( nScanCode, bExtended );
}

SIRNativeInputDriverWin32Messaging::SIRNativeInputDriverWin32Messaging( SIRNativeEventPublisherWin32& eventPublisher ) noexcept
	: SIRNativeInputDriverWin32Message( eventPublisher.eventQueue() ),
	  m_EventPublisher( eventPublisher )
{
}

SIRNativeInputBackend SIRNativeInputDriverWin32Messaging::getBackend( void ) const noexcept
{
	return SIRNativeInputBackend::Win32;
}

void SIRNativeInputDriverWin32Messaging::pumpEvents( void ) noexcept
{
	const SIRWindowResult eResult = m_EventPublisher.flushPendingEvents();
	if ( m_bFocusReleasePending && eResult == SIRWindowResult::Ok ) {
		const bool bWasFocused = m_bFocused;
		onFocusLost( m_nFocusLostWindowId );
		if ( bWasFocused && !m_bFocusReleasePending ) {
			onFocusGained( m_nWindowId );
		}
	}
}

bool SIRNativeInputDriverWin32Messaging::isKeyPressed( SIRKeycode eKey ) const noexcept
{
	if ( eKey == SIRKeycode::Unknown ) {
		return false;
	}
	for ( uint32_t nVirtualKey = 0; nVirtualKey < 256; ++nVirtualKey ) {
		const SIRKeycode eMapped = mapVirtualKey( static_cast<uint8_t>( nVirtualKey ), m_nKeyScanCodes[nVirtualKey], m_bExtendedKeysDown[nVirtualKey] );
		if ( eMapped == eKey && m_bKeysDown[nVirtualKey] ) {
			return true;
		}
	}
	return false;
}

bool SIRNativeInputDriverWin32Messaging::isMouseButtonPressed( SIRMouseButton eButton ) const noexcept
{
	const uint32_t nMask = SIRMouseButtonMask( eButton );
	return nMask != 0 && ( m_nMouseButtonState & nMask ) != 0;
}

SIRWindowResult SIRNativeInputDriverWin32Messaging::publishKeyEvent( const MSG& rMessage, bool bDown, bool bRepeat ) noexcept
{
	const uint16_t nScanCode = static_cast<uint16_t>( ( static_cast<uintptr_t>( rMessage.lParam ) >> 16 ) & 0xFFu );
	const bool bExtended = ( ( static_cast<uintptr_t>( rMessage.lParam ) >> 24 ) & 1u ) != 0;
	const uint8_t nVirtualKey = static_cast<uint8_t>( rMessage.wParam & 0xFFu );
	const uint8_t nResolvedKey = resolveVirtualKey( nVirtualKey, nScanCode, bExtended );
	SIREventData event{};
	event.type = bDown ? SIREventType::KeyDown : SIREventType::KeyUp;
	event.timestamp = getEventTimestamp();
	event.key.windowId = m_nWindowId;
	event.key.deviceId = 0;
	event.key.keycode = mapVirtualKey( nVirtualKey, nScanCode, bExtended );
	event.key.scancode = mapScanCode( nScanCode, bExtended );
	event.key.nativeScancode = static_cast<uint16_t>( nScanCode | ( bExtended ? 0x8000u : 0u ) );
	event.key.down = bDown;
	event.key.repeat = bRepeat;

	const bool bLeftShift = nResolvedKey == VK_LSHIFT ? bDown : m_bKeysDown[VK_LSHIFT];
	const bool bRightShift = nResolvedKey == VK_RSHIFT ? bDown : m_bKeysDown[VK_RSHIFT];
	const bool bLeftCtrl = nResolvedKey == VK_LCONTROL ? bDown : m_bKeysDown[VK_LCONTROL];
	const bool bRightCtrl = nResolvedKey == VK_RCONTROL ? bDown : m_bKeysDown[VK_RCONTROL];
	const bool bLeftAlt = nResolvedKey == VK_LMENU ? bDown : m_bKeysDown[VK_LMENU];
	const bool bRightAlt = nResolvedKey == VK_RMENU ? bDown : m_bKeysDown[VK_RMENU];
	const bool bLeftGui = nResolvedKey == VK_LWIN ? bDown : m_bKeysDown[VK_LWIN];
	const bool bRightGui = nResolvedKey == VK_RWIN ? bDown : m_bKeysDown[VK_RWIN];
	if ( bLeftShift )
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::LeftShift;
	if ( bRightShift )
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::RightShift;
	if ( bLeftCtrl )
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::LeftCtrl;
	if ( bRightCtrl )
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::RightCtrl;
	if ( bLeftAlt )
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::LeftAlt;
	if ( bRightAlt )
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::RightAlt;
	if ( bLeftGui )
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::LeftGUI;
	if ( bRightGui )
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::RightGUI;
	if ( ( GetKeyState( VK_CAPITAL ) & 1 ) != 0 )
		event.key.modifiers = event.key.modifiers | SIRKeyModifier::CapsLock;

	const SIRWindowResult eResult = m_EventPublisher.publish( event );
	if ( eResult != SIRWindowResult::Ok && eResult != SIRWindowResult::Stopped ) {
		m_bFocusReleasePending = true;
		m_nFocusLostWindowId = m_nWindowId;
	}
	if ( eResult == SIRWindowResult::Ok && nResolvedKey < 256 ) {
		m_bKeysDown[nResolvedKey] = bDown;
		m_nKeyScanCodes[nResolvedKey] = bDown ? nScanCode : 0;
		m_bExtendedKeysDown[nResolvedKey] = bDown && bExtended;
	}
	return eResult;
}

SIRWindowResult SIRNativeInputDriverWin32Messaging::handleKeyEvent( const MSG& rMessage, bool bDown ) noexcept
{
	const bool bRepeat = bDown && ( static_cast<uintptr_t>( rMessage.lParam ) & ( uintptr_t( 1 ) << 30 ) ) != 0;
	return publishKeyEvent( rMessage, bDown, bRepeat );
}

SIRWindowResult SIRNativeInputDriverWin32Messaging::handleMouseMoveEvent( const MSG& rMessage ) noexcept
{
	const float fX = static_cast<float>( GET_X_LPARAM( rMessage.lParam ) );
	const float fY = static_cast<float>( GET_Y_LPARAM( rMessage.lParam ) );
	SIREventData event{};
	event.type = SIREventType::MouseMotion;
	event.timestamp = getEventTimestamp();
	event.motion.windowId = m_nWindowId;
	event.motion.deviceId = 0;
	event.motion.buttonState = m_nMouseButtonState;
	event.motion.x = fX;
	event.motion.y = fY;
	event.motion.deltaX = m_bMousePositionValid ? fX - m_fMouseX : 0.0F;
	event.motion.deltaY = m_bMousePositionValid ? fY - m_fMouseY : 0.0F;
	const SIRWindowResult eResult = m_EventPublisher.publish( event );
	if ( eResult != SIRWindowResult::Ok && eResult != SIRWindowResult::Stopped ) {
		m_bFocusReleasePending = true;
		m_nFocusLostWindowId = m_nWindowId;
	}
	if ( eResult == SIRWindowResult::Ok ) {
		m_fMouseX = fX;
		m_fMouseY = fY;
		m_bMousePositionValid = true;
	}
	return eResult;
}

SIRWindowResult SIRNativeInputDriverWin32Messaging::publishMouseButtonEvent( const MSG& rMessage, SIRMouseButton eButton, bool bDown ) noexcept
{
	SIREventData event{};
	event.type = bDown ? SIREventType::MouseButtonDown : SIREventType::MouseButtonUp;
	event.timestamp = getEventTimestamp();
	event.button.windowId = m_nWindowId;
	event.button.deviceId = 0;
	event.button.button = eButton;
	event.button.down = bDown;
	event.button.clicks = 1;
	event.button.x = static_cast<float>( GET_X_LPARAM( rMessage.lParam ) );
	event.button.y = static_cast<float>( GET_Y_LPARAM( rMessage.lParam ) );
	const SIRWindowResult eResult = m_EventPublisher.publish( event );
	if ( eResult != SIRWindowResult::Ok && eResult != SIRWindowResult::Stopped ) {
		m_bFocusReleasePending = true;
		m_nFocusLostWindowId = m_nWindowId;
	}
	if ( eResult == SIRWindowResult::Ok ) {
		const uint32_t nMask = SIRMouseButtonMask( eButton );
		m_nMouseButtonState = bDown ? m_nMouseButtonState | nMask : m_nMouseButtonState & ~nMask;
	}
	return eResult;
}

SIRWindowResult SIRNativeInputDriverWin32Messaging::handleMouseButtonEvent( const MSG& rMessage, SIRMouseButton eButton, bool bDown ) noexcept
{
	return publishMouseButtonEvent( rMessage, eButton, bDown );
}

SIRWindowResult SIRNativeInputDriverWin32Messaging::handleMouseWheelEvent( const MSG& rMessage, bool bHorizontal ) noexcept
{
	const int16_t nDelta = static_cast<int16_t>( HIWORD( rMessage.wParam ) );
	SIREventData event{};
	event.type = SIREventType::MouseWheel;
	event.timestamp = getEventTimestamp();
	event.wheel.windowId = m_nWindowId;
	event.wheel.deviceId = 0;
	event.wheel.direction = SIRMouseWheelDirection::Normal;
	event.wheel.x = bHorizontal ? static_cast<float>( nDelta ) / static_cast<float>( WHEEL_DELTA ) : 0.0F;
	event.wheel.y = bHorizontal ? 0.0F : static_cast<float>( nDelta ) / static_cast<float>( WHEEL_DELTA );
	event.wheel.integerX = bHorizontal ? nDelta / WHEEL_DELTA : 0;
	event.wheel.integerY = bHorizontal ? 0 : nDelta / WHEEL_DELTA;
	POINT point{ GET_X_LPARAM( rMessage.lParam ), GET_Y_LPARAM( rMessage.lParam ) };
	static_cast<void>( ScreenToClient( rMessage.hwnd, &point ) );
	event.wheel.mouseX = static_cast<float>( point.x );
	event.wheel.mouseY = static_cast<float>( point.y );
	return m_EventPublisher.publish( event );
}

SIRWin32InputMessageResult SIRNativeInputDriverWin32Messaging::handleWindowMessage( const MSG& rMessage ) noexcept
{
	SIRWin32InputMessageResult result{};
	const bool bPhysical = m_bPhysicalInputEnabled;
	switch ( rMessage.message ) {
	case WM_KEYDOWN:
	case WM_KEYUP:
		result.handled = true;
		result.status = bPhysical ? handleKeyEvent( rMessage, rMessage.message == WM_KEYDOWN ) : SIRWindowResult::Ok;
		return result;
	case WM_SYSKEYDOWN:
	case WM_SYSKEYUP:
		if ( bPhysical ) {
			result.status = handleKeyEvent( rMessage, rMessage.message == WM_SYSKEYDOWN );
		}
		// Alt+F4 and other system combinations must retain default handling.
		return result;
	case WM_MOUSEMOVE:
		result.status = bPhysical ? handleMouseMoveEvent( rMessage ) : SIRWindowResult::Ok;
		result.handled = true;
		return result;
	case WM_LBUTTONDOWN:
	case WM_LBUTTONUP:
	case WM_MBUTTONDOWN:
	case WM_MBUTTONUP:
	case WM_RBUTTONDOWN:
	case WM_RBUTTONUP:
	case WM_XBUTTONDOWN:
	case WM_XBUTTONUP: {
		SIRMouseButton eButton = SIRMouseButton::Unknown;
		switch ( rMessage.message ) {
		case WM_LBUTTONDOWN:
		case WM_LBUTTONUP:
			eButton = SIRMouseButton::Left;
			break;
		case WM_RBUTTONDOWN:
		case WM_RBUTTONUP:
			eButton = SIRMouseButton::Right;
			break;
		case WM_MBUTTONDOWN:
		case WM_MBUTTONUP:
			eButton = SIRMouseButton::Middle;
			break;
		default: {
			const UINT nButton = GET_XBUTTON_WPARAM( rMessage.wParam );
			eButton = nButton == XBUTTON1 ? SIRMouseButton::X1 : nButton == XBUTTON2 ? SIRMouseButton::X2 : SIRMouseButton::Unknown;
			break;
		}
		}
		if ( eButton == SIRMouseButton::Unknown ) {
			return result;
		}
		const bool bDown = rMessage.message == WM_LBUTTONDOWN || rMessage.message == WM_RBUTTONDOWN || rMessage.message == WM_MBUTTONDOWN ||
						   rMessage.message == WM_XBUTTONDOWN;
		result.status = bPhysical ? handleMouseButtonEvent( rMessage, eButton, bDown ) : SIRWindowResult::Ok;
		result.handled = true;
		result.result = ( rMessage.message == WM_XBUTTONUP || rMessage.message == WM_XBUTTONDOWN ) ? TRUE : 0;
		return result;
	}
	case WM_MOUSEWHEEL:
	case WM_MOUSEHWHEEL:
		result.status = bPhysical ? handleMouseWheelEvent( rMessage, rMessage.message == WM_MOUSEHWHEEL ) : SIRWindowResult::Ok;
		result.handled = true;
		return result;
	case WM_CHAR:
	case WM_SYSCHAR:
		if ( m_bTextEnabled ) {
			appendUtf16( static_cast<uint16_t>( rMessage.wParam ) );
		}
		result.status = SIRWindowResult::Ok;
		result.handled = rMessage.message == WM_CHAR;
		return result;
	case WM_UNICHAR:
		if ( rMessage.wParam == UNICODE_NOCHAR ) {
			result.status = SIRWindowResult::Ok;
			result.handled = true;
			result.result = TRUE;
			return result;
		}
		if ( m_bTextEnabled ) {
			appendCodepoint( static_cast<uint32_t>( rMessage.wParam ) );
		}
		result.status = SIRWindowResult::Ok;
		result.handled = true;
		return result;
	case WM_IME_STARTCOMPOSITION:
	case WM_IME_ENDCOMPOSITION:
		m_nPreeditCount = 0;
		m_nPreeditCaret = 0;
		return result; // IME window/default UI remains owned by Windows.
	case WM_IME_COMPOSITION:
		if ( m_bTextEnabled && ( rMessage.lParam & GCS_COMPSTR ) != 0 ) {
			updatePreedit( rMessage.hwnd );
		}
		return result;
	case WM_SETCURSOR:
		if ( m_eCursorMode != SIRWin32CursorMode::Free && LOWORD( rMessage.lParam ) == HTCLIENT ) {
			SetCursor( nullptr );
			result.status = SIRWindowResult::Ok;
			result.handled = true;
			result.result = TRUE;
		}
		return result;
	case WM_SIZE:
	case WM_MOVE:
		if ( m_bCursorCaptured ) {
			static_cast<void>( updateCursorCapture() );
		}
		return result;
	default:
		return result;
	}
}

void SIRNativeInputDriverWin32Messaging::onFocusLost( uint32_t nWindowId ) noexcept
{
	if ( nWindowId != m_nWindowId ) {
		return;
	}
	m_bFocused = false;
	m_nPreeditCount = 0;
	m_nPendingHighSurrogate = 0;
	static_cast<void>( updateCursorCapture() );
	m_nFocusLostWindowId = nWindowId;
	for ( uint32_t nVirtualKey = 0; nVirtualKey < 256; ++nVirtualKey ) {
		if ( !m_bKeysDown[nVirtualKey] )
			continue;
		uint16_t nScanCode = 0;
		const bool bExtended = m_bExtendedKeysDown[nVirtualKey];
		nScanCode = m_nKeyScanCodes[nVirtualKey];
		const SIRKeycode eKey = mapVirtualKey( static_cast<uint8_t>( nVirtualKey ), nScanCode, bExtended );
		if ( nScanCode == 0 && ( eKey == SIRKeycode::LeftCtrl || eKey == SIRKeycode::RightCtrl ) )
			nScanCode = 0x1D;
		if ( nScanCode == 0 && ( eKey == SIRKeycode::LeftAlt || eKey == SIRKeycode::RightAlt ) )
			nScanCode = 0x38;
		MSG message{};
		message.hwnd = reinterpret_cast<HWND>( static_cast<uintptr_t>( nWindowId ) );
		message.message = WM_KEYUP;
		message.wParam = nVirtualKey;
		message.lParam = static_cast<LPARAM>( 0x80000000u | ( static_cast<uintptr_t>( bExtended ) << 24 ) | ( static_cast<uintptr_t>( nScanCode ) << 16 ) );
		static_cast<void>( handleKeyEvent( message, false ) );
	}
	for ( uint32_t nButton = static_cast<uint32_t>( SIRMouseButton::Left ); nButton <= static_cast<uint32_t>( SIRMouseButton::X2 ); ++nButton ) {
		const SIRMouseButton eButton = static_cast<SIRMouseButton>( nButton );
		if ( isMouseButtonPressed( eButton ) ) {
			MSG message{};
			message.hwnd = reinterpret_cast<HWND>( static_cast<uintptr_t>( nWindowId ) );
			message.lParam = MAKELPARAM( static_cast<short>( m_fMouseX ), static_cast<short>( m_fMouseY ) );
			static_cast<void>( publishMouseButtonEvent( message, eButton, false ) );
		}
	}
	m_bMousePositionValid = false;
	m_bFocusReleasePending = m_nMouseButtonState != 0;
	for ( uint32_t nVirtualKey = 0; nVirtualKey < 256; ++nVirtualKey ) {
		m_bFocusReleasePending = m_bFocusReleasePending || m_bKeysDown[nVirtualKey];
	}
}

SIRWindowResult SIRNativeInputDriverWin32Messaging::onWindowCreated( HWND hWindow, uint32_t nWindowId ) noexcept
{
	if ( hWindow == nullptr || m_hWindow != nullptr ) {
		return SIRWindowResult::InvalidArgument;
	}
	m_hWindow = hWindow;
	m_nWindowId = nWindowId;
	m_bFocused = GetFocus() == hWindow;
	return SIRWindowResult::Ok;
}

void SIRNativeInputDriverWin32Messaging::onWindowDestroyed( HWND hWindow, uint32_t nWindowId ) noexcept
{
	if ( m_hWindow != hWindow || m_nWindowId != nWindowId ) {
		return;
	}
	onFocusLost( nWindowId );
	m_eCursorMode = SIRWin32CursorMode::Free;
	static_cast<void>( updateCursorCapture() );
	m_hWindow = nullptr;
	m_nWindowId = 0;
	m_nCommittedCount = 0;
	m_nPreeditCount = 0;
	m_nPendingHighSurrogate = 0;
}

void SIRNativeInputDriverWin32Messaging::onFocusGained( uint32_t nWindowId ) noexcept
{
	if ( nWindowId != m_nWindowId ) {
		return;
	}
	m_bFocused = true;
	if ( m_eCursorMode == SIRWin32CursorMode::Captured ) {
		static_cast<void>( updateCursorCapture() );
	}
}

void SIRNativeInputDriverWin32Messaging::setPhysicalInputEnabled( bool bEnabled ) noexcept
{
	if ( m_bPhysicalInputEnabled == bEnabled ) {
		return;
	}
	// Changing the physical input source must not also remove text/cursor focus.
	const bool bWasFocused = m_bFocused;
	onFocusLost( m_nWindowId );
	m_bPhysicalInputEnabled = bEnabled;
	if ( bWasFocused ) {
		onFocusGained( m_nWindowId );
	}
}

bool SIRNativeInputDriverWin32Messaging::setTextEnabled( bool bEnabled ) noexcept
{
	m_bTextEnabled = bEnabled;
	if ( !bEnabled ) {
		m_nCommittedCount = 0;
		m_nPreeditCount = 0;
		m_nPendingHighSurrogate = 0;
	}
	return true;
}

void SIRNativeInputDriverWin32Messaging::appendCodepoint( uint32_t nCodepoint ) noexcept
{
	if ( nCodepoint > 0x10ffff || ( nCodepoint >= 0xd800 && nCodepoint <= 0xdfff ) ) {
		nCodepoint = 0xfffd;
	}
	if ( ( nCodepoint >= 32 || nCodepoint == 9 || nCodepoint == 10 || nCodepoint == 13 ) &&
		 m_nCommittedCount < sizeof( m_szCommitted ) / sizeof( m_szCommitted[0] ) ) {
		m_szCommitted[m_nCommittedCount++] = nCodepoint;
	}
}

void SIRNativeInputDriverWin32Messaging::appendUtf16( uint16_t nUnit ) noexcept
{
	if ( nUnit >= 0xd800 && nUnit <= 0xdbff ) {
		if ( m_nPendingHighSurrogate != 0 ) {
			appendCodepoint( 0xfffd );
		}
		m_nPendingHighSurrogate = nUnit;
		return;
	}
	if ( nUnit >= 0xdc00 && nUnit <= 0xdfff && m_nPendingHighSurrogate != 0 ) {
		const uint32_t nCodepoint = 0x10000 + ( ( m_nPendingHighSurrogate - 0xd800 ) << 10 ) + nUnit - 0xdc00;
		m_nPendingHighSurrogate = 0;
		appendCodepoint( nCodepoint );
		return;
	}
	if ( m_nPendingHighSurrogate != 0 ) {
		appendCodepoint( 0xfffd );
		m_nPendingHighSurrogate = 0;
	}
	appendCodepoint( nUnit );
}

uint32_t SIRNativeInputDriverWin32Messaging::takeCommittedText( uint32_t *pCodepoints, uint32_t nCapacity ) noexcept
{
	if ( pCodepoints == nullptr || nCapacity == 0 ) {
		return 0;
	}
	const uint32_t nCount = nCapacity < m_nCommittedCount ? nCapacity : m_nCommittedCount;
	memcpy( pCodepoints, m_szCommitted, nCount * sizeof( uint32_t ) );
	m_nCommittedCount -= nCount;
	memmove( m_szCommitted, m_szCommitted + nCount, m_nCommittedCount * sizeof( uint32_t ) );
	return nCount;
}

uint32_t SIRNativeInputDriverWin32Messaging::copyPreeditText( uint32_t *pCodepoints, uint32_t nCapacity, uint32_t *pCaret ) const noexcept
{
	if ( pCaret != nullptr ) {
		*pCaret = m_nPreeditCaret;
	}
	if ( pCodepoints == nullptr || nCapacity == 0 ) {
		return m_nPreeditCount;
	}
	const uint32_t nCount = nCapacity < m_nPreeditCount ? nCapacity : m_nPreeditCount;
	memcpy( pCodepoints, m_szPreedit, nCount * sizeof( uint32_t ) );
	return nCount;
}

void SIRNativeInputDriverWin32Messaging::updatePreedit( HWND hWindow ) noexcept
{
	HIMC hContext = ImmGetContext( hWindow );
	if ( hContext == nullptr ) {
		return;
	}
	const LONG nLength = ImmGetCompositionStringW( hContext, GCS_COMPSTR, nullptr, 0 );
	constexpr LONG MAX_PREEDIT_BYTES = 256;
	if ( nLength < 0 || nLength > MAX_PREEDIT_BYTES || nLength % 2 != 0 ) {
		ImmReleaseContext( hWindow, hContext );
		return;
	}
	uint16_t szUnits[128] = {};
	const LONG nRead = nLength != 0 ? ImmGetCompositionStringW( hContext, GCS_COMPSTR, szUnits, nLength ) : 0;
	const LONG nCaretUnits = ImmGetCompositionStringW( hContext, GCS_CURSORPOS, nullptr, 0 );
	ImmReleaseContext( hWindow, hContext );
	if ( nRead != nLength ) {
		return;
	}

	m_nPreeditCount = 0;
	m_nPreeditCaret = 0;
	const uint32_t nUnits = static_cast<uint32_t>( nLength / 2 );
	const uint32_t nLimit = nCaretUnits < 0 ? 0 : static_cast<uint32_t>( nCaretUnits ) < nUnits ? static_cast<uint32_t>( nCaretUnits ) : nUnits;
	for ( uint32_t iUnit = 0; iUnit < nUnits; ++iUnit ) {
		const uint16_t nUnit = szUnits[iUnit];
		if ( iUnit < nLimit && ( nUnit < 0xdc00 || nUnit > 0xdfff ) ) {
			++m_nPreeditCaret;
		}
		if ( nUnit >= 0xd800 && nUnit <= 0xdbff && iUnit + 1 < nUnits && szUnits[iUnit + 1] >= 0xdc00 && szUnits[iUnit + 1] <= 0xdfff ) {
			m_szPreedit[m_nPreeditCount++] = 0x10000 + ( ( nUnit - 0xd800 ) << 10 ) + szUnits[++iUnit] - 0xdc00;
		} else if ( nUnit >= 0xd800 && nUnit <= 0xdfff ) {
			m_szPreedit[m_nPreeditCount++] = 0xfffd;
		} else {
			m_szPreedit[m_nPreeditCount++] = nUnit;
		}
	}
}

bool SIRNativeInputDriverWin32Messaging::updateCursorCapture( void ) noexcept
{
	if ( m_eCursorMode != SIRWin32CursorMode::Captured || !m_bFocused ) {
		if ( m_bCursorCaptured ) {
			ClipCursor( nullptr );
			m_bCursorCaptured = false;
		}
		return true;
	}
	if ( m_hWindow == nullptr ) {
		return false;
	}
	RECT bounds{};
	POINT origin{ 0, 0 };
	if ( !GetClientRect( m_hWindow, &bounds ) || !ClientToScreen( m_hWindow, &origin ) ) {
		return false;
	}
	OffsetRect( &bounds, origin.x, origin.y );
	if ( !ClipCursor( &bounds ) ) {
		return false;
	}
	m_bCursorCaptured = true;
	return true;
}

bool SIRNativeInputDriverWin32Messaging::setCursorMode( SIRWin32CursorMode eMode ) noexcept
{
	if ( eMode > SIRWin32CursorMode::Captured ) {
		return false;
	}
	m_eCursorMode = eMode;
	if ( !updateCursorCapture() ) {
		return false;
	}
	if ( m_eCursorMode != SIRWin32CursorMode::Free && m_bFocused ) {
		SetCursor( nullptr );
	}
	return true;
}
