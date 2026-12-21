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

#ifndef __SIR_RESOURCEREADPTR_H__
#define __SIR_RESOURCEREADPTR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Resources/SIRResourceGraph.h>
#include <Resources/SIRResourceLease.h>

// Scope-local read access; never store this pointer across a frame fence.
template <typename T>
class SIRResourceReadPtr final
{
public:
	SIRResourceReadPtr() noexcept = default;

	SIRResourceReadPtr( SIRResourceGraph& rGraph, SIRResourceHandle handle, SIRResourceGraph::Failure *pFailure = nullptr ) noexcept
		: m_lease( rGraph, handle, SIRResourceGraph::typeTag<T>(), SIRResourceLease::Access::Read, pFailure )
	{
	}

	explicit SIRResourceReadPtr( const SIRResourcePtr<T>& rOwner, SIRResourceGraph::Failure *pFailure = nullptr ) noexcept
		: m_lease( rOwner, false, pFailure )
	{
	}

	~SIRResourceReadPtr() noexcept = default;
	SIRResourceReadPtr( const SIRResourceReadPtr& ) = delete;
	SIRResourceReadPtr& operator=( const SIRResourceReadPtr& ) = delete;
	SIRResourceReadPtr( SIRResourceReadPtr&& ) noexcept = default;
	SIRResourceReadPtr& operator=( SIRResourceReadPtr&& ) noexcept = default;

	explicit operator bool() const noexcept
	{
		return bool( m_lease );
	}

	const T *get() const noexcept
	{
		return static_cast<const T *>( m_lease.getReadAddress() );
	}

	SIRResourceHandle getHandle() const noexcept
	{
		return m_lease.getHandle();
	}

	const T *operator->() const noexcept
	{
		SIR_ASSERT( get() );
		return get();
	}

	void swap( SIRResourceReadPtr& rOther ) noexcept
	{
		m_lease.swap( rOther.m_lease );
	}

	const T& operator*() const noexcept
	{
		return *operator->();
	}

	void reset() noexcept
	{
		m_lease.reset();
	}

private:
	static void *operator new( size_t ) = delete;
	static void *operator new[]( size_t ) = delete;
	SIRResourceLease m_lease;
};

#endif // __SIR_RESOURCEREADPTR_H__
