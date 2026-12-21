#ifndef __SIR_EDITOR_TASK_MONITOR_H__
#define __SIR_EDITOR_TASK_MONITOR_H__
#include <Core/SIRPCH.h>
// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
// clang-format on
#include "SIREditorServiceTypes.h"
#include <thread>
typedef bool ( *SIREditorTaskCancelFn )( uint64_t nId, uint32_t nGeneration, void *pUser ) noexcept;

class SIREditorTaskMonitor final
{
public:
	SIREditorTaskMonitor( void ) noexcept;
	SIREditorServiceResult initialize( SIREditorTaskStatus *pTasks, uint32_t nCapacity, SIREditorTaskCancelFn pfnCancel, void *pUser ) noexcept;
	void shutdown( void ) noexcept;
	SIREditorServiceResult observe( const SIREditorTaskStatus& event ) noexcept;
	SIREditorServiceResult requestCancellation( uint64_t nId, uint32_t nGeneration ) noexcept;
	// Acknowledge and remove a terminal receipt after consuming it from snapshot(). nState uses SIRTaskState values.
	SIREditorServiceResult retire( uint64_t nId, uint32_t nGeneration ) noexcept;
	const SIREditorTaskStatus *snapshot( uint32_t *pOutCount ) const noexcept;

private:
	SIREditorTaskStatus *find( uint64_t nId, uint32_t nGeneration ) noexcept;
	SIREditorTaskStatus *m_pTasks;
	uint32_t m_nCapacity;
	uint32_t m_nCount;
	SIREditorTaskCancelFn m_pfnCancel;
	void *m_pUser;
	std::thread::id m_OwnerThread;
};
#endif
