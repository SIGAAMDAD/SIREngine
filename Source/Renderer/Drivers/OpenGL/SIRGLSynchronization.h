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

#ifndef __SIR_GL_SYNCHRONIZATION_H__
#define __SIR_GL_SYNCHRONIZATION_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRGLShared.h"
#include <Renderer/RHI/SIRRenderSynchronization.h>

class SIRGLSynchronization final : public SIRRenderSynchronization
{
public:
	explicit SIRGLSynchronization( const SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept;
	SIRGLSynchronization( const SIRGLSynchronization& ) noexcept = delete;
	SIRGLSynchronization( SIRGLSynchronization&& ) noexcept = delete;
	~SIRGLSynchronization() noexcept override;

	SIRGLSynchronization& operator=( const SIRGLSynchronization& ) noexcept = delete;
	SIRGLSynchronization& operator=( SIRGLSynchronization&& ) noexcept = delete;

	void wait( uint64_t nTimeoutNS = std::numeric_limits<uint64_t>::max() ) noexcept override;
	bool poll( void ) noexcept override;
	void signal( void ) noexcept override;

private:
	GLsync m_hSyncObject;
};

#endif // __SIR_GL_SYNCHRONIZATION_H__
