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

#ifndef __SIR_INPUTCONTROLLERPROFILES_H__
#define __SIR_INPUTCONTROLLERPROFILES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Input/SIRInputCodes.h>

constexpr uint32_t SIR_INPUT_CONTROLLER_PROFILE_CAPACITY = 32;
constexpr uint32_t SIR_INPUT_CONTROLLER_BUTTON_MAP_CAPACITY = 32;
constexpr uint32_t SIR_INPUT_COOKED_PROFILE_HEADER_BYTES = 20;
constexpr uint32_t SIR_INPUT_COOKED_PROFILE_RECORD_BYTES = 12;
constexpr uint32_t SIR_INPUT_COOKED_PROFILE_AXIS_BYTES = 6;
constexpr uint32_t SIR_INPUT_PROFILE_AXIS_COUNT = static_cast<uint32_t>( SIRInputAxisCode::Count );
constexpr uint32_t SIR_INPUT_COOKED_PROFILE_MAX_BYTES =
	SIR_INPUT_COOKED_PROFILE_HEADER_BYTES +
	SIR_INPUT_CONTROLLER_PROFILE_CAPACITY * ( SIR_INPUT_COOKED_PROFILE_RECORD_BYTES + SIR_INPUT_CONTROLLER_BUTTON_MAP_CAPACITY * 4 +
												SIR_INPUT_PROFILE_AXIS_COUNT * SIR_INPUT_COOKED_PROFILE_AXIS_BYTES );

struct SIRInputControllerButtonBinding
{
	uint16_t nNativeCode;
	uint16_t nLogicalCode;
};

struct SIRInputControllerAxisBinding
{
	uint16_t nNativeCode;
	uint16_t nLogicalCode;
	bool bInvert;
};

// Bus zero is a transport-independent fallback. Replace flags suppress generic mappings.
struct SIRInputControllerProfile
{
	uint16_t nBus;
	uint16_t nVendor;
	uint16_t nProduct;
	uint8_t nButtonCount;
	uint8_t nAxisCount;
	bool bReplaceButtons;
	bool bReplaceAxes;
	SIRInputControllerButtonBinding buttons[SIR_INPUT_CONTROLLER_BUTTON_MAP_CAPACITY];
	SIRInputControllerAxisBinding axes[SIR_INPUT_PROFILE_AXIS_COUNT];
};

// Register before discovery; the registry owns its profile records.
class SIRInputControllerProfiles
{
public:
	SIRInputControllerProfiles( void ) noexcept = default;
	bool add( const SIRInputControllerProfile& profile ) noexcept;
	const SIRInputControllerProfile *find( uint16_t nBus, uint16_t nVendor, uint16_t nProduct ) const noexcept;
	static int16_t button( const SIRInputControllerProfile& profile, uint16_t nNativeCode ) noexcept;
	static int16_t axis( const SIRInputControllerProfile& profile, uint16_t nNativeCode, bool *pInvert ) noexcept;

	uint32_t count( void ) const noexcept
	{
		return m_nCount;
	}

	const SIRInputControllerProfile *profileAt( uint32_t iProfile ) const noexcept
	{
		return iProfile < m_nCount ? &m_Profiles[iProfile] : nullptr;
	}

	bool saveCooked( uint8_t *pBytes, uint32_t nCapacity, uint32_t *pWritten ) const noexcept;
	bool loadCooked( const uint8_t *pBytes, uint32_t nBytes ) noexcept;

private:
	SIRInputControllerProfile m_Profiles[SIR_INPUT_CONTROLLER_PROFILE_CAPACITY]{};
	uint32_t m_nCount = 0;
};

#endif // __SIR_INPUTCONTROLLERPROFILES_H__
