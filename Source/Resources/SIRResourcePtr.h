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

#ifndef __SIR_RESOURCE_PTR_H__
#define __SIR_RESOURCE_PTR_H__

#include <Core/SIRPCH.h>
#include <Resources/SIRResourceGraph.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

template <class T>
class SIRResourceReadPtr;
template <class T>
class SIRResourceWritePtr;
// Graph-backed resource ownership. Holds a reference on the resource for the
// lifetime of the pointer. Copyable (adds a reference), movable.
template <class T>
class SIRResourcePtr
{
public:
	SIRResourcePtr( void ) noexcept = default;

	SIRResourcePtr( const SIRResourcePtr& o ) noexcept : m_graph( o.m_graph ), m_handle( o.m_handle )
	{
		if ( m_graph && !m_graph->retain( m_handle ) ) {
			m_graph = nullptr;
		}
	}

	SIRResourcePtr& operator=( const SIRResourcePtr& o ) noexcept
	{
		if ( this != &o ) {
			SIRResourcePtr tmp( o );
			*this = std::move( tmp );
		}
		return *this;
	}

	SIRResourcePtr( SIRResourcePtr&& o ) noexcept : m_graph( o.m_graph ), m_handle( o.m_handle )
	{
		o.m_graph = nullptr;
	}

	SIRResourcePtr& operator=( SIRResourcePtr&& o ) noexcept
	{
		if ( this != &o ) {
			reset();
			m_graph = o.m_graph;
			m_handle = o.m_handle;
			o.m_graph = nullptr;
		}
		return *this;
	}

	~SIRResourcePtr( void ) noexcept
	{
		reset();
	}

	void reset( void ) noexcept
	{
		if ( m_graph ) {
			m_graph->release( m_handle );
			m_graph = nullptr;
		}
		m_handle = {};
	}

	explicit operator bool( void ) const noexcept
	{
		return m_graph != nullptr;
	}

	SIRResourceHandle handle( void ) const noexcept
	{
		return m_handle;
	}

	// Acquires a read lease on the current (or specified) published representation.
	SIRResourceResult read( SIRResourceGraph::Group group, SIRResourceReadPtr<T>& out, uint64_t version = 0 ) const noexcept
	{
		if ( !m_graph || out ) {
			return SIRResourceResult::Invalid;
		}

		const void *data = nullptr;
		SIRResourceGraph::Result result = m_graph->lease( m_handle, group, version, out.m_lease, &data );
		if ( result == SIRResourceResult::Ok ) {
			out.m_data = static_cast<const T *>( data );
		}

		return result;
	}

	SIRResourceResult writeFixed( SIRResourceGraph::Group group, bool bModify, SIRResourceWritePtr<T>& rOut ) const noexcept
	{
		return write( group, nullptr, nullptr, bModify, rOut );
	}

	// Reserves an exclusive writable representation.
	SIRResourceResult write( SIRResourceGraph::Group group, SIRResourceGraph::Factory factory, void *context, bool fromCurrent, SIRResourceWritePtr<T>& out ) const noexcept
	{
		if ( !m_graph || out ) {
			return SIRResourceResult::Invalid;
		}

		SIRResourceReservation reservation{};
		void *data = nullptr;
		SIRResourceGraph::Result result = m_graph->reserve( m_handle, group, SIRResourceGraph::typeTag<T>(), factory, context, fromCurrent, reservation, data );
		if ( result == SIRResourceResult::Ok ) {
			out.m_graph = m_graph;
			out.m_handle = m_handle;
			out.m_reservation = reservation;
			out.m_group = group;
			out.m_data = static_cast<T *>( data );
		}
		return result;
	}

private:
	friend class SIRResourceGraph;
	SIRResourceGraph *m_graph = nullptr;
	SIRResourceHandle m_handle{};
};

#endif // __SIR_RESOURCE_PTR_H__
