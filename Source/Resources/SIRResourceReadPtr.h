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

#ifndef __SIR_RESOURCE_READ_PTR_H__
#define __SIR_RESOURCE_READ_PTR_H__

#include <Core/SIRPCH.h>
#include <Resources/SIRResourceLease.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// Scoped immutable access to a published resource representation. Retains the
// representation via a lease for the lifetime of the pointer.
template <class T>
class SIRResourceReadPtr
{
public:
	SIRResourceReadPtr( void ) noexcept = default;
	SIRResourceReadPtr( const SIRResourceReadPtr& ) = delete;
	SIRResourceReadPtr& operator=( const SIRResourceReadPtr& ) = delete;
	SIRResourceReadPtr( SIRResourceReadPtr&& ) noexcept = default;
	SIRResourceReadPtr& operator=( SIRResourceReadPtr&& ) noexcept = default;

	const T *get( void ) const noexcept
	{
		return m_lease ? m_data : nullptr;
	}

	const T *operator->( void ) const noexcept
	{
		return get();
	}

	const T& operator*( void ) const noexcept
	{
		return *get();
	}

	explicit operator bool( void ) const noexcept
	{
		return get() != nullptr;
	}

	uint64_t version( void ) const noexcept
	{
		return m_lease.version();
	}

	uint32_t slot( void ) const noexcept
	{
		return m_lease.slot();
	}

	SIRResourceHandle handle( void ) const noexcept
	{
		return m_lease.handle();
	}

	void reset( void ) noexcept
	{
		m_lease.reset();
		m_data = nullptr;
	}

	SIRResourceLease takeLease( void ) noexcept
	{
		m_data = nullptr;
		return std::move( m_lease );
	}

private:
	template <class U>
	friend class SIRResourcePtr;
	SIRResourceLease m_lease;
	const T *m_data = nullptr;
};

#endif // __SIR_RESOURCE_READ_PTR_H__
