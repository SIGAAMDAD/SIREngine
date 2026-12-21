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

#include <Core/Platform/Shared/Window/SIRWindowDriverSelection.h>

SIRWindowResult SIRWindowDriverSelection::tryOpen( SIRNativeWindowDriver *pDriver, const SIRNativeWindowConfiguration& rConfig, bool bHeadless ) noexcept
{
	if ( !pDriver ) {
		return SIRWindowResult::Unsupported;
	}
	if ( pDriver->m_EventQueue.approximateCount() != 0 || pDriver->m_EventQueue.isStopped() ) {
		return SIRWindowResult::Busy;
	}
	const uint64_t nSequence = pDriver->m_EventQueue.getPublishedSequence();
	SIRWindowResult eResult = pDriver->initialize();
	if ( eResult == SIRWindowResult::NativeFailure || eResult == SIRWindowResult::NotReady || eResult == SIRWindowResult::Unsupported ) {
		pDriver->shutdown();
	}
	if ( eResult == SIRWindowResult::Ok && !bHeadless ) {
		eResult = pDriver->createWindow( rConfig );
		if ( eResult != SIRWindowResult::Ok ) {
			pDriver->shutdown();
		}
	}
	if ( eResult != SIRWindowResult::Ok && pDriver->m_EventQueue.getPublishedSequence() != nSequence ) {
		return SIRWindowResult::EventsLost;
	}
	return eResult;
}

SIRWindowResult SIRWindowDriverSelection::open( const SIRWindowDriverCandidates& rCandidates,
	SIRWindowBackendPreference ePreference,
	const SIRNativeWindowConfiguration& rConfig,
	SIRNativeWindowDriver *& rpSelected ) noexcept
{
	rpSelected = nullptr;
	SIRNativeWindowDriver *pFirst = nullptr;
	SIRNativeWindowDriver *pFallback = nullptr;
	switch ( ePreference ) {
	case SIRWindowBackendPreference::Sdl:
		pFirst = rCandidates.pSDL;
		break;
	case SIRWindowBackendPreference::Native:
		pFirst = rCandidates.pNative;
		break;
	case SIRWindowBackendPreference::Headless:
		pFirst = rCandidates.pHeadless;
		break;
	case SIRWindowBackendPreference::Auto:
		pFirst = rCandidates.bPreferNative ? rCandidates.pNative : rCandidates.pSDL;
		pFallback = rCandidates.bPreferNative ? rCandidates.pSDL : rCandidates.pNative;
		break;
	default:
		return SIRWindowResult::InvalidArgument;
	}
	if ( pFirst && pFallback && &pFirst->m_EventQueue != &pFallback->m_EventQueue ) {
		return SIRWindowResult::InvalidArgument;
	}
	SIRWindowResult eResult = tryOpen( pFirst, rConfig, ePreference == SIRWindowBackendPreference::Headless );
	if ( eResult == SIRWindowResult::Ok ) {
		rpSelected = pFirst;
		return eResult;
	}
	if ( !pFallback || pFallback == pFirst ) {
		return eResult;
	}
	if ( eResult != SIRWindowResult::NativeFailure && eResult != SIRWindowResult::Unsupported && eResult != SIRWindowResult::NotReady ) {
		return eResult;
	}
	eResult = tryOpen( pFallback, rConfig, false );
	if ( eResult == SIRWindowResult::Ok ) {
		rpSelected = pFallback;
	}
	return eResult;
}
