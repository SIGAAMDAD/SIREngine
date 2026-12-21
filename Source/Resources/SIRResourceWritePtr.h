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

#ifndef __SIR_RESOURCEWRITEPTR_H__
#define __SIR_RESOURCEWRITEPTR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Resources/SIRResourceGraph.h>
#include <Resources/SIRResourceLease.h>

// Scope-local write access; never store this pointer across a frame fence.
template <typename T>
class SIRResourceWritePtr final
{
public:
	SIRResourceWritePtr() noexcept = default;

	SIRResourceWritePtr( SIRResourceGraph& rGraph, SIRResourceHandle handle, SIRResourceGraph::Failure *pFailure = nullptr ) noexcept
		: m_lease( rGraph, handle, SIRResourceGraph::typeTag<T>(), SIRResourceLease::Access::Write, pFailure )
	{
	}

	explicit SIRResourceWritePtr( const SIRResourcePtr<T>& rOwner, SIRResourceGraph::Failure *pFailure = nullptr ) noexcept
		: m_lease( rOwner, true, pFailure )
	{
	}

	~SIRResourceWritePtr() noexcept = default;
	SIRResourceWritePtr( const SIRResourceWritePtr& ) = delete;
	SIRResourceWritePtr& operator=( const SIRResourceWritePtr& ) = delete;
	SIRResourceWritePtr( SIRResourceWritePtr&& ) noexcept = default;
	SIRResourceWritePtr& operator=( SIRResourceWritePtr&& ) noexcept = default;

	explicit operator bool() const noexcept
	{
		return bool( m_lease );
	}

	T *get() const noexcept
	{
		return static_cast<T *>( m_lease.getWriteAddress() );
	}

	SIRResourceHandle getHandle() const noexcept
	{
		return m_lease.getHandle();
	}

	T *operator->() noexcept
	{
		SIR_ASSERT( get() );
		return get();
	}

	void swap( SIRResourceWritePtr& rOther ) noexcept
	{
		m_lease.swap( rOther.m_lease );
	}

	T& operator*() const noexcept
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

#endif // __SIR_RESOURCEWRITEPTR_H__
