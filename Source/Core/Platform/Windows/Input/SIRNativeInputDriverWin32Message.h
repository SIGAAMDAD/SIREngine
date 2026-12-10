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

#ifndef __SIR_NATIVE_INPUT_DRIVER_WIN32_MESSAGE_H__
#define __SIR_NATIVE_INPUT_DRIVER_WIN32_MESSAGE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Input/SIRNativeInputDriver.h>
#include <Core/Platform/Shared/Window/SIRWindowTypes.h>

// Message disposition and event publication are independent outcomes.
struct SIRWin32InputMessageResult
{
	SIRWindowResult status = SIRWindowResult::Unsupported;
	LRESULT result = 0;
	bool handled = false;
};

class SIRNativeInputDriverWin32Message : public SIRNativeInputDriver
{
public:
	virtual ~SIRNativeInputDriverWin32Message() noexcept = default;
	virtual SIRWin32InputMessageResult handleWindowMessage( const MSG& rMessage ) noexcept = 0;
	virtual SIRWindowResult onWindowCreated( HWND hWindow, uint32_t nWindowId ) noexcept = 0;
	virtual void onWindowDestroyed( HWND hWindow, uint32_t nWindowId ) noexcept = 0;
	virtual void onFocusGained( uint32_t nWindowId ) noexcept = 0;
	virtual void onFocusLost( uint32_t nWindowId ) noexcept = 0;

protected:
	using SIRNativeInputDriver::SIRNativeInputDriver;
};

#endif // __SIR_NATIVE_INPUT_DRIVER_WIN32_MESSAGE_H__
