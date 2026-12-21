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

#include "SIRNativeInputDriverSDL.h"
#include <SDL3/SDL.h>

SIRNativeInputDriverSDL::SIRNativeInputDriverSDL( SIRSPSCEventRing<SIREventData, 0>& rQueue ) noexcept
	: SIRNativeInputDriver( rQueue )
{
}

SIRNativeInputDriverSDL::~SIRNativeInputDriverSDL() noexcept
{
	if ( m_pOwner || m_nOwnerThread != 0 ) {
		abort();
	}
}

SIRNativeInputBackend SIRNativeInputDriverSDL::getBackend( void ) const noexcept
{
	return SIRNativeInputBackend::Sdl;
}

bool SIRNativeInputDriverSDL::isOwnerThread( void ) const noexcept
{
	return m_nOwnerThread != 0 && m_nOwnerThread == SDL_GetCurrentThreadID();
}

bool SIRNativeInputDriverSDL::isKeyPressed( SIRKeycode eKey ) const noexcept
{
	if ( !isOwnerThread() || eKey == SIRKeycode::Unknown ) {
		return false;
	}
	const uint32_t iScan = static_cast<uint32_t>( SDL_GetScancodeFromKey( static_cast<SDL_Keycode>( eKey ), nullptr ) );
	if ( iScan < KEY_CAPACITY && m_Keys[iScan] == eKey ) {
		return true;
	}
	// Layout changes and modified keycodes need not map back to the same scan.
	for ( uint32_t i = 0; i < KEY_CAPACITY; ++i ) {
		if ( m_Keys[i] == eKey ) {
			return true;
		}
	}
	return false;
}

bool SIRNativeInputDriverSDL::isMouseButtonPressed( SIRMouseButton eButton ) const noexcept
{
	return isOwnerThread() && ( m_nMouseButtons & SIRMouseButtonMask( eButton ) ) != 0;
}

uint32_t SIRNativeInputDriverSDL::getControllerCount( void ) const noexcept
{
	return isOwnerThread() ? m_nControllerCount : 0;
}

void SIRNativeInputDriverSDL::pumpEvents( void ) noexcept
{
	// SDL_PollEvent already updates all SDL input devices. Never consume the
	// shared SDL event stream from this adapter.
}

SIRWindowResult SIRNativeInputDriverSDL::initialize( void ) noexcept
{
	if ( m_nOwnerThread != 0 ) {
		return SIRWindowResult::Busy;
	}
	if ( !SDL_InitSubSystem( SDL_INIT_GAMEPAD ) ) {
		return SIRWindowResult::NativeFailure;
	}
	m_nOwnerThread = SDL_GetCurrentThreadID();
	return SIRWindowResult::Ok;
}

void SIRNativeInputDriverSDL::releaseInput( void ) noexcept
{
	memset( m_Keys, 0, sizeof( m_Keys ) );
	m_nMouseButtons = 0;
}

void SIRNativeInputDriverSDL::closeController( SIRControllerSlot& rSlot ) noexcept
{
	if ( rSlot.pGamepad ) {
		SDL_CloseGamepad( rSlot.pGamepad );
	}
	if ( rSlot.pJoystick ) {
		SDL_CloseJoystick( rSlot.pJoystick );
	}
	rSlot = {};
	--m_nControllerCount;
}

void SIRNativeInputDriverSDL::shutdown( void ) noexcept
{
	if ( !isOwnerThread() ) {
		return;
	}
	for ( uint32_t i = 0; i < CONTROLLER_CAPACITY; ++i ) {
		if ( m_Controllers[i].nId != 0 ) {
			closeController( m_Controllers[i] );
		}
	}
	releaseInput();
	m_pWindow = nullptr;
	m_nOwnerThread = 0;
	SDL_QuitSubSystem( SDL_INIT_GAMEPAD );
}

SIRWindowResult SIRNativeInputDriverSDL::setRelativeMouseMode( bool bEnabled ) noexcept
{
	if ( !isOwnerThread() ) {
		return m_nOwnerThread == 0 ? SIRWindowResult::NotReady : SIRWindowResult::WrongThread;
	}
	if ( !m_pWindow ) {
		return SIRWindowResult::InvalidHandle;
	}
	return SDL_SetWindowRelativeMouseMode( m_pWindow, bEnabled ) ? SIRWindowResult::Ok : SIRWindowResult::NativeFailure;
}

SIRWindowResult SIRNativeInputDriverSDL::setTextInput( bool bEnabled ) noexcept
{
	if ( !isOwnerThread() ) {
		return m_nOwnerThread == 0 ? SIRWindowResult::NotReady : SIRWindowResult::WrongThread;
	}
	if ( !m_pWindow ) {
		return SIRWindowResult::InvalidHandle;
	}
	const bool bResult = bEnabled ? SDL_StartTextInput( m_pWindow ) : SDL_StopTextInput( m_pWindow );
	return bResult ? SIRWindowResult::Ok : SIRWindowResult::NativeFailure;
}

SIRNativeInputDriverSDL::SIRControllerSlot *SIRNativeInputDriverSDL::findController( uint32_t nId ) noexcept
{
	if ( nId == 0 ) {
		return nullptr;
	}
	for ( uint32_t i = 0; i < CONTROLLER_CAPACITY; ++i ) {
		if ( m_Controllers[i].nId == nId ) {
			return &m_Controllers[i];
		}
	}
	return nullptr;
}

