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

#ifndef __SIR_NATIVE_EVENT_PUBLISHER_WIN32_H__
#define __SIR_NATIVE_EVENT_PUBLISHER_WIN32_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Events/Queues/SIRSPSCEventRing.h>
#include <Core/Platform/Shared/SIREventTypes.h>
#include <Core/Platform/Shared/Window/SIRWindowTypes.h>

/// Shared Win32 producer path. Window and input events are buffered in one
/// FIFO so a full SPSC ring never reorders the two native producers.
class SIRNativeEventPublisherWin32 final
{
public:
	explicit SIRNativeEventPublisherWin32( SIRSPSCEventRing<SIREventData, 0>& eventQueue, SIRSpan<SIREventData> pending ) noexcept;

	SIRSPSCEventRing<SIREventData, 0>& eventQueue( void ) noexcept;
	SIRWindowResult publish( const SIREventData& event ) noexcept;
	SIRWindowResult emitGamepadDevice( SIREventType eType, uint32_t nDeviceId, uint64_t nTimestampNs ) noexcept;
	SIRWindowResult emitGamepadButton( uint32_t nDeviceId, SIRGamepadButton eButton, bool bDown, uint64_t nTimestampNs ) noexcept;
	SIRWindowResult emitGamepadAxis( uint32_t nDeviceId, SIRGamepadAxis eAxis, int16_t nValue, uint64_t nTimestampNs ) noexcept;
	SIRWindowResult emitJoystickDevice( SIREventType eType, uint32_t nDeviceId, uint64_t nTimestampNs ) noexcept;
	SIRWindowResult emitJoystickButton( uint32_t nDeviceId, uint8_t nButton, bool bDown, uint64_t nTimestampNs ) noexcept;
	SIRWindowResult emitJoystickAxis( uint32_t nDeviceId, uint8_t nAxis, int16_t nValue, uint64_t nTimestampNs ) noexcept;
	SIRWindowResult emitJoystickHat( uint32_t nDeviceId, uint8_t nHat, SIRJoystickHat eValue, uint64_t nTimestampNs ) noexcept;
	SIRWindowResult flushPendingEvents( void ) noexcept;
	uint32_t droppedEventCount( void ) const noexcept;

private:
	SIRSPSCEventRing<SIREventData, 0>& m_EventQueue;
	SIRSpan<SIREventData> m_PendingEvents{};
	uint32_t m_nPendingCount = 0;
	uint32_t m_nDroppedEventCount = 0;
};

#endif // __SIR_NATIVE_EVENT_PUBLISHER_WIN32_H__
