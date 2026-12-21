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

#ifndef __SIR_RESOURCEPTR_H__
#define __SIR_RESOURCEPTR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRResourceGraph.h"
#include "SIRResourceReadPtr.h"
#include "SIRResourceWritePtr.h"

// Persistent, typed ownership of a registered resource. Only a scoped access
// pointer can dereference the underlying object.
template<typename T>
class SIRResourcePtr final
{
public:
	SIRResourcePtr( void ) noexcept = default;

	SIRResourcePtr( const SIRResourcePtr& other ) noexcept
	{
		if ( other.m_pGraph ) {
			SIR_CHECK( other.m_pGraph->retain( other.m_handle ) );
			m_pGraph = other.m_pGraph;
			m_handle = other.m_handle;
		}
	}

	SIRResourcePtr( SIRResourcePtr&& other ) noexcept
		: m_pGraph( std::exchange( other.m_pGraph, nullptr ) ),
		  m_handle( std::exchange( other.m_handle, {} ) )
	{
	}

	~SIRResourcePtr() noexcept
	{
		reset();
	}

	SIRResourcePtr& operator=( const SIRResourcePtr& other ) noexcept
	{
		if ( this != &other ) {
			SIRResourcePtr copy( other );
			*this = std::move( copy );
		}
		return *this;
	}

	SIRResourcePtr& operator=( SIRResourcePtr&& other ) noexcept
	{
		if ( this != &other ) {
			reset();
			m_pGraph = std::exchange( other.m_pGraph, nullptr );
			m_handle = std::exchange( other.m_handle, {} );
		}
		return *this;
	}

	operator bool( void ) const noexcept
	{
		return m_pGraph != nullptr;
	}

	SIR_NODISCARD constexpr bool isValid( void ) const noexcept
	{
		return m_pGraph != nullptr;
	}

	SIR_NODISCARD SIRResourceHandle getHandle( void ) const noexcept
	{
		return m_handle;
	}

	// Non-owning graph association; valid for the lifetime of this owner.
	SIR_NODISCARD SIRResourceGraph *getGraph( void ) const noexcept
	{
		return m_pGraph;
	}

	bool operator==( const SIRResourcePtr& rOther ) const noexcept
	{
		return m_pGraph == rOther.m_pGraph && m_handle == rOther.m_handle;
	}

	bool operator!=( const SIRResourcePtr& rOther ) const noexcept
	{
		return !( *this == rOther );
	}

	void swap( SIRResourcePtr& rOther ) noexcept
	{
		std::swap( m_pGraph, rOther.m_pGraph );
		std::swap( m_handle, rOther.m_handle );
	}

	void reset() noexcept
	{
		if ( m_pGraph ) {
			m_pGraph->release( m_handle );
			m_pGraph = nullptr;
			m_handle = {};
		}
	}

	// Ownership transfers only on successful registration.
	SIR_NODISCARD static SIRResourcePtr create(
		SIRResourceGraph& rGraph,
		T *pResource,
		SIRResourceGraph::DestroyFunction pDestroy,
		SIRResourceGraph::Failure *pFailure = nullptr
	) noexcept
	{
		static_assert( !std::is_const<T>::value && !std::is_void<T>::value, "Register an exact mutable object type" );
		const SIRResourceHandle handle = rGraph.registerObject( pResource, SIRResourceGraph::typeTag<T>(), pDestroy, pFailure );
		return handle ? SIRResourcePtr( &rGraph, handle ) : SIRResourcePtr();
	}

	SIR_NODISCARD static SIRResourcePtr acquire( SIRResourceGraph& rGraph, SIRResourceHandle handle ) noexcept
	{
		return rGraph.retainTyped( handle, SIRResourceGraph::typeTag<T>() ) ? SIRResourcePtr( &rGraph, handle ) : SIRResourcePtr();
	}

	SIR_NODISCARD SIRResourceReadPtr<T> read( SIRResourceGraph::Failure *pFailure = nullptr ) const noexcept
	{
		return SIRResourceReadPtr<T>( *this, pFailure );
	}

	SIR_NODISCARD SIRResourceWritePtr<T> write( SIRResourceGraph::Failure *pFailure = nullptr ) const noexcept
	{
		return SIRResourceWritePtr<T>( *this, pFailure );
	}

private:
	SIRResourcePtr( SIRResourceGraph *pGraph, SIRResourceHandle handle ) noexcept
		: m_pGraph( pGraph ),
		  m_handle( handle )
	{
	}

	SIRResourceGraph *m_pGraph = nullptr;
	SIRResourceHandle m_handle;
};

#endif // __SIR_RESOURCEPTR_H__
