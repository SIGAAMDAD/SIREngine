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

#include <Core/Scheduling/SIRSimulationSchedule.h>
#include <Core/Jobs/SIRTaskScheduler.h>

SIRSimulationSchedule::SIRSimulationSchedule( void ) noexcept : m_Graph(), m_pScheduler( nullptr ), m_bInitialized( false ), m_bActive( false )
{
}

bool SIRSimulationSchedule::init( SIRMemoryManager *pMemory, SIRTaskScheduler *pScheduler, const SIRTaskGraphConfig& config ) noexcept
{
	if ( m_bInitialized || pMemory == nullptr || pScheduler == nullptr ) {
		return false;
	}
	if ( !m_Graph.init( pMemory, config ) ) {
		return false;
	}
	m_pScheduler = pScheduler;
	m_bInitialized = true;
	return true;
}

bool SIRSimulationSchedule::appendPass( SIRTaskGraph& rGraph, const SIRSimulationPassDesc& rPass, uint32_t& rIndex ) noexcept
{
	return rGraph.addPass( rPass.pass, rPass.pAccesses, rPass.nAccesses, &rIndex );
}

// The standalone simulation path owns the submitted graph until finish releases
// its terminal handles. Declaration indices must match graph pass indices so
// explicit edges retain their meaning. Failed compilation or admission rolls
// back the unsubmitted graph rather than leaving a partially active schedule.
bool SIRSimulationSchedule::compile( const SIRSimulationPassDesc *pPasses, uint32_t nPasses, const SIRTaskGraphEdge *pEdges, uint32_t nEdges ) noexcept
{
	if ( !m_bInitialized || m_bActive || nPasses == 0 ) {
		return false;
	}
	if ( pPasses == nullptr || ( nEdges != 0 && pEdges == nullptr ) ) {
		return false;
	}
	m_bCompiled = false;
	if ( !m_Graph.reset() ) {
		return false;
	}

	for ( uint32_t iPass = 0; iPass < nPasses; ++iPass ) {
		const SIRSimulationPassDesc& desc = pPasses[iPass];
		uint32_t nPassIndex = UINT32_MAX;
		if ( !appendPass( m_Graph, desc, nPassIndex ) || nPassIndex != iPass ) {
			m_Graph.reset();
			return false;
		}
	}
	for ( uint32_t iEdge = 0; iEdge < nEdges; ++iEdge ) {
		if ( !m_Graph.addDependency( pEdges[iEdge].nBefore, pEdges[iEdge].nAfter ) ) {
			m_Graph.reset();
			return false;
		}
	}
	if ( m_Graph.compile() != SIRTaskGraphStatus::TaskGraphOk ) {
		m_Graph.reset();
		return false;
	}
	m_bCompiled = true;
	return true;
}

bool SIRSimulationSchedule::begin( void ) noexcept
{
	if ( !m_bCompiled || m_bActive || !m_Graph.submit( m_pScheduler ) ) {
		return false;
	}
	m_bActive = true;
	return true;
}

bool SIRSimulationSchedule::begin( const SIRSimulationPassDesc *pPasses, uint32_t nPasses, const SIRTaskGraphEdge *pEdges, uint32_t nEdges ) noexcept
{
	return compile( pPasses, nPasses, pEdges, nEdges ) && begin();
}

bool SIRSimulationSchedule::poll( SIRTaskGraphExecutionSummary *pSummary ) noexcept
{
	return m_bActive && pSummary != nullptr && m_Graph.queryExecution( pSummary );
}

bool SIRSimulationSchedule::finish( void ) noexcept
{
	if ( !m_bActive || !m_Graph.releaseSubmitted() ) {
		return false;
	}
	m_bActive = false;
	return true;
}

bool SIRSimulationSchedule::cancel( void ) noexcept
{
	return m_bActive && m_Graph.cancelExecution();
}

uint32_t SIRSimulationSchedule::pumpMain( uint32_t nMaximum ) noexcept
{
	return m_bActive ? m_pScheduler->pumpMain( nMaximum ) : 0;
}

uint32_t SIRSimulationSchedule::pumpCPU( uint32_t nMaximum ) noexcept
{
	return m_bActive ? m_pScheduler->pumpCPU( nMaximum ) : 0;
}

uint64_t SIRSimulationSchedule::pumpOwner( uint32_t nMaximumPerExecutor, bool bAssistCPU ) noexcept
{
	return m_bActive ? m_pScheduler->pumpOwner( nMaximumPerExecutor, bAssistCPU ) : 0;
}

bool SIRSimulationSchedule::isActive( void ) const noexcept
{
	return m_bActive;
}
