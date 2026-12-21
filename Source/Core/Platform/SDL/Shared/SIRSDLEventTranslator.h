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

#ifndef __SIR_SDL_EVENT_TRANSLATOR_H__
#define __SIR_SDL_EVENT_TRANSLATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/SIREventTypes.h>
#include <Core/Platform/Shared/Window/SIRWindowTypes.h>

union SDL_Event;

// Per-event bounded payload. The window driver retires this storage only
// after the consumer commits its read lease or returns from a drain callback.
struct SIRSDLEventPayload
{
	const char *szPointers[16];
	char szText[896];
	uint32_t nUsed;
};

class SIRSDLEventTranslator final
{
public:
	explicit SIRSDLEventTranslator( void ) noexcept = delete;
	explicit SIRSDLEventTranslator( const SIRSDLEventTranslator& ) noexcept = delete;
	explicit SIRSDLEventTranslator( SIRSDLEventTranslator&& ) noexcept = delete;
	~SIRSDLEventTranslator() noexcept = delete;

	SIRSDLEventTranslator& operator=( const SIRSDLEventTranslator& ) noexcept = delete;
	SIRSDLEventTranslator& operator=( SIRSDLEventTranslator&& ) noexcept = delete;

	[[nodiscard]] static bool needsPayload( const SDL_Event& rEvent ) noexcept;
	// Unsupported: unrelated SDL event; EventsLost: invalid/oversized payload.
	[[nodiscard]] static SIRWindowResult translate( const SDL_Event& rEvent, SIREventData& rOutput, SIRSDLEventPayload *pPayload ) noexcept;

private:
	[[nodiscard]] static bool copyText( const char *pszSource, SIRSDLEventPayload& rPayload, const char *& rpText ) noexcept;
	[[nodiscard]] static bool copyArray( const char *const *pSource, int32_t nCount, SIRSDLEventPayload& rPayload ) noexcept;
	[[nodiscard]] static SIRWindowResult translatePayload( const SDL_Event& rEvent, SIREventData& rOutput, SIRSDLEventPayload& rPayload ) noexcept;
	[[nodiscard]] static SIRWindowResult translateInput( const SDL_Event& rEvent, SIREventData& rOutput ) noexcept;
	[[nodiscard]] static SIRWindowResult translateController( const SDL_Event& rEvent, SIREventData& rOutput ) noexcept;
	[[nodiscard]] static SIRWindowResult translatePen( const SDL_Event& rEvent, SIREventData& rOutput ) noexcept;
};

#endif // __SIR_SDL_EVENT_TRANSLATOR_H__
