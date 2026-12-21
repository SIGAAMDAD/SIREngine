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

#include <Core/Platform/SDL/Shared/SIRSDLEventTranslator.h>
#include <Core/Platform/Shared/System/SIRPlatformTime.h>
#include <SDL3/SDL.h>

static_assert( SDL_VERSION == SDL_VERSIONNUM( 3, 4, 22 ), "Verify SDL event mappings before updating SDL3" );

// Assert the complete event-ID subset used by this adapter. No binary cast of
// SDL_Event or any native event payload is performed.
static_assert( static_cast<uint32_t>( SIREventType::Quit ) == SDL_EVENT_QUIT );
static_assert( static_cast<uint32_t>( SIREventType::Terminating ) == SDL_EVENT_TERMINATING );
static_assert( static_cast<uint32_t>( SIREventType::LowMemory ) == SDL_EVENT_LOW_MEMORY );
static_assert( static_cast<uint32_t>( SIREventType::WillEnterBackground ) == SDL_EVENT_WILL_ENTER_BACKGROUND );
static_assert( static_cast<uint32_t>( SIREventType::DidEnterBackground ) == SDL_EVENT_DID_ENTER_BACKGROUND );
static_assert( static_cast<uint32_t>( SIREventType::WillEnterForeground ) == SDL_EVENT_WILL_ENTER_FOREGROUND );
static_assert( static_cast<uint32_t>( SIREventType::DidEnterForeground ) == SDL_EVENT_DID_ENTER_FOREGROUND );
static_assert( static_cast<uint32_t>( SIREventType::LocaleChanged ) == SDL_EVENT_LOCALE_CHANGED );
static_assert( static_cast<uint32_t>( SIREventType::SystemThemeChanged ) == SDL_EVENT_SYSTEM_THEME_CHANGED );
static_assert( static_cast<uint32_t>( SIREventType::DisplayOrientation ) == SDL_EVENT_DISPLAY_ORIENTATION );
static_assert( static_cast<uint32_t>( SIREventType::DisplayAdded ) == SDL_EVENT_DISPLAY_ADDED );
static_assert( static_cast<uint32_t>( SIREventType::DisplayRemoved ) == SDL_EVENT_DISPLAY_REMOVED );
static_assert( static_cast<uint32_t>( SIREventType::DisplayMoved ) == SDL_EVENT_DISPLAY_MOVED );
static_assert( static_cast<uint32_t>( SIREventType::DisplayDesktopModeChanged ) == SDL_EVENT_DISPLAY_DESKTOP_MODE_CHANGED );
static_assert( static_cast<uint32_t>( SIREventType::DisplayCurrentModeChanged ) == SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED );
static_assert( static_cast<uint32_t>( SIREventType::DisplayContentScaleChanged ) == SDL_EVENT_DISPLAY_CONTENT_SCALE_CHANGED );
static_assert( static_cast<uint32_t>( SIREventType::DisplayUsableBoundsChanged ) == SDL_EVENT_DISPLAY_USABLE_BOUNDS_CHANGED );
static_assert( static_cast<uint32_t>( SIREventType::WindowShown ) == SDL_EVENT_WINDOW_SHOWN );
static_assert( static_cast<uint32_t>( SIREventType::WindowHidden ) == SDL_EVENT_WINDOW_HIDDEN );
static_assert( static_cast<uint32_t>( SIREventType::WindowExposed ) == SDL_EVENT_WINDOW_EXPOSED );
static_assert( static_cast<uint32_t>( SIREventType::WindowMoved ) == SDL_EVENT_WINDOW_MOVED );
static_assert( static_cast<uint32_t>( SIREventType::WindowResized ) == SDL_EVENT_WINDOW_RESIZED );
static_assert( static_cast<uint32_t>( SIREventType::WindowPixelSizeChanged ) == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED );
static_assert( static_cast<uint32_t>( SIREventType::WindowMetalViewResized ) == SDL_EVENT_WINDOW_METAL_VIEW_RESIZED );
static_assert( static_cast<uint32_t>( SIREventType::WindowMinimized ) == SDL_EVENT_WINDOW_MINIMIZED );
static_assert( static_cast<uint32_t>( SIREventType::WindowMaximized ) == SDL_EVENT_WINDOW_MAXIMIZED );
static_assert( static_cast<uint32_t>( SIREventType::WindowRestored ) == SDL_EVENT_WINDOW_RESTORED );
static_assert( static_cast<uint32_t>( SIREventType::WindowMouseEnter ) == SDL_EVENT_WINDOW_MOUSE_ENTER );
static_assert( static_cast<uint32_t>( SIREventType::WindowMouseLeave ) == SDL_EVENT_WINDOW_MOUSE_LEAVE );
static_assert( static_cast<uint32_t>( SIREventType::WindowFocusGained ) == SDL_EVENT_WINDOW_FOCUS_GAINED );
static_assert( static_cast<uint32_t>( SIREventType::WindowFocusLost ) == SDL_EVENT_WINDOW_FOCUS_LOST );
static_assert( static_cast<uint32_t>( SIREventType::WindowCloseRequested ) == SDL_EVENT_WINDOW_CLOSE_REQUESTED );
static_assert( static_cast<uint32_t>( SIREventType::WindowHitTest ) == SDL_EVENT_WINDOW_HIT_TEST );
static_assert( static_cast<uint32_t>( SIREventType::WindowICCProfileChanged ) == SDL_EVENT_WINDOW_ICCPROF_CHANGED );
static_assert( static_cast<uint32_t>( SIREventType::WindowDisplayChanged ) == SDL_EVENT_WINDOW_DISPLAY_CHANGED );
static_assert( static_cast<uint32_t>( SIREventType::WindowDisplayScaleChanged ) == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED );
static_assert( static_cast<uint32_t>( SIREventType::WindowSafeAreaChanged ) == SDL_EVENT_WINDOW_SAFE_AREA_CHANGED );
static_assert( static_cast<uint32_t>( SIREventType::WindowOccluded ) == SDL_EVENT_WINDOW_OCCLUDED );
static_assert( static_cast<uint32_t>( SIREventType::WindowEnterFullscreen ) == SDL_EVENT_WINDOW_ENTER_FULLSCREEN );
static_assert( static_cast<uint32_t>( SIREventType::WindowLeaveFullscreen ) == SDL_EVENT_WINDOW_LEAVE_FULLSCREEN );
static_assert( static_cast<uint32_t>( SIREventType::WindowDestroyed ) == SDL_EVENT_WINDOW_DESTROYED );
static_assert( static_cast<uint32_t>( SIREventType::WindowHDRStateChanged ) == SDL_EVENT_WINDOW_HDR_STATE_CHANGED );
static_assert( static_cast<uint32_t>( SIREventType::KeyDown ) == SDL_EVENT_KEY_DOWN );
static_assert( static_cast<uint32_t>( SIREventType::KeyUp ) == SDL_EVENT_KEY_UP );
static_assert( static_cast<uint32_t>( SIREventType::TextEditing ) == SDL_EVENT_TEXT_EDITING );
static_assert( static_cast<uint32_t>( SIREventType::TextInput ) == SDL_EVENT_TEXT_INPUT );
static_assert( static_cast<uint32_t>( SIREventType::TextEditingCandidates ) == SDL_EVENT_TEXT_EDITING_CANDIDATES );
static_assert( static_cast<uint32_t>( SIREventType::KeyboardAdded ) == SDL_EVENT_KEYBOARD_ADDED );
static_assert( static_cast<uint32_t>( SIREventType::KeyboardRemoved ) == SDL_EVENT_KEYBOARD_REMOVED );
static_assert( static_cast<uint32_t>( SIREventType::MouseMotion ) == SDL_EVENT_MOUSE_MOTION );
static_assert( static_cast<uint32_t>( SIREventType::MouseButtonDown ) == SDL_EVENT_MOUSE_BUTTON_DOWN );
static_assert( static_cast<uint32_t>( SIREventType::MouseButtonUp ) == SDL_EVENT_MOUSE_BUTTON_UP );
static_assert( static_cast<uint32_t>( SIREventType::MouseWheel ) == SDL_EVENT_MOUSE_WHEEL );
static_assert( static_cast<uint32_t>( SIREventType::MouseAdded ) == SDL_EVENT_MOUSE_ADDED );
static_assert( static_cast<uint32_t>( SIREventType::MouseRemoved ) == SDL_EVENT_MOUSE_REMOVED );
static_assert( static_cast<uint32_t>( SIREventType::JoystickAxisMotion ) == SDL_EVENT_JOYSTICK_AXIS_MOTION );
static_assert( static_cast<uint32_t>( SIREventType::JoystickBallMotion ) == SDL_EVENT_JOYSTICK_BALL_MOTION );
static_assert( static_cast<uint32_t>( SIREventType::JoystickHatMotion ) == SDL_EVENT_JOYSTICK_HAT_MOTION );
static_assert( static_cast<uint32_t>( SIREventType::JoystickButtonDown ) == SDL_EVENT_JOYSTICK_BUTTON_DOWN );
static_assert( static_cast<uint32_t>( SIREventType::JoystickButtonUp ) == SDL_EVENT_JOYSTICK_BUTTON_UP );
static_assert( static_cast<uint32_t>( SIREventType::JoystickAdded ) == SDL_EVENT_JOYSTICK_ADDED );
static_assert( static_cast<uint32_t>( SIREventType::JoystickRemoved ) == SDL_EVENT_JOYSTICK_REMOVED );
static_assert( static_cast<uint32_t>( SIREventType::JoystickBatteryUpdated ) == SDL_EVENT_JOYSTICK_BATTERY_UPDATED );
static_assert( static_cast<uint32_t>( SIREventType::JoystickUpdateComplete ) == SDL_EVENT_JOYSTICK_UPDATE_COMPLETE );
static_assert( static_cast<uint32_t>( SIREventType::GamepadAxisMotion ) == SDL_EVENT_GAMEPAD_AXIS_MOTION );
static_assert( static_cast<uint32_t>( SIREventType::GamepadButtonDown ) == SDL_EVENT_GAMEPAD_BUTTON_DOWN );
static_assert( static_cast<uint32_t>( SIREventType::GamepadButtonUp ) == SDL_EVENT_GAMEPAD_BUTTON_UP );
static_assert( static_cast<uint32_t>( SIREventType::GamepadAdded ) == SDL_EVENT_GAMEPAD_ADDED );
static_assert( static_cast<uint32_t>( SIREventType::GamepadRemoved ) == SDL_EVENT_GAMEPAD_REMOVED );
static_assert( static_cast<uint32_t>( SIREventType::GamepadRemapped ) == SDL_EVENT_GAMEPAD_REMAPPED );
static_assert( static_cast<uint32_t>( SIREventType::GamepadTouchpadDown ) == SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN );
static_assert( static_cast<uint32_t>( SIREventType::GamepadTouchpadMotion ) == SDL_EVENT_GAMEPAD_TOUCHPAD_MOTION );
static_assert( static_cast<uint32_t>( SIREventType::GamepadTouchpadUp ) == SDL_EVENT_GAMEPAD_TOUCHPAD_UP );
static_assert( static_cast<uint32_t>( SIREventType::GamepadSensorUpdate ) == SDL_EVENT_GAMEPAD_SENSOR_UPDATE );
static_assert( static_cast<uint32_t>( SIREventType::GamepadUpdateComplete ) == SDL_EVENT_GAMEPAD_UPDATE_COMPLETE );
static_assert( static_cast<uint32_t>( SIREventType::GamepadSteamHandleUpdated ) == SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED );
static_assert( static_cast<uint32_t>( SIREventType::FingerDown ) == SDL_EVENT_FINGER_DOWN );
static_assert( static_cast<uint32_t>( SIREventType::FingerUp ) == SDL_EVENT_FINGER_UP );
static_assert( static_cast<uint32_t>( SIREventType::FingerMotion ) == SDL_EVENT_FINGER_MOTION );
static_assert( static_cast<uint32_t>( SIREventType::FingerCanceled ) == SDL_EVENT_FINGER_CANCELED );
static_assert( static_cast<uint32_t>( SIREventType::PinchBegin ) == SDL_EVENT_PINCH_BEGIN );
static_assert( static_cast<uint32_t>( SIREventType::PinchUpdate ) == SDL_EVENT_PINCH_UPDATE );
static_assert( static_cast<uint32_t>( SIREventType::PinchEnd ) == SDL_EVENT_PINCH_END );
static_assert( static_cast<uint32_t>( SIREventType::DropFile ) == SDL_EVENT_DROP_FILE );
static_assert( static_cast<uint32_t>( SIREventType::DropText ) == SDL_EVENT_DROP_TEXT );
static_assert( static_cast<uint32_t>( SIREventType::DropBegin ) == SDL_EVENT_DROP_BEGIN );
static_assert( static_cast<uint32_t>( SIREventType::DropComplete ) == SDL_EVENT_DROP_COMPLETE );
static_assert( static_cast<uint32_t>( SIREventType::DropPosition ) == SDL_EVENT_DROP_POSITION );
static_assert( static_cast<uint32_t>( SIREventType::PenProximityIn ) == SDL_EVENT_PEN_PROXIMITY_IN );
static_assert( static_cast<uint32_t>( SIREventType::PenProximityOut ) == SDL_EVENT_PEN_PROXIMITY_OUT );
static_assert( static_cast<uint32_t>( SIREventType::PenDown ) == SDL_EVENT_PEN_DOWN );
static_assert( static_cast<uint32_t>( SIREventType::PenUp ) == SDL_EVENT_PEN_UP );
static_assert( static_cast<uint32_t>( SIREventType::PenButtonDown ) == SDL_EVENT_PEN_BUTTON_DOWN );
static_assert( static_cast<uint32_t>( SIREventType::PenButtonUp ) == SDL_EVENT_PEN_BUTTON_UP );
static_assert( static_cast<uint32_t>( SIREventType::PenMotion ) == SDL_EVENT_PEN_MOTION );
static_assert( static_cast<uint32_t>( SIREventType::PenAxis ) == SDL_EVENT_PEN_AXIS );
static_assert( static_cast<uint32_t>( SIREventType::ScreenKeyboardShown ) == SDL_EVENT_SCREEN_KEYBOARD_SHOWN );
static_assert( static_cast<uint32_t>( SIREventType::ScreenKeyboardHidden ) == SDL_EVENT_SCREEN_KEYBOARD_HIDDEN );
static_assert( static_cast<uint32_t>( SIREventType::ClipboardUpdate ) == SDL_EVENT_CLIPBOARD_UPDATE );
static_assert( static_cast<uint32_t>( SIREventType::KeymapChanged ) == SDL_EVENT_KEYMAP_CHANGED );
static_assert( static_cast<uint32_t>( SIRScancode::A ) == SDL_SCANCODE_A );
static_assert( static_cast<uint32_t>( SIRScancode::Count ) == SDL_SCANCODE_COUNT );
static_assert( static_cast<uint32_t>( SIRKeycode::A ) == SDLK_A );
static_assert( static_cast<uint32_t>( SIRKeycode::F1 ) == SDLK_F1 );
static_assert( static_cast<uint16_t>( SIRKeyModifier::Ctrl ) == SDL_KMOD_CTRL );
static_assert( static_cast<uint16_t>( SIRKeyModifier::Shift ) == SDL_KMOD_SHIFT );
static_assert( static_cast<uint16_t>( SIRKeyModifier::Alt ) == SDL_KMOD_ALT );
static_assert( static_cast<uint16_t>( SIRKeyModifier::Gui ) == SDL_KMOD_GUI );
static_assert( static_cast<uint8_t>( SIRMouseButton::Left ) == SDL_BUTTON_LEFT );
static_assert( static_cast<uint8_t>( SIRMouseButton::Right ) == SDL_BUTTON_RIGHT );
static_assert( static_cast<uint8_t>( SIRGamepadButton::Count ) == SDL_GAMEPAD_BUTTON_COUNT );
static_assert( static_cast<uint8_t>( SIRGamepadButton::South ) == SDL_GAMEPAD_BUTTON_SOUTH );
static_assert( static_cast<uint8_t>( SIRGamepadButton::DPadLeft ) == SDL_GAMEPAD_BUTTON_DPAD_LEFT );
static_assert( static_cast<uint8_t>( SIRGamepadAxis::Count ) == SDL_GAMEPAD_AXIS_COUNT );
static_assert( static_cast<uint8_t>( SIRGamepadAxis::RightTrigger ) == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER );

