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

#ifndef __SIR_TASKTYPES_H__
#define __SIR_TASKTYPES_H__

#include <Core/SIRPCH.h>
#include <atomic>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

struct SIRTaskHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
};
enum class SIRTaskExecutor : uint8_t
{
	TaskExecCpu = 0,
	TaskExecMain = 1,
	TaskExecRender = 2,
	TaskExecPhysics = 3,
	TaskExecAudio = 4,
	TaskExecCount = 5
};

enum class SIRTaskPriority : uint8_t
{
	TaskPriorityCritical = 0,
	TaskPriorityNormal = 1,
	TaskPriorityBackground = 2
};

enum class SIRTaskState : uint8_t
{
	TaskInvalid = 0,
	TaskQueued = 1,
	TaskRunning = 2,
	TaskCompleted = 3,
	TaskFailed = 4,
	TaskCancelled = 5,
	TaskBlocked = 6,
	TaskAwaitingProvider = 7,
	TaskSuspended = 8
};

// Stable execution records for precompiled, normal-priority CPU batches.
// The owner may rearm a record only after observing Complete; its address and
// callback context must remain valid until then. No dynamic task handle exists.
enum class SIRCompiledWorkState : uint8_t
{
	Idle,
	ReservedInline,
	Queued,
	Running,
	Complete
};

struct SIRCompiledCPUWork
{
	void ( *m_pFunction )( void * ) noexcept = nullptr;
	void *m_pContext = nullptr;
	std::atomic<SIRCompiledWorkState> m_eState{ SIRCompiledWorkState::Idle };
};

enum class SIRTaskResult : uint8_t
{
	TaskResultSuccess = 0,
	TaskResultFailure = 1,
	TaskResultPending = 2,
	TaskResultSuspended = 3
};

// Provider tasks (render/physics/audio) may return PENDING after scheduling
// asynchronous work, then acknowledge the completion at a provider safe point.
// Never captures heap-managed callable state. The caller owns pContext until
// the task reaches a terminal state and its handle is released.
typedef SIRTaskResult ( *sirTaskFunction_t )( void *pContext, SIRTaskHandle task ) noexcept;

// Optional terminal callback for a standalone scheduler task. The record is
// caller-owned and may be rearmed only after its task handle is consumed.
// Delivery runs outside the scheduler mutex on the completing thread, including
// provider acknowledgement and queued cancellation. It must not block waiting
// for its own task or destroy the scheduler/record.
enum class SIRTaskTerminalState : uint8_t
{
	Idle,
	Armed,
	Delivered
};

struct SIRTaskTerminalNotification
{
	void ( *m_function )( void *, SIRTaskState ) noexcept = nullptr;
	void *m_context = nullptr;
	std::atomic<SIRTaskTerminalState> m_state{ SIRTaskTerminalState::Idle };
	SIRTaskState m_result = SIRTaskState::TaskInvalid;
};

// Batch indices refer to task positions in the submitted array, not handles.
// Every dependency must point from a lower index to a higher index.
struct SIRTaskBatchTask
{
	sirTaskFunction_t pFunction;
	void *pContext;
	SIRTaskPriority ePriority;
	SIRTaskExecutor eExecutor;
	// Notification tasks own their dependency protocol externally. They are
	// submitted individually and cannot participate in scheduler edge lists.
	SIRTaskTerminalNotification *m_terminal = nullptr;
	// The owner must settle suspended callbacks and consume their handles before shutdown.
	bool m_bMaySuspend = false;
};

struct SIRTaskBatchEdge
{
	uint32_t nBefore;
	uint32_t nAfter;
};

struct SIRTaskBatchDesc
{
	const SIRTaskBatchTask *pTasks;
	uint32_t nTasks;
	const SIRTaskBatchEdge *pEdges;
	uint32_t nEdges;
};

#endif // __SIR_TASKTYPES_H__