SIRWindowResult SIRNativeInputDriverSDL::rumble( uint32_t nDevice, uint16_t nLow, uint16_t nHigh, uint32_t nMilliseconds ) noexcept
{
	if ( !isOwnerThread() ) {
		return m_nOwnerThread == 0 ? SIRWindowResult::NotReady : SIRWindowResult::WrongThread;
	}
	SIRControllerSlot *pSlot = findController( nDevice );
	if ( !pSlot ) {
		return SIRWindowResult::InvalidHandle;
	}
	const bool bResult =
		pSlot->pGamepad ? SDL_RumbleGamepad( pSlot->pGamepad, nLow, nHigh, nMilliseconds ) : SDL_RumbleJoystick( pSlot->pJoystick, nLow, nHigh, nMilliseconds );
	return bResult ? SIRWindowResult::Ok : SIRWindowResult::Unsupported;
}

SIRWindowResult SIRNativeInputDriverSDL::addController( SIREventData& rEvent, bool bMapped ) noexcept
{
	const uint32_t nId = bMapped ? rEvent.gdevice.deviceId : rEvent.jdevice.deviceId;
	if ( nId == 0 ) {
		return SIRWindowResult::EventsLost;
	}
	if ( !bMapped && SDL_IsGamepad( nId ) ) {
		// The corresponding GAMEPAD_ADDED event owns mapped devices.
		return SIRWindowResult::Unsupported;
	}
	SIRControllerSlot *pSlot = findController( nId );
	if ( pSlot && ( bMapped ? pSlot->pGamepad != nullptr : pSlot->pJoystick != nullptr ) ) {
		return SIRWindowResult::Unsupported;
	}
	if ( !pSlot ) {
		for ( uint32_t i = 0; i < CONTROLLER_CAPACITY; ++i ) {
			if ( m_Controllers[i].nId == 0 ) {
				pSlot = &m_Controllers[i];
				break;
			}
		}
	}
	if ( !pSlot ) {
		return SIRWindowResult::EventsLost;
	}
	if ( bMapped ) {
		pSlot->pGamepad = SDL_OpenGamepad( nId );
		if ( !pSlot->pGamepad ) {
			return SIRWindowResult::EventsLost;
		}
	} else {
		pSlot->pJoystick = SDL_OpenJoystick( nId );
		if ( !pSlot->pJoystick ) {
			return SIRWindowResult::EventsLost;
		}
	}
	if ( pSlot->nId == 0 ) {
		pSlot->nId = nId;
		++m_nControllerCount;
	}
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRNativeInputDriverSDL::processController( SIREventData& rEvent ) noexcept
{
	if ( rEvent.type == SIREventType::GamepadAdded || rEvent.type == SIREventType::JoystickAdded ) {
		return addController( rEvent, rEvent.type == SIREventType::GamepadAdded );
	}
	const bool bMapped = rEvent.type >= SIREventType::GamepadAxisMotion;
	uint32_t nId = 0;
	// Every controller payload begins with deviceId. Copy its object bytes,
	// rather than reading an inactive member of the event union.
	memcpy( &nId, reinterpret_cast<const uint8_t *>( &rEvent ) + offsetof( SIREventData, gdevice ), sizeof( nId ) );
	SIRControllerSlot *pSlot = findController( nId );
	if ( !pSlot || ( bMapped ? !pSlot->pGamepad : !pSlot->pJoystick ) ) {
		return SIRWindowResult::Unsupported;
	}
	if ( rEvent.type == SIREventType::GamepadRemoved ) {
		SDL_CloseGamepad( pSlot->pGamepad );
		pSlot->pGamepad = nullptr;
	} else if ( rEvent.type == SIREventType::JoystickRemoved ) {
		SDL_CloseJoystick( pSlot->pJoystick );
		pSlot->pJoystick = nullptr;
	}
	if ( !pSlot->pGamepad && !pSlot->pJoystick ) {
		pSlot->nId = 0;
		--m_nControllerCount;
	}
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRNativeInputDriverSDL::processEvent( SIREventData& rEvent ) noexcept
{
	if ( rEvent.type >= SIREventType::JoystickAxisMotion && rEvent.type <= SIREventType::GamepadSteamHandleUpdated ) {
		return processController( rEvent );
	}
	switch ( rEvent.type ) {
	case SIREventType::KeyDown:
	case SIREventType::KeyUp: {
		const uint32_t iKey = static_cast<uint32_t>( rEvent.key.scancode );
		if ( iKey != 0 && iKey < KEY_CAPACITY ) {
			m_Keys[iKey] = rEvent.key.down ? rEvent.key.keycode : SIRKeycode::Unknown;
		}
		break;
	}
	case SIREventType::MouseButtonDown:
		m_nMouseButtons |= SIRMouseButtonMask( rEvent.button.button );
		break;
	case SIREventType::MouseButtonUp:
		m_nMouseButtons &= ~SIRMouseButtonMask( rEvent.button.button );
		break;
	case SIREventType::MouseMotion:
		m_nMouseButtons = rEvent.motion.buttonState;
		break;
	case SIREventType::WindowFocusLost:
	case SIREventType::WindowDestroyed:
	case SIREventType::DidEnterBackground:
	case SIREventType::KeyboardRemoved:
		// Aggregate state is conservative on loss of a keyboard or focus.
		releaseInput();
		break;
	case SIREventType::MouseRemoved:
		m_nMouseButtons = 0;
		break;
	default:
		break;
	}
	return SIRWindowResult::Ok;
}