bool SIRSDLEventTranslator::needsPayload( const SDL_Event& rEvent ) noexcept
{
	switch ( rEvent.type ) {
	case SDL_EVENT_TEXT_INPUT:
	case SDL_EVENT_TEXT_EDITING:
	case SDL_EVENT_TEXT_EDITING_CANDIDATES:
	case SDL_EVENT_CLIPBOARD_UPDATE:
	case SDL_EVENT_DROP_FILE:
	case SDL_EVENT_DROP_TEXT:
	case SDL_EVENT_DROP_BEGIN:
	case SDL_EVENT_DROP_COMPLETE:
	case SDL_EVENT_DROP_POSITION:
		return true;
	default:
		return false;
	}
}

bool SIRSDLEventTranslator::copyText( const char *pszSource, SIRSDLEventPayload& rPayload, const char *& rpText ) noexcept
{
	rpText = nullptr;
	if ( !pszSource ) {
		return true;
	}
	const uint32_t nRemaining = static_cast<uint32_t>( sizeof( rPayload.szText ) ) - rPayload.nUsed;
	uint32_t nBytes = 0;
	while ( nBytes < nRemaining && pszSource[nBytes] != '\0' ) {
		++nBytes;
	}
	if ( nBytes == nRemaining ) {
		return false;
	}
	char *pTarget = rPayload.szText + rPayload.nUsed;
	memcpy( pTarget, pszSource, nBytes + 1 );
	rPayload.nUsed += nBytes + 1;
	rpText = pTarget;
	return true;
}

