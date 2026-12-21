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

#include <Core/Platform/Shared/Window/SIRWindowApplication.h>
#if defined( SIR_PLATFORM_SDL_AVAILABLE ) && SIR_PLATFORM_SDL_AVAILABLE
#include <Core/Platform/SDL/Window/SIRNativeWindowDriverSDL.h>
#include <Core/Platform/SDL/Input/SIRNativeInputDriverSDL.h>
#endif
#include <Core/Platform/Headless/SIRWindowDriverHeadless.h>
#if defined( SIR_WINDOW_X11_AVAILABLE ) && SIR_WINDOW_X11_AVAILABLE
#include <Core/Platform/Linux/Window/SIRNativeWindowDriverX11.h>
#endif
#include <Core/Platform/Shared/Threading/SIRThread.h>

SIRWindowResult SIRWindowApplication::run( SIRWindowBackendPreference ePreference, bool& rbStarted ) noexcept
{
	rbStarted = false;

	SIREventData szEvents[512]{};
	SIRSPSCEventRing<SIREventData, 0> queue;
	if ( !queue.bindStorage( SIRSpan<SIREventData>( szEvents, 512 ) ) ) {
		return SIRWindowResult::NotReady;
	}

	SIRWindowDriverHeadless headless( queue );
	SIRWindowDriverCandidates candidates{ nullptr, nullptr, &headless, false };
#if defined( SIR_PLATFORM_SDL_AVAILABLE ) && SIR_PLATFORM_SDL_AVAILABLE
	SIRNativeInputDriverSDL input( queue );
	SIRNativeWindowDriverSDL window( queue );
	candidates.pSDL = &window;
	if ( window.attachInputDriver( input ) != SIRWindowResult::Ok ) {
		return SIRWindowResult::InvalidArgument;
	}
#endif
#if defined( SIR_WINDOW_X11_AVAILABLE ) && SIR_WINDOW_X11_AVAILABLE
	SIRNativeWindowDriverX11 native( queue );
	candidates.pNative = &native;
#endif
#if defined( SIR_PREFER_NATIVE_WINDOW ) && SIR_PREFER_NATIVE_WINDOW
	candidates.bPreferNative = true;
#endif
	SIRFixedString<MAX_NATIVE_WINDOW_NAME_LENGTH> title;
	if ( !title.tryAssign( SIRStringView( "SIREngine" ) ) ) {
		return SIRWindowResult::InvalidArgument;
	}

	const SIRNativeWindowConfiguration config{ SIRFixedString<MAX_NATIVE_WINDOW_NAME_LENGTH>( title ), 0, 0, 1280, 720, 1.0F };
	SIRNativeWindowDriver *pSelected = nullptr;
	SIRWindowResult eResult = SIRWindowDriverSelection::open( candidates, ePreference, config, pSelected );
	if ( eResult != SIRWindowResult::Ok ) {
		return eResult;
	}

	rbStarted = true;
	bool bRunning = ePreference != SIRWindowBackendPreference::Headless;
	while ( bRunning ) {
		eResult = pSelected->pumpEvents();
		SIREventReadSpan<SIREventData> first{};
		SIREventReadSpan<SIREventData> second{};
		const uint32_t nCount = queue.acquireReadSpans( first, second );
		const SIREventReadSpan<SIREventData> szSpans[] = { first, second };
		for ( uint32_t i = 0; i < 2; ++i ) {
			for ( uint32_t j = 0; j < szSpans[i].nCount; ++j ) {
				const SIREventType eType = szSpans[i].pData[j].type;
				if ( eType == SIREventType::Quit || eType == SIREventType::WindowCloseRequested || eType == SIREventType::WindowDestroyed ) {
					bRunning = false;
				}
			}
		}
		if ( nCount != 0 ) {
			if ( !queue.commitRead( nCount ) ) {
				eResult = SIRWindowResult::EventsLost;
				break;
			}
		}
		if ( eResult != SIRWindowResult::Ok && eResult != SIRWindowResult::Busy ) {
			break;
		}
		if ( nCount == 0 ) {
			SIRThread::sleepThread( 1 );
		}
	}

	pSelected->shutdown();
	return eResult == SIRWindowResult::Busy ? SIRWindowResult::Ok : eResult;
}
