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

#ifndef __SIR_WINDOW_DRIVER_SELECTION_H__
#define __SIR_WINDOW_DRIVER_SELECTION_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Window/SIRNativeWindowDriver.h>

enum class SIRWindowBackendPreference : uint8_t
{
	Auto,
	Sdl,
	Native,
	Headless
};

// All candidates are externally owned, inactive, share the same ring, and
// have their paired input driver configured before selection. No allocation.
struct SIRWindowDriverCandidates
{
	SIRNativeWindowDriver *pSDL;
	SIRNativeWindowDriver *pNative;
	SIRNativeWindowDriver *pHeadless;
	bool bPreferNative : 1;
};

class SIRWindowDriverSelection final
{
public:
	explicit SIRWindowDriverSelection( void ) noexcept = delete;
	explicit SIRWindowDriverSelection( const SIRWindowDriverSelection& ) noexcept = delete;
	explicit SIRWindowDriverSelection( SIRWindowDriverSelection&& ) noexcept = delete;
	~SIRWindowDriverSelection() noexcept = delete;

	SIRWindowDriverSelection& operator=( const SIRWindowDriverSelection& ) noexcept = delete;
	SIRWindowDriverSelection& operator=( SIRWindowDriverSelection&& ) noexcept = delete;

	[[nodiscard]] static SIRWindowResult open(
		const SIRWindowDriverCandidates& rCandidates,
		SIRWindowBackendPreference ePreference,
		const SIRNativeWindowConfiguration& rConfig,
		SIRNativeWindowDriver *& rpSelected
	) noexcept;

private:
	[[nodiscard]] static SIRWindowResult tryOpen( SIRNativeWindowDriver *pDriver, const SIRNativeWindowConfiguration& rConfig, bool bHeadless ) noexcept;
};

#endif // __SIR_WINDOW_DRIVER_SELECTION_H__
