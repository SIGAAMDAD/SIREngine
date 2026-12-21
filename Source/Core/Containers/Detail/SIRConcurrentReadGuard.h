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

#ifndef __SIR_CONCURRENTREADGUARD_H__
#define __SIR_CONCURRENTREADGUARD_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on


template <typename Lock>
class SIRConcurrentReadGuard
{
public:
	explicit SIRConcurrentReadGuard( Lock& rLock ) noexcept
		: m_Lock( rLock )
	{
		m_Lock.lockRead();
	}

	SIRConcurrentReadGuard( const SIRConcurrentReadGuard& ) = delete;
	SIRConcurrentReadGuard& operator=( const SIRConcurrentReadGuard& ) = delete;
	SIRConcurrentReadGuard( SIRConcurrentReadGuard&& ) = delete;
	SIRConcurrentReadGuard& operator=( SIRConcurrentReadGuard&& ) = delete;

	~SIRConcurrentReadGuard() noexcept
	{
		m_Lock.unlockRead();
	}

private:
	Lock& m_Lock;
};

#endif // __SIR_CONCURRENTREADGUARD_H__
