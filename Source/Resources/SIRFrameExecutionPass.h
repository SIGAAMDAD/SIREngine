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

#ifndef __SIR_FRAME_EXECUTION_PASS_H__
#define __SIR_FRAME_EXECUTION_PASS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on
#include <Resources/SIRExecutionContext.h>

using SIRFrameFunction = bool ( * )( SIRExecutionContext&, void * ) noexcept;

// Plain registration record. The plan copies execution metadata; callback data
// stays in the frame context. The name is optional diagnostic information and
// no object binding, inheritance or secondary operation is involved.
struct SIRFrameExecutionPass
{
	using Group = SIRResourceGraph::Group;
	using Access = SIRFrameResourceAccess;
	using SIRExecutionMode = SIRFrameAccessMode;
	using Range = SIRFrameResourceRange;
	using SIRExecutionContext = ::SIRExecutionContext;
	using Function = SIRFrameFunction;

	Group m_nGroup = 0;
	const char *m_pszName = nullptr;
	Function m_pFunction = nullptr;
	void *m_pContext = nullptr;
	SIRTaskExecutor m_eExecutor = SIRTaskExecutor::TaskExecCpu;
	SIRTaskPriority m_ePriority = SIRTaskPriority::TaskPriorityNormal;
	uint64_t m_nScratchBytes = 0;
	uint64_t m_nScratchAlignment = 16;
	bool m_bCullable = false;
};

#endif // __SIR_FRAME_EXECUTION_PASS_H__
