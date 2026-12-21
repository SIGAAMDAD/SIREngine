#include "SIREditorTaskMonitor.h"
#include <Core/Jobs/SIRTaskTypes.h>
#include <string.h>

static bool sirEditorIsTaskTerminal( uint32_t nState ) noexcept
{
	return nState == static_cast<uint32_t>( SIRTaskState::TaskCompleted ) || nState == static_cast<uint32_t>( SIRTaskState::TaskFailed ) ||
		   nState == static_cast<uint32_t>( SIRTaskState::TaskCancelled );
}

SIREditorTaskMonitor::SIREditorTaskMonitor( void ) noexcept
	: m_pTasks( nullptr ),
	  m_nCapacity( 0 ),
	  m_nCount( 0 ),
	  m_pfnCancel( nullptr ),
	  m_pUser( nullptr ),
	  m_OwnerThread()
{
}

SIREditorServiceResult SIREditorTaskMonitor::initialize(
	SIREditorTaskStatus *pTasks,
	uint32_t nCapacity,
	SIREditorTaskCancelFn pfnCancel,
	void *pUser
) noexcept
{
	if ( m_pTasks != nullptr || pTasks == nullptr || nCapacity == 0 ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	m_pTasks = pTasks;
	m_nCapacity = nCapacity;
	m_nCount = 0;
	m_pfnCancel = pfnCancel;
	m_pUser = pUser;
	m_OwnerThread = std::this_thread::get_id();
	memset( pTasks, 0, sizeof( *pTasks ) * nCapacity );
	return SIREditorServiceResult::Ok;
}

void SIREditorTaskMonitor::shutdown( void ) noexcept
{
	if ( m_pTasks != nullptr && m_nCapacity != 0 ) {
		memset( m_pTasks, 0, sizeof( *m_pTasks ) * m_nCapacity );
	}
	m_pTasks = nullptr;
	m_nCapacity = 0;
	m_nCount = 0;
	m_pfnCancel = nullptr;
	m_pUser = nullptr;
	m_OwnerThread = std::thread::id();
}

SIREditorServiceResult SIREditorTaskMonitor::observe( const SIREditorTaskStatus& event ) noexcept
{
	if ( m_pTasks == nullptr || !event.bOccupied || event.nId == 0 || event.nGeneration == 0 ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	if ( std::this_thread::get_id() != m_OwnerThread ) {
		return SIREditorServiceResult::Forbidden;
	}
	if ( event.nTotal != 0 && event.nCompleted > event.nTotal ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	SIREditorTaskStatus *pTask = find( event.nId, event.nGeneration );
	if ( pTask != nullptr && sirEditorIsTaskTerminal( pTask->nState ) ) {
		// A late progress update must never erase a terminal receipt. Duplicate terminal
		// delivery is acknowledged without changing the first terminal snapshot.
		return sirEditorIsTaskTerminal( event.nState ) && event.nState == pTask->nState ? SIREditorServiceResult::Ok : SIREditorServiceResult::Conflict;
	}
	if ( pTask == nullptr ) {
		if ( m_nCount >= m_nCapacity ) {
			return SIREditorServiceResult::CapacityExceeded;
		}
		pTask = m_pTasks + m_nCount++;
	}
	*pTask = event;
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorTaskMonitor::requestCancellation( uint64_t nId, uint32_t nGeneration ) noexcept
{
	if ( m_pTasks == nullptr ) {
		return SIREditorServiceResult::InvalidState;
	}
	if ( std::this_thread::get_id() != m_OwnerThread ) {
		return SIREditorServiceResult::Forbidden;
	}
	SIREditorTaskStatus *pTask = find( nId, nGeneration );
	if ( pTask == nullptr ) {
		return SIREditorServiceResult::NotFound;
	}
	if ( sirEditorIsTaskTerminal( pTask->nState ) || !pTask->bCanCancel || m_pfnCancel == nullptr ) {
		return SIREditorServiceResult::Unsupported;
	}
	return m_pfnCancel( nId, nGeneration, m_pUser ) ? SIREditorServiceResult::Ok : SIREditorServiceResult::Conflict;
}

SIREditorServiceResult SIREditorTaskMonitor::retire( uint64_t nId, uint32_t nGeneration ) noexcept
{
	if ( m_pTasks == nullptr ) {
		return SIREditorServiceResult::InvalidState;
	}
	if ( std::this_thread::get_id() != m_OwnerThread ) {
		return SIREditorServiceResult::Forbidden;
	}
	SIREditorTaskStatus *pTask = find( nId, nGeneration );
	if ( pTask == nullptr ) {
		return SIREditorServiceResult::NotFound;
	}
	if ( !sirEditorIsTaskTerminal( pTask->nState ) ) {
		return SIREditorServiceResult::Busy;
	}

	// Keep the occupied records contiguous for snapshot consumers.
	SIREditorTaskStatus *pLast = m_pTasks + --m_nCount;
	for ( ; pTask != pLast; ++pTask ) {
		*pTask = *( pTask + 1 );
	}
	*pLast = {};
	return SIREditorServiceResult::Ok;
}

const SIREditorTaskStatus *SIREditorTaskMonitor::snapshot( uint32_t *pOutCount ) const noexcept
{
	if ( pOutCount != nullptr ) {
		*pOutCount = 0;
	}
	if ( m_pTasks == nullptr || std::this_thread::get_id() != m_OwnerThread ) {
		return nullptr;
	}
	if ( pOutCount != nullptr ) {
		*pOutCount = m_nCount;
	}
	return m_pTasks;
}

SIREditorTaskStatus *SIREditorTaskMonitor::find( uint64_t nId, uint32_t nGeneration ) noexcept
{
	if ( m_pTasks == nullptr || std::this_thread::get_id() != m_OwnerThread ) {
		return nullptr;
	}
	for ( uint32_t i = 0; i < m_nCount; ++i ) {
		if ( m_pTasks[i].bOccupied && m_pTasks[i].nId == nId && m_pTasks[i].nGeneration == nGeneration ) {
			return m_pTasks + i;
		}
	}
	return nullptr;
}
