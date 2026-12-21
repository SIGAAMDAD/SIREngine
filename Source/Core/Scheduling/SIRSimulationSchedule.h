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

#ifndef __SIR_SIMULATIONSCHEDULE_H__
#define __SIR_SIMULATIONSCHEDULE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Jobs/SIRTaskGraph.h>

class SIRMemoryManager;
class SIRTaskScheduler;

struct SIRSimulationPassDesc
{
	SIRTaskGraphPass pass;
	const SIRTaskGraphAccess *pAccesses;
	uint32_t nAccesses;
};

// One owner builds a dependency graph, then the existing scheduler executes it.
// Provider-affine work completes at registered safe points, not on this owner.
// Caller-owned pass contexts must remain alive through finish() or cancellation.
class SIRSimulationSchedule
{
public:
	SIRSimulationSchedule( void ) noexcept;
	SIRSimulationSchedule( const SIRSimulationSchedule& ) = delete;
	SIRSimulationSchedule& operator=( const SIRSimulationSchedule& ) = delete;

	bool init( SIRMemoryManager *pMemory, SIRTaskScheduler *pScheduler, const SIRTaskGraphConfig& config ) noexcept;
	// Shared registration path for standalone and GRDG-owned schedules.
	static bool appendPass( SIRTaskGraph& rGraph, const SIRSimulationPassDesc& rPass, uint32_t& rIndex ) noexcept;
	bool compile( const SIRSimulationPassDesc *pPasses, uint32_t nPasses, const SIRTaskGraphEdge *pEdges, uint32_t nEdges ) noexcept;
	bool begin( void ) noexcept;
	bool begin( const SIRSimulationPassDesc *pPasses, uint32_t nPasses, const SIRTaskGraphEdge *pEdges, uint32_t nEdges ) noexcept;
	bool poll( SIRTaskGraphExecutionSummary *pSummary ) noexcept;
	bool finish( void ) noexcept;
	bool cancel( void ) noexcept;
	uint32_t pumpMain( uint32_t nMaximum ) noexcept;
	uint32_t pumpCPU( uint32_t nMaximum ) noexcept;
	// Services the existing Core executor without waiting on an owner-affine task.
	uint64_t pumpOwner( uint32_t nMaximumPerExecutor, bool bAssistCPU = false ) noexcept;
	bool isActive( void ) const noexcept;

private:
	SIRTaskGraph m_Graph;
	SIRTaskScheduler *m_pScheduler;
	bool m_bInitialized;
	bool m_bActive;
	bool m_bCompiled = false;
};

#endif // __SIR_SIMULATIONSCHEDULE_H__
