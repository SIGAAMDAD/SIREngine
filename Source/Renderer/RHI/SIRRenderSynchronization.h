/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_RENDER_SYNCHRONIZATION_H__
#define __SIR_RENDER_SYNCHRONIZATION_H__

#include "Core/Platform/SIRCompiler.h"
#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderResource.h"

/**
 * @brief Represents a synchronization primitive used for coordinating GPU and CPU operations.
 * This class provides an interface for waiting, polling, and signaling synchronization objects.
 */
class SIRRenderSynchronization : public SIRRenderResource
{
public:
	SIRRenderSynchronization( const SIRRenderSynchronization& ) noexcept = delete;
	SIRRenderSynchronization( SIRRenderSynchronization&& ) noexcept = delete;
	~SIRRenderSynchronization() noexcept override = default;

	SIRRenderSynchronization& operator=( const SIRRenderSynchronization& ) noexcept = delete;
	SIRRenderSynchronization& operator=( SIRRenderSynchronization&& ) noexcept = delete;

	/**
	 * @brief Waits for the synchronization object to be signaled, or until the timeout expires.
	 * @param nTimeoutNS The timeout in nanoseconds. Defaults to infinite.
	 */
	virtual void wait( uint64_t nTimeoutNS = UINT64_MAX ) noexcept = 0;

	/**
	 * @brief Polls the synchronization object to check if it is signaled.
	 * @return True if the object is signaled, false otherwise.
	 */
	SIR_NODISCARD virtual bool poll( void ) noexcept = 0;

	/**
	 * @brief Signals the synchronization object.
	 */
	virtual void signal( void ) noexcept = 0;

protected:
	explicit SIRRenderSynchronization( const SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept
		: SIRRenderResource( pDevice )
	{
	}
};

#endif // __SIR_RENDER_SYNCHRONIZATION_H__
