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

#ifndef __SIR_RESOURCE_WRITE_PTR_H__
#define __SIR_RESOURCE_WRITE_PTR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRResourcePtr.h"

// Scoped exclusive access to a writable resource representation. Reserves a
// pooled version entry for writing. On destruction without publish(), the
// reservation is cancelled and the representation queued for retirement.
template <class T>
class SIRResourceWritePtr
{
public:
	SIRResourceWritePtr( void ) noexcept = default;
	SIRResourceWritePtr( const SIRResourceWritePtr& ) = delete;
	SIRResourceWritePtr& operator=( const SIRResourceWritePtr& ) = delete;

	SIRResourceWritePtr( SIRResourceWritePtr&& o ) noexcept
	{
		*this = std::move( o );
	}

	SIRResourceWritePtr& operator=( SIRResourceWritePtr&& o ) noexcept
	{
		if ( this != &o ) {
			reset();
			m_graph = o.m_graph;
			m_handle = o.m_handle;
			m_reservation = o.m_reservation;
			m_group = o.m_group;
			m_data = o.m_data;
			o.m_graph = nullptr;
			o.m_data = nullptr;
		}
		return *this;
	}

	~SIRResourceWritePtr( void ) noexcept
	{
		reset();
	}

	T *get( void ) const noexcept
	{
		return m_data;
	}

	T *operator->( void ) const noexcept
	{
		return m_data;
	}

	T& operator*( void ) const noexcept
	{
		return *m_data;
	}

	explicit operator bool( void ) const noexcept
	{
		return m_data != nullptr;
	}

	SIRResourceReservation reservation( void ) const noexcept
	{
		return m_reservation;
	}

	SIRResourceHandle handle( void ) const noexcept
	{
		return m_handle;
	}

	// Publishes the reserved representation, making it the current version.
	bool publish( void ) noexcept
	{
		if ( !m_graph ) {
			return false;
		}
		if ( m_graph->publish( m_handle, m_reservation, m_group ) != SIRResourceResult::Ok ) {
			return false;
		}
		m_graph = nullptr;
		m_data = nullptr;
		return true;
	}

	// Cancels the reservation; factory-backed storage is retired by collect().
	void reset( void ) noexcept
	{
		if ( m_graph ) {
			m_graph->cancel( m_handle, m_reservation, m_group );
			m_graph = nullptr;
		}
		m_handle = {};
		m_reservation = {};
		m_group = 0;
		m_data = nullptr;
	}

private:
	template <class U>
	friend class SIRResourcePtr;

	SIRResourceGraph *m_graph = nullptr;
	SIRResourceHandle m_handle{};
	SIRResourceReservation m_reservation{};
	SIRResourceGraph::Group m_group = 0;
	T *m_data = nullptr;
};

#endif // __SIR_RESOURCE_WRITE_PTR_H__
