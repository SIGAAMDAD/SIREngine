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

#ifndef __SIR_RESOURCE_LEASE_H__
#define __SIR_RESOURCE_LEASE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Resources/SIRResourceHandle.h>

class SIRResourceGraph;
#include <Resources/SIRResourceTypes.h>

// Retains a resource representation while it is being used. Prevents the
// representation from being destroyed or recycled until the lease is reset.
class SIRResourceLease
{
public:
	SIRResourceLease( void ) noexcept = default;
	SIRResourceLease( const SIRResourceLease& ) = delete;
	SIRResourceLease& operator=( const SIRResourceLease& ) = delete;
	SIRResourceLease( SIRResourceLease&& other ) noexcept;
	SIRResourceLease& operator=( SIRResourceLease&& other ) noexcept;

	~SIRResourceLease( void ) noexcept
	{
		reset();
	}

	void reset( void ) noexcept;

	explicit operator bool( void ) const noexcept
	{
		return m_graph != nullptr;
	}

	uint64_t version( void ) const noexcept
	{
		return m_version;
	}

	uint32_t slot( void ) const noexcept
	{
		return m_slot;
	}

	SIRResourceHandle handle( void ) const noexcept
	{
		return m_handle;
	}

private:
	friend class SIRResourceGraph;
	SIRResourceGraph *m_graph = nullptr;
	SIRResourceHandle m_handle{};
	uint32_t m_slot = UINT32_MAX;
	uint64_t m_version = 0;
};

#endif // __SIR_RESOURCE_LEASE_H__
