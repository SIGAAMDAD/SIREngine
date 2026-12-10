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

#ifndef __SIR_WINDOWS_X_INPUT_BACKEND_H__
#define __SIR_WINDOWS_X_INPUT_BACKEND_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Input/SIRInputBackend.h>
#include <Core/Input/SIRInputService.h>

struct SIRXInputNativeSlot
{
	SIRInputDeviceId id;
	uint32_t nPacket;
	bool bConnected;
	bool bForceSample;
};

// Native XInput compatibility backend. Future GameInput/HID backends must
// resolve physical device identity through the registry before connecting.
class SIRWindowsXInputBackend final : public SIRInputBackend
{
public:
	explicit SIRWindowsXInputBackend( void ) noexcept;
	SIRInputBackendId id( void ) const noexcept override;
	bool initialize( void ) noexcept;
	void sample( SIRInputService& service ) noexcept override;
	void resynchronize( SIRInputService& service ) noexcept override;
	bool vibrate( SIRInputDeviceId hDevice, uint16_t nLeft, uint16_t nRight ) noexcept override;
	uint32_t hapticCapabilities( SIRInputDeviceId hDevice ) const noexcept override;
	void stop( SIRInputService& service ) noexcept override;

private:
	void *m_pLibrary;
	void *m_pGetState;
	void *m_pSetState;
	SIRXInputNativeSlot m_Slots[4];
};

#endif // __SIR_WINDOWS_X_INPUT_BACKEND_H__
