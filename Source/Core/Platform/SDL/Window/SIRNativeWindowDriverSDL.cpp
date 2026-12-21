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

#include <Core/Platform/SDL/Window/SIRNativeWindowDriverSDL.h>
#include <Core/Platform/SDL/Input/SIRNativeInputDriverSDL.h>
#include <Core/Platform/Shared/System/SIRPlatformTime.h>
#include <SDL3/SDL.h>

#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>

SIRNativeWindowDriverSDL *SIRNativeWindowDriverSDL::s_pPumpOwner = nullptr;

SIRNativeWindowDriverSDL::SIRNativeWindowDriverSDL( SIRSPSCEventRing<SIREventData, 0>& rQueue ) noexcept
	: SIRNativeWindowDriver( rQueue ),
	  m_bRenderAttached( false )
{
}

SIRNativeWindowDriverSDL::~SIRNativeWindowDriverSDL() noexcept
{
	// Destruction is not a fallible operation: fail fast on a violated
	// owner-thread, rendering-retirement or event-read lifetime contract.
	if ( tryShutdown() != SIRWindowResult::Ok || hasOutstandingPayload() ) {
		abort();
	}
	if ( m_pInput ) {
		m_pInput->m_pOwner = nullptr;
	}
}

SIRWindowResult SIRNativeWindowDriverSDL::attachInputDriver( SIRNativeInputDriverSDL& rInput ) noexcept
{
	if ( m_nOwnerThread != 0 || m_pInput || rInput.m_pOwner ) {
		return SIRWindowResult::Busy;
	}
	if ( &m_EventQueue != &rInput.m_EventQueue ) {
		return SIRWindowResult::InvalidArgument;
	}
	m_pInput = &rInput;
	rInput.m_pOwner = this;
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRNativeWindowDriverSDL::detachInputDriver( void ) noexcept
{
	if ( m_nOwnerThread != 0 ) {
		return SIRWindowResult::Busy;
	}
	if ( m_pInput ) {
		m_pInput->m_pOwner = nullptr;
		m_pInput = nullptr;
	}
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRNativeWindowDriverSDL::initialize( void ) noexcept
{
	if ( !SDL_IsMainThread() ) {
		return SIRWindowResult::WrongThread;
	}
	if ( m_nOwnerThread != 0 || s_pPumpOwner || m_EventQueue.approximateCount() != 0 ) {
		return SIRWindowResult::Busy;
	}
	if ( m_EventQueue.isStopped() || !m_EventQueue.hasWriteCapacity() ) {
		return SIRWindowResult::NotReady;
	}
	SDL_SetMainReady();
	if ( !SDL_InitSubSystem( SDL_INIT_VIDEO ) ) {
		return SIRWindowResult::NativeFailure;
	}
	if ( m_pInput ) {
		const SIRWindowResult eResult = m_pInput->initialize();
		if ( eResult != SIRWindowResult::Ok ) {
			SDL_QuitSubSystem( SDL_INIT_VIDEO );
			return eResult;
		}
	}
	m_nOwnerThread = SDL_GetCurrentThreadID();
	s_pPumpOwner = this;
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRNativeWindowDriverSDL::checkWindow( void ) const noexcept
{
	if ( m_nOwnerThread == 0 ) {
		return SIRWindowResult::NotReady;
	}
	if ( m_nOwnerThread != SDL_GetCurrentThreadID() ) {
		return SIRWindowResult::WrongThread;
	}
	return m_pWindow ? SIRWindowResult::Ok : SIRWindowResult::InvalidHandle;
}

SDL_Window *SIRNativeWindowDriverSDL::getNativeWindow( void ) const noexcept
{
	return checkWindow() == SIRWindowResult::Ok ? m_pWindow : nullptr;
}

void *SIRNativeWindowDriverSDL::getNativeWin32Handle( void ) const noexcept
{
	if ( checkWindow() != SIRWindowResult::Ok ) {
		return nullptr;
	}
	return SDL_GetPointerProperty( SDL_GetWindowProperties( m_pWindow ), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr );
}

uint32_t SIRNativeWindowDriverSDL::getWindowId( void ) const noexcept
{
	return checkWindow() == SIRWindowResult::Ok ? m_nWindowId : 0;
}

float SIRNativeWindowDriverSDL::getDisplayScale( void ) const noexcept
{
	return checkWindow() == SIRWindowResult::Ok ? SDL_GetWindowDisplayScale( m_pWindow ) : 0.0F;
}

SIRWindowResult SIRNativeWindowDriverSDL::getFramebufferSize( uint32_t& rnWidth, uint32_t& rnHeight ) const noexcept
{
	const SIRWindowResult eResult = checkWindow();
	if ( eResult != SIRWindowResult::Ok ) {
		return eResult;
	}
	int32_t nWidth = 0;
	int32_t nHeight = 0;
	if ( !SDL_GetWindowSizeInPixels( m_pWindow, &nWidth, &nHeight ) || nWidth < 0 || nHeight < 0 ) {
		return SIRWindowResult::NativeFailure;
	}
	rnWidth = static_cast<uint32_t>( nWidth );
	rnHeight = static_cast<uint32_t>( nHeight );
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRNativeWindowDriverSDL::setGraphics( SIRSDLWindowGraphics eGraphics ) noexcept
{
	if ( m_nOwnerThread != 0 && m_nOwnerThread != SDL_GetCurrentThreadID() ) {
		return SIRWindowResult::WrongThread;
	}
	if ( m_pWindow ) {
		return SIRWindowResult::Busy;
	}
	if ( eGraphics != SIRSDLWindowGraphics::Native && eGraphics != SIRSDLWindowGraphics::OpenGL && eGraphics != SIRSDLWindowGraphics::Vulkan ) {
		return SIRWindowResult::InvalidArgument;
	}
	m_eGraphics = eGraphics;
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRNativeWindowDriverSDL::createWindow( const SIRNativeWindowConfiguration& rConfig ) noexcept
{
	if ( m_nOwnerThread == 0 ) {
		return SIRWindowResult::NotReady;
	}
	if ( m_nOwnerThread != SDL_GetCurrentThreadID() ) {
		return SIRWindowResult::WrongThread;
	}
	if ( m_pWindow ) {
		return SIRWindowResult::Busy;
	}
	if ( rConfig.nWidth == 0 || rConfig.nHeight == 0 || rConfig.nWidth > INT32_MAX ) {
		return SIRWindowResult::InvalidArgument;
	}
	if ( rConfig.nHeight > INT32_MAX || rConfig.nPositionX > INT32_MAX || rConfig.nPositionY > INT32_MAX ) {
		return SIRWindowResult::InvalidArgument;
	}
	SDL_WindowFlags nFlags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN;
	if ( m_eGraphics == SIRSDLWindowGraphics::OpenGL ) {
		nFlags |= SDL_WINDOW_OPENGL;
	} else if ( m_eGraphics == SIRSDLWindowGraphics::Vulkan ) {
		nFlags |= SDL_WINDOW_VULKAN;
	}
	SDL_Window *pWindow = SDL_CreateWindow( rConfig.szName.cStr(), static_cast<int32_t>( rConfig.nWidth ), static_cast<int32_t>( rConfig.nHeight ), nFlags );
	if ( !pWindow ) {
		return SIRWindowResult::NativeFailure;
	}
	// Wayland may reject positioning; positioning is advisory during creation.
	SDL_SetWindowPosition( pWindow, static_cast<int32_t>( rConfig.nPositionX ), static_cast<int32_t>( rConfig.nPositionY ) );
	if ( !SDL_ShowWindow( pWindow ) ) {
		SDL_DestroyWindow( pWindow );
		return SIRWindowResult::NativeFailure;
	}
	m_pWindow = pWindow;
	m_nWindowId = SDL_GetWindowID( pWindow );
	if ( m_pInput ) {
		m_pInput->m_pWindow = pWindow;
	}
	return SIRWindowResult::Ok;
}

SIRWindowResult SIRNativeWindowDriverSDL::setTitle( const char *pszTitle ) noexcept
{
	const SIRWindowResult eResult = checkWindow();
	if ( eResult != SIRWindowResult::Ok ) {
		return eResult;
	}
	if ( !pszTitle ) {
		return SIRWindowResult::InvalidArgument;
	}
	uint32_t nBytes = 0;
	while ( nBytes <= MAX_NATIVE_WINDOW_NAME_LENGTH && pszTitle[nBytes] != '\0' ) {
		++nBytes;
	}
	if ( nBytes > MAX_NATIVE_WINDOW_NAME_LENGTH ) {
		return SIRWindowResult::InvalidArgument;
	}
	return SDL_SetWindowTitle( m_pWindow, pszTitle ) ? SIRWindowResult::Ok : SIRWindowResult::NativeFailure;
}

SIRWindowResult SIRNativeWindowDriverSDL::setPosition( uint32_t nX, uint32_t nY ) noexcept
{
	const SIRWindowResult eResult = checkWindow();
	if ( eResult != SIRWindowResult::Ok ) {
		return eResult;
	}
	if ( nX > INT32_MAX || nY > INT32_MAX ) {
		return SIRWindowResult::InvalidArgument;
	}
	return SDL_SetWindowPosition( m_pWindow, static_cast<int32_t>( nX ), static_cast<int32_t>( nY ) ) ? SIRWindowResult::Ok : SIRWindowResult::NativeFailure;
}

SIRWindowResult SIRNativeWindowDriverSDL::setSize( uint32_t nWidth, uint32_t nHeight ) noexcept
{
	const SIRWindowResult eResult = checkWindow();
	if ( eResult != SIRWindowResult::Ok ) {
		return eResult;
	}
	if ( nWidth == 0 || nHeight == 0 || nWidth > INT32_MAX ) {
		return SIRWindowResult::InvalidArgument;
	}
	if ( nHeight > INT32_MAX ) {
		return SIRWindowResult::InvalidArgument;
	}
	return SDL_SetWindowSize( m_pWindow, static_cast<int32_t>( nWidth ), static_cast<int32_t>( nHeight ) ) ? SIRWindowResult::Ok
																										   : SIRWindowResult::NativeFailure;
}

SIRNativeWindowDriverSDL::SIRPayloadSlot *SIRNativeWindowDriverSDL::findPayload( void ) noexcept
{
	const uint64_t nConsumed = m_EventQueue.getConsumedSequence();
	for ( uint32_t i = 0; i < PAYLOAD_CAPACITY; ++i ) {
		SIRPayloadSlot& rSlot = m_Payloads[i];
		// Modular sequence order, valid while outstanding depth is below 2^63.
		if ( !rSlot.bUsed || nConsumed - rSlot.nReleaseSequence < ( UINT64_C( 1 ) << 63U ) ) {
			rSlot.bUsed = false;
			return &rSlot;
		}
	}
	return nullptr;
}

bool SIRNativeWindowDriverSDL::ownsEvent( const SIREventData& rEvent ) const noexcept
{
	uint32_t nId = 0;
	if ( rEvent.type >= SIREventType::WindowShown && rEvent.type <= SIREventType::WindowHDRStateChanged ) {
		return m_pWindow && rEvent.window.windowId == m_nWindowId;
	}
	switch ( rEvent.type ) {
		case SIREventType::KeyDown:
		case SIREventType::KeyUp:
			nId = rEvent.key.windowId;
			break;
		case SIREventType::TextInput:
			nId = rEvent.text.windowId;
			break;
		case SIREventType::TextEditing:
			nId = rEvent.edit.windowId;
			break;
		case SIREventType::TextEditingCandidates:
			nId = rEvent.editCandidates.windowId;
			break;
		case SIREventType::ScreenKeyboardShown:
		case SIREventType::ScreenKeyboardHidden:
			nId = rEvent.window.windowId;
			break;
		case SIREventType::MouseMotion:
			nId = rEvent.motion.windowId;
			break;
		case SIREventType::MouseButtonDown:
		case SIREventType::MouseButtonUp:
			nId = rEvent.button.windowId;
			break;
		case SIREventType::MouseWheel:
			nId = rEvent.wheel.windowId;
			break;
		case SIREventType::FingerDown:
		case SIREventType::FingerUp:
		case SIREventType::FingerMotion:
		case SIREventType::FingerCanceled:
			nId = rEvent.tfinger.windowId;
			break;
		case SIREventType::PinchBegin:
		case SIREventType::PinchUpdate:
		case SIREventType::PinchEnd:
			nId = rEvent.pinch.windowId;
			break;
		case SIREventType::DropFile:
		case SIREventType::DropText:
		case SIREventType::DropBegin:
		case SIREventType::DropComplete:
		case SIREventType::DropPosition:
			nId = rEvent.drop.windowId;
			break;
		case SIREventType::PenProximityIn:
		case SIREventType::PenProximityOut:
		case SIREventType::PenDown:
		case SIREventType::PenUp:
		case SIREventType::PenButtonDown:
		case SIREventType::PenButtonUp:
		case SIREventType::PenMotion:
		case SIREventType::PenAxis:
			nId = rEvent.pen.windowId;
			break;
		default:
			return true;
	}
	return m_pWindow && ( nId == 0 || nId == m_nWindowId );
}

SIRWindowResult SIRNativeWindowDriverSDL::publish( const SIREventData& rEvent ) noexcept
{
	const SIREventEnqueueStatus eResult = m_EventQueue.tryEnqueue( rEvent );
	if ( eResult == SIREventEnqueueStatus::EventEnqueueOk ) {
		return SIRWindowResult::Ok;
	}
	return eResult == SIREventEnqueueStatus::EventEnqueueStopped ? SIRWindowResult::Stopped : SIRWindowResult::EventsLost;
}

SIRWindowResult SIRNativeWindowDriverSDL::pumpEvents( void ) noexcept
{
	if ( m_nOwnerThread == 0 ) {
		return SIRWindowResult::NotReady;
	}
	if ( m_nOwnerThread != SDL_GetCurrentThreadID() ) {
		return SIRWindowResult::WrongThread;
	}
	for ( uint32_t i = 0; i < PUMP_BUDGET; ++i ) {
		if ( m_EventQueue.isStopped() ) {
			return SIRWindowResult::Stopped;
		}
		// Never take a native event we cannot retain. Pointer-bearing events
		// can arrive at any position, so reserve a payload slot before polling.
		SIRPayloadSlot *pSlot = findPayload();
		if ( !pSlot || !m_EventQueue.hasWriteCapacity() ) {
			return SIRWindowResult::Busy;
		}
		SDL_Event event{};
		if ( !SDL_PollEvent( &event ) ) {
			return SIRWindowResult::Ok;
		}
		SIREventData output{};
		const SIRWindowResult eTranslation = SIRSDLEventTranslator::translate( event, output, &pSlot->Payload );
		if ( eTranslation == SIRWindowResult::Unsupported ) {
			continue;
		}
		if ( eTranslation != SIRWindowResult::Ok ) {
			return eTranslation;
		}
		if ( !ownsEvent( output ) ) {
			continue;
		}
		if ( m_pInput ) {
			const SIRWindowResult eInput = m_pInput->processEvent( output );
			if ( eInput == SIRWindowResult::Unsupported ) {
				continue;
			}
			if ( eInput != SIRWindowResult::Ok ) {
				return eInput;
			}
		}
		const SIRWindowResult eResult = publish( output );
		if ( eResult != SIRWindowResult::Ok ) {
			return eResult;
		}
		if ( SIRSDLEventTranslator::needsPayload( event ) ) {
			pSlot->nReleaseSequence = m_EventQueue.getPublishedSequence();
			pSlot->bUsed = true;
		}
	}
	return SIRWindowResult::Busy;
}

SIRWindowResult SIRNativeWindowDriverSDL::destroyWindow( void ) noexcept
{
	const SIRWindowResult eResult = checkWindow();
	if ( eResult != SIRWindowResult::Ok ) {
		return eResult;
	}
	if ( m_bRenderAttached ) {
		return SIRWindowResult::Busy;
	}
	if ( !m_EventQueue.hasWriteCapacity() ) {
		return m_EventQueue.isStopped() ? SIRWindowResult::Stopped : SIRWindowResult::Busy;
	}
	const uint32_t nId = m_nWindowId;
	SDL_DestroyWindow( m_pWindow );
	m_pWindow = nullptr;
	m_nWindowId = 0;
	if ( m_pInput ) {
		m_pInput->m_pWindow = nullptr;
		m_pInput->releaseInput();
	}
	SIREventData event{};
	event.type = SIREventType::WindowDestroyed;
	event.timestamp = SIRPlatformTime::getMonotonicNanoseconds();
	event.window = { nId, 0, 0 };
	return publish( event );
}

bool SIRNativeWindowDriverSDL::hasOutstandingPayload( void ) const noexcept
{
	const uint64_t nConsumed = m_EventQueue.getConsumedSequence();
	for ( uint32_t i = 0; i < PAYLOAD_CAPACITY; ++i ) {
		const SIRPayloadSlot& rSlot = m_Payloads[i];
		if ( rSlot.bUsed && nConsumed - rSlot.nReleaseSequence >= ( UINT64_C( 1 ) << 63U ) ) {
			return true;
		}
	}
	return false;
}

SIRWindowResult SIRNativeWindowDriverSDL::tryShutdown( void ) noexcept
{
	if ( m_nOwnerThread == 0 ) {
		return SIRWindowResult::Ok;
	}
	if ( m_nOwnerThread != SDL_GetCurrentThreadID() ) {
		return SIRWindowResult::WrongThread;
	}
	if ( m_bRenderAttached ) {
		return SIRWindowResult::Busy;
	}
	if ( m_pInput ) {
		m_pInput->shutdown();
	}
	if ( m_pWindow ) {
		SDL_DestroyWindow( m_pWindow );
		m_pWindow = nullptr;
	}
	m_nWindowId = 0;
	m_nOwnerThread = 0;
	s_pPumpOwner = nullptr;
	SDL_QuitSubSystem( SDL_INIT_VIDEO );
	// Do not recycle payload blocks here: a consumer may still hold a lease.
	return SIRWindowResult::Ok;
}

void SIRNativeWindowDriverSDL::shutdown( void ) noexcept
{
	(void)tryShutdown();
}
