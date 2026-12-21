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

#ifndef __SIR_RENDER_FRAME_SUBMISSION_H__
#define __SIR_RENDER_FRAME_SUBMISSION_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Renderer/Frame/SIRRenderFrameGraph.h>
#include <Resources/SIRExecutionContext.h>

enum class SIRRenderFrameSubmitResult : uint8_t
{
	Rejected,
	Submitted,
	FailedSubmitted
};

// Callback-local submission placeholder. The active RHI has no command submit
// or native completion contract yet, so this stub always rejects the frame.
class SIRRenderFrameSubmission final
{
public:
	SIRRenderFrameSubmission( SIRRenderFrameGraph& rGraph, SIRExecutionContext& rContext ) noexcept;
	SIRRenderFrameSubmission( const SIRRenderFrameSubmission& ) = delete;
	SIRRenderFrameSubmission& operator=( const SIRRenderFrameSubmission& ) = delete;
	void *operator new( size_t ) = delete;
	void *operator new[]( size_t ) = delete;
	void *operator new( size_t, void * ) = delete;
	void *operator new[]( size_t, void * ) = delete;

	~SIRRenderFrameSubmission() noexcept = default;

	SIRRenderFrameSubmitResult submit( void ) noexcept;

private:
	SIRRenderFrameGraph& m_graph;
	SIRExecutionContext& m_context;
};

#endif // __SIR_RENDER_FRAME_SUBMISSION_H__