bool SIRSDLEventTranslator::copyArray( const char *const *pSource, int32_t nCount, SIRSDLEventPayload& rPayload ) noexcept
{
	if ( nCount < 0 || nCount > 16 || ( nCount != 0 && !pSource ) ) {
		return false;
	}
	for ( int32_t i = 0; i < nCount; ++i ) {
		if ( !copyText( pSource[i], rPayload, rPayload.szPointers[i] ) ) {
			return false;
		}
	}
	return true;
}

SIRWindowResult SIRSDLEventTranslator::translatePayload( const SDL_Event& rEvent, SIREventData& rOutput, SIRSDLEventPayload& rPayload ) noexcept
{
	rPayload.nUsed = 0;
	switch ( rEvent.type ) {
	case SDL_EVENT_TEXT_INPUT:
		rOutput.text = { rEvent.text.windowID, nullptr };
		if ( !copyText( rEvent.text.text, rPayload, rOutput.text.text ) ) {
			return SIRWindowResult::EventsLost;
		}
		break;
	case SDL_EVENT_TEXT_EDITING:
		rOutput.edit = { rEvent.edit.windowID, nullptr, rEvent.edit.start, rEvent.edit.length };
		if ( !copyText( rEvent.edit.text, rPayload, rOutput.edit.text ) ) {
			return SIRWindowResult::EventsLost;
		}
		break;
	case SDL_EVENT_TEXT_EDITING_CANDIDATES:
		if ( !copyArray( rEvent.edit_candidates.candidates, rEvent.edit_candidates.num_candidates, rPayload ) ) {
			return SIRWindowResult::EventsLost;
		}
		rOutput.editCandidates = { rEvent.edit_candidates.windowID,
			rPayload.szPointers,
			rEvent.edit_candidates.num_candidates,
			rEvent.edit_candidates.selected_candidate,
			rEvent.edit_candidates.horizontal };
		break;
	case SDL_EVENT_CLIPBOARD_UPDATE:
		if ( !copyArray( rEvent.clipboard.mime_types, rEvent.clipboard.num_mime_types, rPayload ) ) {
			return SIRWindowResult::EventsLost;
		}
		rOutput.clipboard = { rEvent.clipboard.owner, rEvent.clipboard.num_mime_types, rPayload.szPointers };
		break;
	default:
		rOutput.drop = { rEvent.drop.windowID, rEvent.drop.x, rEvent.drop.y, nullptr, nullptr };
		if ( !copyText( rEvent.drop.source, rPayload, rOutput.drop.source ) || !copyText( rEvent.drop.data, rPayload, rOutput.drop.data ) ) {
			return SIRWindowResult::EventsLost;
		}
		break;
	}
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRSDLEventTranslator::translate( const SDL_Event& rEvent, SIREventData& rOutput, SIRSDLEventPayload *pPayload ) noexcept
{
	rOutput = {};
	rOutput.type = static_cast<SIREventType>( rEvent.type );
	const uint64_t nNow = SIRPlatformTime::getMonotonicNanoseconds();
	const uint64_t nTicks = SDL_GetTicksNS();
	const uint64_t nAge = rEvent.common.timestamp <= nTicks ? nTicks - rEvent.common.timestamp : 0;
	rOutput.timestamp = rEvent.common.timestamp != 0 && nAge <= nNow ? nNow - nAge : nNow;
	if ( rEvent.type >= SDL_EVENT_QUIT && rEvent.type <= SDL_EVENT_SYSTEM_THEME_CHANGED ) {
		return SIRWindowResult::Ok;
	}
	if ( rEvent.type >= SDL_EVENT_DISPLAY_FIRST && rEvent.type <= SDL_EVENT_DISPLAY_LAST ) {
		rOutput.display = { rEvent.display.displayID, rEvent.display.data1, rEvent.display.data2 };
		return SIRWindowResult::Ok;
	}
	if ( rEvent.type >= SDL_EVENT_WINDOW_FIRST && rEvent.type <= SDL_EVENT_WINDOW_LAST ) {
		rOutput.window = { rEvent.window.windowID, rEvent.window.data1, rEvent.window.data2 };
		return SIRWindowResult::Ok;
	}
	if ( needsPayload( rEvent ) ) {
		return pPayload ? translatePayload( rEvent, rOutput, *pPayload ) : SIRWindowResult::EventsLost;
	}
	if ( rEvent.type >= SDL_EVENT_JOYSTICK_AXIS_MOTION && rEvent.type <= SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED ) {
		return translateController( rEvent, rOutput );
	}
	if ( rEvent.type >= SDL_EVENT_PEN_PROXIMITY_IN && rEvent.type <= SDL_EVENT_PEN_AXIS ) {
		return translatePen( rEvent, rOutput );
	}
	return translateInput( rEvent, rOutput );
}

SIRWindowResult SIRSDLEventTranslator::translateInput( const SDL_Event& rEvent, SIREventData& rOutput ) noexcept
{
	switch ( rEvent.type ) {
	case SDL_EVENT_KEY_DOWN:
	case SDL_EVENT_KEY_UP:
		if ( static_cast<uint32_t>( rEvent.key.scancode ) >= static_cast<uint32_t>( SIRScancode::Count ) ) {
			return SIRWindowResult::Unsupported;
		}
		rOutput.key = { rEvent.key.windowID,
			rEvent.key.which,
			static_cast<SIRScancode>( rEvent.key.scancode ),
			static_cast<SIRKeycode>( rEvent.key.key ),
			static_cast<SIRKeyModifier>( rEvent.key.mod ),
			rEvent.key.raw,
			rEvent.key.down,
			rEvent.key.repeat };
		break;
	case SDL_EVENT_KEYMAP_CHANGED:
		break;
	case SDL_EVENT_KEYBOARD_ADDED:
	case SDL_EVENT_KEYBOARD_REMOVED:
		rOutput.kdevice = { rEvent.kdevice.which };
		break;
	case SDL_EVENT_SCREEN_KEYBOARD_SHOWN:
	case SDL_EVENT_SCREEN_KEYBOARD_HIDDEN:
		rOutput.window = { rEvent.window.windowID, 0, 0 };
		break;
	case SDL_EVENT_MOUSE_MOTION:
		rOutput.motion = {
			rEvent.motion.windowID, rEvent.motion.which, rEvent.motion.state, rEvent.motion.x, rEvent.motion.y, rEvent.motion.xrel, rEvent.motion.yrel };
		break;
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP:
		if ( rEvent.button.button == 0 || rEvent.button.button > 16 ) {
			return SIRWindowResult::Unsupported;
		}
		rOutput.button = { rEvent.button.windowID,
			rEvent.button.which,
			static_cast<SIRMouseButton>( rEvent.button.button ),
			rEvent.button.down,
			rEvent.button.clicks,
			0,
			rEvent.button.x,
			rEvent.button.y };
		break;
	case SDL_EVENT_MOUSE_WHEEL:
		rOutput.wheel = { rEvent.wheel.windowID,
			rEvent.wheel.which,
			rEvent.wheel.x,
			rEvent.wheel.y,
			static_cast<SIRMouseWheelDirection>( rEvent.wheel.direction ),
			rEvent.wheel.mouse_x,
			rEvent.wheel.mouse_y,
			rEvent.wheel.integer_x,
			rEvent.wheel.integer_y };
		break;
	case SDL_EVENT_MOUSE_ADDED:
	case SDL_EVENT_MOUSE_REMOVED:
		rOutput.mdevice = { rEvent.mdevice.which };
		break;
	case SDL_EVENT_FINGER_DOWN:
	case SDL_EVENT_FINGER_UP:
	case SDL_EVENT_FINGER_MOTION:
	case SDL_EVENT_FINGER_CANCELED:
		rOutput.tfinger = { rEvent.tfinger.touchID,
			rEvent.tfinger.fingerID,
			rEvent.tfinger.x,
			rEvent.tfinger.y,
			rEvent.tfinger.dx,
			rEvent.tfinger.dy,
			rEvent.tfinger.pressure,
			rEvent.tfinger.windowID };
		break;
	case SDL_EVENT_PINCH_BEGIN:
	case SDL_EVENT_PINCH_UPDATE:
	case SDL_EVENT_PINCH_END:
		rOutput.pinch = { rEvent.pinch.scale, rEvent.pinch.windowID, 0.0F, 0.0F, 0.0F, 0.0F };
		break;
	default:
		return SIRWindowResult::Unsupported;
	}
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRSDLEventTranslator::translateController( const SDL_Event& rEvent, SIREventData& rOutput ) noexcept
{
	switch ( rEvent.type ) {
	case SDL_EVENT_JOYSTICK_AXIS_MOTION:
		rOutput.jaxis = { rEvent.jaxis.which, rEvent.jaxis.axis, rEvent.jaxis.value };
		break;
	case SDL_EVENT_JOYSTICK_BALL_MOTION:
		rOutput.jball = { rEvent.jball.which, rEvent.jball.ball, rEvent.jball.xrel, rEvent.jball.yrel };
		break;
	case SDL_EVENT_JOYSTICK_HAT_MOTION:
		rOutput.jhat = { rEvent.jhat.which, rEvent.jhat.hat, rEvent.jhat.value };
		break;
	case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
	case SDL_EVENT_JOYSTICK_BUTTON_UP:
		rOutput.jbutton = { rEvent.jbutton.which, rEvent.jbutton.button, rEvent.jbutton.down };
		break;
	case SDL_EVENT_JOYSTICK_BATTERY_UPDATED:
		rOutput.jbattery = { rEvent.jbattery.which, static_cast<uint32_t>( rEvent.jbattery.state ), rEvent.jbattery.percent };
		break;
	case SDL_EVENT_JOYSTICK_ADDED:
	case SDL_EVENT_JOYSTICK_REMOVED:
	case SDL_EVENT_JOYSTICK_UPDATE_COMPLETE:
		rOutput.jdevice = { rEvent.jdevice.which };
		break;
	case SDL_EVENT_GAMEPAD_AXIS_MOTION:
		if ( rEvent.gaxis.axis >= static_cast<uint8_t>( SIRGamepadAxis::Count ) ) {
			return SIRWindowResult::Unsupported;
		}
		rOutput.gaxis = { rEvent.gaxis.which, rEvent.gaxis.axis, rEvent.gaxis.value };
		break;
	case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
	case SDL_EVENT_GAMEPAD_BUTTON_UP:
		if ( rEvent.gbutton.button >= static_cast<uint8_t>( SIRGamepadButton::Count ) ) {
			return SIRWindowResult::Unsupported;
		}
		rOutput.gbutton = { rEvent.gbutton.which, rEvent.gbutton.button, rEvent.gbutton.down };
		break;
	case SDL_EVENT_GAMEPAD_ADDED:
	case SDL_EVENT_GAMEPAD_REMOVED:
	case SDL_EVENT_GAMEPAD_REMAPPED:
	case SDL_EVENT_GAMEPAD_UPDATE_COMPLETE:
	case SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED:
		rOutput.gdevice = { rEvent.gdevice.which };
		break;
	case SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN:
	case SDL_EVENT_GAMEPAD_TOUCHPAD_MOTION:
	case SDL_EVENT_GAMEPAD_TOUCHPAD_UP:
		rOutput.gtouchpad = {
			rEvent.gtouchpad.which, rEvent.gtouchpad.touchpad, rEvent.gtouchpad.finger, rEvent.gtouchpad.x, rEvent.gtouchpad.y, rEvent.gtouchpad.pressure };
		break;
	case SDL_EVENT_GAMEPAD_SENSOR_UPDATE:
		rOutput.gsensor = { rEvent.gsensor.which,
			rEvent.gsensor.sensor,
			{ rEvent.gsensor.data[0], rEvent.gsensor.data[1], rEvent.gsensor.data[2] },
			rEvent.gsensor.sensor_timestamp };
		break;
	default:
		return SIRWindowResult::Unsupported;
	}
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRSDLEventTranslator::translatePen( const SDL_Event& rEvent, SIREventData& rOutput ) noexcept
{
	switch ( rEvent.type ) {
	case SDL_EVENT_PEN_PROXIMITY_IN:
	case SDL_EVENT_PEN_PROXIMITY_OUT:
		rOutput.pen = { rEvent.pproximity.windowID,
			rEvent.pproximity.which,
			rEvent.pproximity.pen_state,
			static_cast<uint32_t>( rEvent.pproximity.device_type ),
			0.0F,
			0.0F,
			0,
			0.0F,
			0,
			false,
			false };
		break;
	case SDL_EVENT_PEN_DOWN:
	case SDL_EVENT_PEN_UP:
		rOutput.pen = { rEvent.ptouch.windowID,
			rEvent.ptouch.which,
			rEvent.ptouch.pen_state,
			static_cast<uint32_t>( rEvent.ptouch.device_type ),
			rEvent.ptouch.x,
			rEvent.ptouch.y,
			0,
			0.0F,
			0,
			rEvent.ptouch.down,
			rEvent.ptouch.eraser };
		break;
	case SDL_EVENT_PEN_BUTTON_DOWN:
	case SDL_EVENT_PEN_BUTTON_UP:
		rOutput.pen = { rEvent.pbutton.windowID,
			rEvent.pbutton.which,
			rEvent.pbutton.pen_state,
			static_cast<uint32_t>( rEvent.pbutton.device_type ),
			rEvent.pbutton.x,
			rEvent.pbutton.y,
			0,
			0.0F,
			rEvent.pbutton.button,
			rEvent.pbutton.down,
			false };
		break;
	case SDL_EVENT_PEN_MOTION:
		rOutput.pen = { rEvent.pmotion.windowID,
			rEvent.pmotion.which,
			rEvent.pmotion.pen_state,
			static_cast<uint32_t>( rEvent.pmotion.device_type ),
			rEvent.pmotion.x,
			rEvent.pmotion.y,
			0,
			0.0F,
			0,
			false,
			false };
		break;
	case SDL_EVENT_PEN_AXIS:
		rOutput.pen = { rEvent.paxis.windowID,
			rEvent.paxis.which,
			rEvent.paxis.pen_state,
			static_cast<uint32_t>( rEvent.paxis.device_type ),
			rEvent.paxis.x,
			rEvent.paxis.y,
			static_cast<uint32_t>( rEvent.paxis.axis ),
			rEvent.paxis.value,
			0,
			false,
			false };
		break;
	default:
		return SIRWindowResult::Unsupported;
	}
	return SIRWindowResult::Ok;
}
