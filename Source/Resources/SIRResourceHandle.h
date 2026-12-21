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

#ifndef __SIR_RESOURCEHANDLE_H__
#define __SIR_RESOURCEHANDLE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// Non-owning identity. A generation is never reused within one graph lifetime.
struct SIRResourceHandle
{
	uint32_t m_iIndex = UINT32_MAX;
	uint32_t m_nGeneration = 0;

	constexpr explicit operator bool() const noexcept { return m_iIndex != UINT32_MAX && m_nGeneration != 0; }
	constexpr bool operator==( SIRResourceHandle other ) const noexcept
	{
		return m_iIndex == other.m_iIndex && m_nGeneration == other.m_nGeneration;
	}
	constexpr bool operator!=( SIRResourceHandle other ) const noexcept { return !( *this == other ); }
};

#endif // __SIR_RESOURCEHANDLE_H__
