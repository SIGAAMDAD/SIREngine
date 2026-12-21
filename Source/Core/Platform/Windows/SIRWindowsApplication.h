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

#ifndef __SIR_WINDOWSAPPLICATION_H__
#define __SIR_WINDOWSAPPLICATION_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Core/Memory/Allocators/SIRLinearAllocator.h>
#include <Core/Memory/Allocators/SIRPoolAllocator.h>
#include <Core/Memory/Pointers/SIRSharedPtr.h>
#include <Core/Input/SIRInputSystem.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Events/Queues/SIRSPSCEventRing.h>
#include <Core/Platform/Shared/SIRApplication.h>
#include <Core/Platform/Shared/SIREventTypes.h>
#include <Core/Platform/Shared/Window/SIRWindowDriverSelection.h>
#include <Core/Platform/Windows/Window/SIRNativeWindowDriverWin32.h>
#include <Core/Platform/Windows/Input/SIRNativeInputDriverWin32.h>

// Windows-specific driver factory/runtime owned by the shared lifecycle.
class SIRWindowsApplication final : public SIRApplication
{
public:
	struct SIRMemoryProfile
	{
		uint64_t nPlatformBytes;
		uint64_t nInputBytes;
		uint64_t nHidPoolBytes;
		uint32_t nEventCapacity;
		uint32_t nPendingEvents;
		SIRNativeInputDriverWin32::SIRStorageConfig Input;
	};

	SIRWindowsApplication( const SIRMemoryProfile& rProfile, const SIRApplicationProfile& rApplicationProfile ) noexcept;
	SIRWindowsApplication( const SIRWindowsApplication& ) noexcept = delete;
	SIRWindowsApplication( SIRWindowsApplication&& ) noexcept = delete;
	~SIRWindowsApplication() noexcept override;

	SIRWindowsApplication& operator=( const SIRWindowsApplication& ) noexcept = delete;
	SIRWindowsApplication& operator=( SIRWindowsApplication&& ) noexcept = delete;

	bool initializePlatform( void ) noexcept override;
	void shutdownPlatform( void ) noexcept override;
	void pump( void ) noexcept override;
	void wait( uint32_t nMilliseconds ) noexcept override;

private:
	SIRMemoryProfile m_Profile;
	SIRMemorySegment *m_pPlatformSegment = nullptr;
	SIRMemorySegment *m_pInputSegment = nullptr;
	SIRMemorySegment *m_pHidSegment = nullptr;
	SIRLinearAllocator m_PlatformAllocator;
	SIRLinearAllocator m_InputAllocator;
	SIRPoolAllocator m_HidAllocator;
	SIRSPSCEventRing<SIREventData, 0> m_EventQueue;
	SIRNativeEventPublisherWin32 *m_pPublisher = nullptr;
	SIRNativeInputDriverWin32 *m_pInputDriver = nullptr;
	SIRSharedPtr<SIRNativeInputDriver> m_InputOwner;
	SIRInputSystem *m_pInputSystem = nullptr;
	SIRNativeWindowDriverWin32 *m_pWindowDriver = nullptr;
	bool m_bHeadless = false;
	bool m_bCrashHandlerInitialized = false;
};

#endif // __SIR_WINDOWSAPPLICATION_H__
