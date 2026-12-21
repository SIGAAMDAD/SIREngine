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

#ifndef __SIR_NATIVE_WINDOW_DRIVER_SDL_H__
#define __SIR_NATIVE_WINDOW_DRIVER_SDL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Window/SIRNativeWindowDriver.h>
#include <Core/Platform/SDL/Shared/SIRSDLEventTranslator.h>

struct SDL_Window;
class SIRNativeInputDriverSDL;

enum class SIRSDLWindowGraphics : uint8_t
{
	Native,
	OpenGL,
	Vulkan
};

// The host owns the ring and the input driver; both outlive this driver.
// Drain all borrowed event payloads before destroying the driver object.
class SIRNativeWindowDriverSDL final : public SIRNativeWindowDriver
{
public:
	explicit SIRNativeWindowDriverSDL( SIRSPSCEventRing<SIREventData, 0>& rQueue ) noexcept;
	explicit SIRNativeWindowDriverSDL( const SIRNativeWindowDriverSDL& ) noexcept = delete;
	explicit SIRNativeWindowDriverSDL( SIRNativeWindowDriverSDL&& ) noexcept = delete;
	~SIRNativeWindowDriverSDL() noexcept override;

	SIRNativeWindowDriverSDL& operator=( const SIRNativeWindowDriverSDL& ) noexcept = delete;
	SIRNativeWindowDriverSDL& operator=( SIRNativeWindowDriverSDL&& ) noexcept = delete;

	[[nodiscard]] SDL_Window *getNativeWindow( void ) const noexcept;
	[[nodiscard]] void *getNativeWin32Handle( void ) const noexcept;
	[[nodiscard]] uint32_t getWindowId( void ) const noexcept;
	[[nodiscard]] float getDisplayScale( void ) const noexcept;
	[[nodiscard]] SIRWindowResult getFramebufferSize( uint32_t& rnWidth, uint32_t& rnHeight ) const noexcept;
	[[nodiscard]] SIRWindowResult setGraphics( SIRSDLWindowGraphics eGraphics ) noexcept;
	[[nodiscard]] SIRWindowResult setTitle( const char *pszTitle ) noexcept override;
	[[nodiscard]] SIRWindowResult setPosition( uint32_t nX, uint32_t nY ) noexcept override;
	[[nodiscard]] SIRWindowResult setSize( uint32_t nWidth, uint32_t nHeight ) noexcept override;
	[[nodiscard]] SIRWindowResult attachInputDriver( SIRNativeInputDriverSDL& rInput ) noexcept;
	[[nodiscard]] SIRWindowResult detachInputDriver( void ) noexcept;
	[[nodiscard]] SIRWindowResult initialize( void ) noexcept override;
	[[nodiscard]] SIRWindowResult createWindow( const SIRNativeWindowConfiguration& rConfig ) noexcept override;
	[[nodiscard]] SIRWindowResult destroyWindow( void ) noexcept;
	[[nodiscard]] SIRWindowResult pumpEvents( void ) noexcept override;
	[[nodiscard]] SIRWindowResult tryShutdown( void ) noexcept;
	void shutdown( void ) noexcept override;

private:
	struct SIRPayloadSlot
	{
		SIRSDLEventPayload Payload;
		uint64_t nReleaseSequence;
		bool bUsed : 1;
	};

	static constexpr uint32_t PAYLOAD_CAPACITY = 16;
	static constexpr uint32_t PUMP_BUDGET = 512;

	[[nodiscard]] SIRWindowResult checkWindow( void ) const noexcept;
	[[nodiscard]] SIRPayloadSlot *findPayload( void ) noexcept;
	[[nodiscard]] bool hasOutstandingPayload( void ) const noexcept;
	[[nodiscard]] bool ownsEvent( const SIREventData& rEvent ) const noexcept;
	[[nodiscard]] SIRWindowResult publish( const SIREventData& rEvent ) noexcept;

	static SIRNativeWindowDriverSDL *s_pPumpOwner;

	SDL_Window *m_pWindow{};
	SIRNativeInputDriverSDL *m_pInput{};
	uint64_t m_nOwnerThread{};
	uint32_t m_nWindowId{};

	SIRSDLWindowGraphics m_eGraphics{ SIRSDLWindowGraphics::Native };
	SIRPayloadSlot m_Payloads[PAYLOAD_CAPACITY]{};

	bool m_bRenderAttached : 1;
};

#endif // __SIR_NATIVE_WINDOW_DRIVER_SDL_H__
