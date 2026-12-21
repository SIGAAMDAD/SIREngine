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

#ifndef __SIR_EXECUTION_CONTEXT_H__
#define __SIR_EXECUTION_CONTEXT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRSpan.h>
#include <Resources/SIRResourceLease.h>

enum class SIRExecutionAccessMode : uint8_t
{
	Read,
	Write
};

struct SIRExecutionAccess
{
	SIRResourceHandle m_hResource{};
	const void *m_pType = nullptr;
	SIRExecutionAccessMode m_eMode = SIRExecutionAccessMode::Read;
	bool m_bReplacementWrite = false;
};

// A callback-local view of the GRDG accesses admitted for one execution.
// The caller owns the access array and must keep it alive until the callback ends.
class SIRExecutionContext final
{
public:
	SIRExecutionContext( SIRResourceGraph& rGraph, SIRSpan<const SIRExecutionAccess> accesses ) noexcept
		: m_pGraph( &rGraph ),
		  m_accesses( accesses )
	{
	}

	bool borrowAccess( uint32_t iAccess, const void *pType, SIRExecutionAccessMode eMode, SIRResourceLease& rLease ) const noexcept
	{
		if ( !m_pGraph || rLease || !hasAccess( iAccess, pType, eMode ) ) {
			return false;
		}

		const SIRExecutionAccess& rAccess = m_accesses[iAccess];
		const SIRResourceLease::Access eLeaseAccess = eMode == SIRExecutionAccessMode::Write ? SIRResourceLease::Access::Write : SIRResourceLease::Access::Read;
		SIRResourceLease lease( *m_pGraph, rAccess.m_hResource, rAccess.m_pType, eLeaseAccess );
		if ( !lease ) {
			return false;
		}
		rLease = std::move( lease );
		return true;
	}

	bool hasAccess( uint32_t iAccess, const void *pType, SIRExecutionAccessMode eMode ) const noexcept
	{
		if ( !pType || iAccess >= m_accesses.size() || ( eMode != SIRExecutionAccessMode::Read && eMode != SIRExecutionAccessMode::Write ) ) {
			return false;
		}
		const SIRExecutionAccess& rAccess = m_accesses[iAccess];
		return rAccess.m_hResource && rAccess.m_pType == pType && rAccess.m_eMode == eMode &&
			( !rAccess.m_bReplacementWrite || eMode == SIRExecutionAccessMode::Write );
	}

	bool isReplacementWrite( uint32_t iAccess ) const noexcept
	{
		return iAccess < m_accesses.size() && m_accesses[iAccess].m_hResource && m_accesses[iAccess].m_pType &&
			m_accesses[iAccess].m_eMode == SIRExecutionAccessMode::Write && m_accesses[iAccess].m_bReplacementWrite;
	}

	uint32_t accessCount( void ) const noexcept
	{
		return static_cast<uint32_t>( m_accesses.size() );
	}

	SIRResourceGraph *getGraph( void ) const noexcept
	{
		return m_pGraph;
	}

private:
	SIRResourceGraph *m_pGraph = nullptr;
	SIRSpan<const SIRExecutionAccess> m_accesses;
};

#endif // __SIR_EXECUTION_CONTEXT_H__
