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

#ifndef __SIR_WINDOWS_APPLICATION_H__
#define __SIR_WINDOWS_APPLICATION_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/SIRApplication.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Platform/Windows/Input/SIRNativeInputDriverWin32.h>

class SIRWindowsApplication final : public SIRApplication
{
public:
	struct SIRMemoryProfile
	{
		SIRMemoryConfig Manager;
		uint64_t nPlatformBytes;
		uint64_t nInputBytes;
		uint64_t nHidPoolBytes;
		uint32_t nEventCapacity;
		uint32_t nPendingEvents;
		SIRNativeInputDriverWin32::SIRStorageConfig Input;
	};

	explicit SIRWindowsApplication( const SIRMemoryProfile& rProfile ) noexcept;
	~SIRWindowsApplication() noexcept override;

	int32_t run( void ) noexcept override;

private:
	SIRMemoryProfile m_Profile;
};

#endif // __SIR_WINDOWS_APPLICATION_H__
