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

#ifndef __SIR_NATIVE_INPUT_DRIVER_H__
#define __SIR_NATIVE_INPUT_DRIVER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "Core/Platform/Shared/SIREventTypes.h"
#include <Core/Events/Queues/SIRSPSCEventRing.h>

enum class SIRNativeInputBackend : uint8_t
{
	X11,
	Evdev,
	Wayland,
	LibInput,

	Win32,
	XInput,
	DirectInput,

	Sdl,

	RawInput,
	GameInput,
	Win32Pointer
};

class SIRNativeInputDriver
{
public:
	virtual ~SIRNativeInputDriver() noexcept = default;

	virtual SIRNativeInputBackend getBackend( void ) const noexcept = 0;

	virtual void pumpEvents( void ) noexcept = 0;

	virtual bool isKeyPressed( SIRKeycode key ) const noexcept = 0;
	virtual bool isMouseButtonPressed( SIRMouseButton mouseButton ) const noexcept = 0;

protected:
	explicit SIRNativeInputDriver( SIRSPSCEventRing<SIREventData, 0>& eventQueue ) noexcept;

	// The platform host owns this queue. All native producers sharing it
	// must publish on the same producer thread.
	SIRSPSCEventRing<SIREventData, 0>& m_EventQueue;
};

SIR_FORCEINLINE SIRNativeInputDriver::SIRNativeInputDriver( SIRSPSCEventRing<SIREventData, 0>& eventQueue ) noexcept
	: m_EventQueue( eventQueue )
{
}

#endif // __SIR_NATIVE_INPUT_DRIVER_H__
