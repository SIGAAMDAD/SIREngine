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

#ifndef __SIR_RESOURCELEASE_H__
#define __SIR_RESOURCELEASE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRResourceGraph.h"

// Move-only access. Scoped leases end before the joined frame fence.
// Retained leases are independently admitted and may cross frame boundaries;
// their owner must keep them alive until the external operation is finished.
class SIRResourceLease final
{
public:
	enum class Access : uint8_t
	{
		Read,
		Write,
		RetainedRead,
		RetainedWrite
	};

	SIRResourceLease() noexcept = default;

	~SIRResourceLease() noexcept
	{
		reset();
	}

	SIRResourceLease( const SIRResourceLease& ) = delete;
	SIRResourceLease& operator=( const SIRResourceLease& ) = delete;

	SIRResourceLease( SIRResourceLease&& rOther ) noexcept
		: m_pGraph( std::exchange( rOther.m_pGraph, nullptr ) ),
		  m_handle( std::exchange( rOther.m_handle, {} ) ),
		  m_pAddress( std::exchange( rOther.m_pAddress, nullptr ) ),
		  m_nAccess( std::exchange( rOther.m_nAccess, 0 ) )
	{
	}

	SIRResourceLease& operator=( SIRResourceLease&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			reset();
			m_pGraph = std::exchange( rOther.m_pGraph, nullptr );
			m_handle = std::exchange( rOther.m_handle, {} );
			m_pAddress = std::exchange( rOther.m_pAddress, nullptr );
			m_nAccess = std::exchange( rOther.m_nAccess, 0 );
		}
		return *this;
	}

	SIRResourceLease(
		SIRResourceGraph& rGraph,
		SIRResourceHandle handle,
		const void *pType,
		Access eAccess,
		SIRResourceGraph::Failure *pFailure = nullptr
	) noexcept;

	// A typed owner pins identity and type. The graph selects the read mode.
	template<typename T>
	explicit SIRResourceLease( const SIRResourcePtr<T>& rOwner, bool bWrite = false, SIRResourceGraph::Failure *pFailure = nullptr ) noexcept
	{
		if ( pFailure ) {
			*pFailure = SIRResourceGraph::Failure::None;
		}
		SIRResourceGraph *pGraph = rOwner.getGraph();
		if ( pGraph ) {
			const SIRResourceHandle handle = rOwner.getHandle();
			bool bFrameRead = false;
			void *pAddress = bWrite ? pGraph->acquireOwnedWrite( handle, pFailure ) : pGraph->acquireOwnedRead( handle, bFrameRead, pFailure );
			if ( pAddress ) {
				m_pGraph = pGraph;
				m_handle = handle;
				m_pAddress = pAddress;
				m_nAccess = bWrite ? SIRResourceGraph::SCOPED_WRITE : ( bFrameRead ? 0 : 1 );
			}
		} else if ( pFailure ) {
			*pFailure = SIRResourceGraph::Failure::InvalidHandle;
		}
	}

	void reset( void ) noexcept
	{
		if ( m_pGraph ) {
			if ( m_nAccess ) {
				m_pGraph->releaseState( m_handle, m_nAccess, true );
			} else {
				m_pGraph->releaseFrameRead( m_handle );
			}
		}
		clear();
	}

	void swap( SIRResourceLease& rOther ) noexcept
	{
		std::swap( m_pGraph, rOther.m_pGraph );
		std::swap( m_handle, rOther.m_handle );
		std::swap( m_pAddress, rOther.m_pAddress );
		std::swap( m_nAccess, rOther.m_nAccess );
	}

	SIR_NODISCARD const void *getReadAddress( void ) const noexcept
	{
		return m_pAddress;
	}

	SIR_NODISCARD void *getWriteAddress( void ) const noexcept
	{
		return ( m_nAccess & SIRResourceGraph::WRITE_MASK ) ? m_pAddress : nullptr;
	}

	SIR_NODISCARD SIRResourceHandle getHandle( void ) const noexcept
	{
		return m_handle;
	}

	SIR_NODISCARD bool matches( const SIRResourceGraph& rGraph, SIRResourceHandle handle, Access eAccess ) const noexcept
	{
		const uint32_t nAccess = accessBits( eAccess );
		return nAccess && m_pGraph == &rGraph && m_handle == handle && m_nAccess == nAccess;
	}

	SIR_NODISCARD operator bool() const noexcept
	{
		return m_pAddress != nullptr;
	}

private:
	static uint32_t accessBits( Access eAccess ) noexcept
	{
		switch ( eAccess ) {
			case Access::Read:
				return 1;
			case Access::Write:
				return SIRResourceGraph::SCOPED_WRITE;
			case Access::RetainedRead:
				return SIRResourceGraph::RETAINED_READ_ONE;
			case Access::RetainedWrite:
				return SIRResourceGraph::RETAINED_WRITE;
		}
		return 0;
	}

	void clear( void ) noexcept
	{
		m_pGraph = nullptr;
		m_handle = {};
		m_pAddress = nullptr;
		m_nAccess = 0;
	}

	SIRResourceGraph *m_pGraph = nullptr;
	SIRResourceHandle m_handle;
	void *m_pAddress = nullptr;
	uint32_t m_nAccess = 0;
};

#endif // __SIR_RESOURCELEASE_H__
