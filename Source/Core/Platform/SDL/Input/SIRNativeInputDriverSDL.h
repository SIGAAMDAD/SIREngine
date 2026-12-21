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

#ifndef __SIR_NATIVE_INPUT_DRIVER_SDL_H__
#define __SIR_NATIVE_INPUT_DRIVER_SDL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Input/SIRNativeInputDriver.h>
#include <Core/Platform/Shared/Window/SIRWindowTypes.h>

struct SDL_Window;
struct SDL_Gamepad;
struct SDL_Joystick;
class SIRNativeWindowDriverSDL;

// Owner-thread-only input state. The window driver is the sole event pump.
class SIRNativeInputDriverSDL final : public SIRNativeInputDriver
{
public:
	explicit SIRNativeInputDriverSDL( SIRSPSCEventRing<SIREventData, 0>& rQueue ) noexcept;
	explicit SIRNativeInputDriverSDL( const SIRNativeInputDriverSDL& ) noexcept = delete;
	explicit SIRNativeInputDriverSDL( SIRNativeInputDriverSDL&& ) noexcept = delete;
	~SIRNativeInputDriverSDL() noexcept override;

	SIRNativeInputDriverSDL& operator=( const SIRNativeInputDriverSDL& ) noexcept = delete;
	SIRNativeInputDriverSDL& operator=( SIRNativeInputDriverSDL&& ) noexcept = delete;

	[[nodiscard]] SIRNativeInputBackend getBackend( void ) const noexcept override;
	[[nodiscard]] bool isKeyPressed( SIRKeycode eKey ) const noexcept override;
	[[nodiscard]] bool isMouseButtonPressed( SIRMouseButton eButton ) const noexcept override;
	[[nodiscard]] uint32_t getControllerCount( void ) const noexcept;
	void pumpEvents( void ) noexcept override;
	[[nodiscard]] SIRWindowResult setRelativeMouseMode( bool bEnabled ) noexcept;
	[[nodiscard]] SIRWindowResult setTextInput( bool bEnabled ) noexcept;
	[[nodiscard]] SIRWindowResult rumble( uint32_t nDevice, uint16_t nLow, uint16_t nHigh, uint32_t nMilliseconds ) noexcept;

private:
	friend class SIRNativeWindowDriverSDL;

	struct SIRControllerSlot
	{
		uint32_t nId;
		SDL_Gamepad *pGamepad;
		SDL_Joystick *pJoystick;
	};

	static constexpr uint32_t CONTROLLER_CAPACITY = 16;
	static constexpr uint32_t KEY_CAPACITY = static_cast<uint32_t>( SIRScancode::Count );

	[[nodiscard]] SIRWindowResult initialize( void ) noexcept;
	void shutdown( void ) noexcept;
	void releaseInput( void ) noexcept;
	[[nodiscard]] bool isOwnerThread( void ) const noexcept;
	[[nodiscard]] SIRWindowResult processEvent( SIREventData& rEvent ) noexcept;
	[[nodiscard]] SIRWindowResult processController( SIREventData& rEvent ) noexcept;
	[[nodiscard]] SIRWindowResult addController( SIREventData& rEvent, bool bMapped ) noexcept;
	[[nodiscard]] SIRControllerSlot *findController( uint32_t nId ) noexcept;
	void closeController( SIRControllerSlot& rSlot ) noexcept;

	SIRNativeWindowDriverSDL *m_pOwner{};
	SDL_Window *m_pWindow{};
	uint64_t m_nOwnerThread{};
	SIRKeycode m_Keys[KEY_CAPACITY]{};
	SIRControllerSlot m_Controllers[CONTROLLER_CAPACITY]{};
	uint32_t m_nMouseButtons{};
	uint32_t m_nControllerCount{};
};

#endif // __SIR_NATIVE_INPUT_DRIVER_SDL_H__
